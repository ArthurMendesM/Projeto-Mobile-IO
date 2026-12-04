#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <inttypes.h>

#ifdef _WIN32
  #include <winsock2.h>
  #include <ws2tcpip.h>
  typedef SOCKET sock_t;
  #define SOCK_INVALIDO INVALID_SOCKET
  #define fecharSocket closesocket
#else
  #include <unistd.h>
  #include <fcntl.h>
  #include <errno.h>
  #include <sys/types.h>
  #include <sys/socket.h>
  #include <sys/select.h>
  #include <sys/time.h>
  #include <netdb.h>
  typedef int sock_t;
  #define SOCK_INVALIDO (-1)
  #define fecharSocket close
#endif

#include "io_mobile.h"
#include "logger.h"

#define TIMEOUT_MS   2000
#define TAM_RESPOSTA 4096

// Endpoint do phyphox: devolve apenas o valor mais recente de cada buffer
#define CAMINHO_GET "/get?accX&accY&accZ&acc_time"

void produtorConfigPadrao(ConfigProdutor *cfg, BufferCircular *buffer, const char *ip) {
    memset(cfg, 0, sizeof(*cfg));
    cfg->buffer = buffer;
    snprintf(cfg->ip, sizeof(cfg->ip), "%s", ip ? ip : "127.0.0.1");
    cfg->porta = 8080;
    cfg->duracaoSeg = 60;
    cfg->intervaloMs = 20;
    snprintf(cfg->arquivoCsv, sizeof(cfg->arquivoCsv), "dados_exp1.csv");
    cfg->simulado = false;
}

/* ------------------------------------------------------------------ */
/* Cliente HTTP minimo sobre sockets (sem dependencias externas)       */
/* ------------------------------------------------------------------ */

static void definirTimeout(sock_t s) {
#ifdef _WIN32
    DWORD ms = TIMEOUT_MS;
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (const char *)&ms, sizeof(ms));
    setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, (const char *)&ms, sizeof(ms));
#else
    struct timeval tv;
    tv.tv_sec = TIMEOUT_MS / 1000;
    tv.tv_usec = (TIMEOUT_MS % 1000) * 1000;
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
#endif
}

// connect() com timeout, para nao travar quando o IP estiver errado
static int conectarComTimeout(sock_t s, const struct sockaddr *addr, int len) {
#ifdef _WIN32
    u_long nb = 1;
    ioctlsocket(s, FIONBIO, &nb);
    int r = connect(s, addr, len);
    if (r != 0 && WSAGetLastError() != WSAEWOULDBLOCK) return -1;
#else
    int flags = fcntl(s, F_GETFL, 0);
    fcntl(s, F_SETFL, flags | O_NONBLOCK);
    int r = connect(s, addr, (socklen_t)len);
    if (r != 0 && errno != EINPROGRESS) return -1;
#endif
    if (r != 0) {
        fd_set wfds;
        FD_ZERO(&wfds);
        FD_SET(s, &wfds);
        struct timeval tv;
        tv.tv_sec = TIMEOUT_MS / 1000;
        tv.tv_usec = (TIMEOUT_MS % 1000) * 1000;
        if (select((int)s + 1, NULL, &wfds, NULL, &tv) <= 0) return -1;
        int erro = 0;
#ifdef _WIN32
        int tam = sizeof(erro);
        getsockopt(s, SOL_SOCKET, SO_ERROR, (char *)&erro, &tam);
#else
        socklen_t tam = sizeof(erro);
        getsockopt(s, SOL_SOCKET, SO_ERROR, &erro, &tam);
#endif
        if (erro != 0) return -1;
    }
#ifdef _WIN32
    nb = 0;
    ioctlsocket(s, FIONBIO, &nb);
#else
    fcntl(s, F_SETFL, flags);
#endif
    return 0;
}

// Faz GET e copia apenas o corpo (JSON) para 'corpo'. Retorna 0 em sucesso.
static int httpGet(const char *ip, int porta, const char *caminho, char *corpo, size_t tamCorpo) {
    char portaStr[16];
    snprintf(portaStr, sizeof(portaStr), "%d", porta);

    struct addrinfo dicas, *res = NULL;
    memset(&dicas, 0, sizeof(dicas));
    dicas.ai_family = AF_INET;
    dicas.ai_socktype = SOCK_STREAM;
    if (getaddrinfo(ip, portaStr, &dicas, &res) != 0 || res == NULL) return -1;

    sock_t s = socket(res->ai_family, res->ai_socktype, res->ai_protocol);
    if (s == SOCK_INVALIDO) { freeaddrinfo(res); return -1; }
    definirTimeout(s);

    if (conectarComTimeout(s, res->ai_addr, (int)res->ai_addrlen) != 0) {
        fecharSocket(s);
        freeaddrinfo(res);
        return -1;
    }
    freeaddrinfo(res);

    char req[256];
    int n = snprintf(req, sizeof(req),
                     "GET %s HTTP/1.0\r\nHost: %s:%d\r\nConnection: close\r\n\r\n",
                     caminho, ip, porta);
    if (send(s, req, n, 0) != n) { fecharSocket(s); return -1; }

    char resp[TAM_RESPOSTA];
    size_t total = 0;
    for (;;) {
        int r = recv(s, resp + total, (int)(sizeof(resp) - 1 - total), 0);
        if (r <= 0) break;
        total += (size_t)r;
        if (total >= sizeof(resp) - 1) break;
    }
    fecharSocket(s);
    resp[total] = '\0';

    if (total == 0 || strncmp(resp, "HTTP/", 5) != 0 || strstr(resp, " 200") == NULL) return -1;
    char *inicio = strstr(resp, "\r\n\r\n");
    if (inicio == NULL) return -1;
    inicio += 4;

    snprintf(corpo, tamCorpo, "%s", inicio);
    return 0;
}

/* ------------------------------------------------------------------ */
/* Parsing do JSON do phyphox                                          */
/* Formato: {"buffer":{"accX":{"buffer":[0.12],"size":0,...},...},...} */
/* ------------------------------------------------------------------ */

// Le o numero em "<nome>":{"buffer":[ NUMERO ...
static int extrairValor(const char *json, const char *nome, double *saida) {
    char chave[32];
    snprintf(chave, sizeof(chave), "\"%s\"", nome);

    const char *p = strstr(json, chave);
    if (p == NULL) return -1;
    p = strstr(p, "\"buffer\":[");
    if (p == NULL) return -1;
    p += strlen("\"buffer\":[");
    while (*p == ' ') p++;

    char *fim = NULL;
    double v = strtod(p, &fim);
    if (fim == p) return -1;    // vazio ou "null": ainda sem dado
    *saida = v;
    return 0;
}

int parseAcelerometroJson(const char *json, double *x, double *y, double *z,
                          double *timestamp, bool *temTimestamp) {
    if (json == NULL) return -1;
    if (extrairValor(json, "accX", x) != 0) return -1;
    if (extrairValor(json, "accY", y) != 0) return -1;
    if (extrairValor(json, "accZ", z) != 0) return -1;
    *temTimestamp = (extrairValor(json, "acc_time", timestamp) == 0);
    return 0;
}

/* ------------------------------------------------------------------ */
/* Thread produtora                                                    */
/* ------------------------------------------------------------------ */

void *produtorMobile(void *arg) {
    ConfigProdutor *cfg = (ConfigProdutor *)arg;
    if (cfg == NULL || cfg->buffer == NULL) return NULL;

#ifdef _WIN32
    WSADATA wsa;
    if (!cfg->simulado && WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        fprintf(stderr, "[produtor] Falha ao iniciar Winsock\n");
        bufferEncerrar(cfg->buffer);
        return NULL;
    }
#endif

    FILE *csv = NULL;
    if (cfg->arquivoCsv[0] != '\0') {
        csv = fopen(cfg->arquivoCsv, "w");
        if (csv == NULL) {
            fprintf(stderr, "[produtor] Nao foi possivel criar %s\n", cfg->arquivoCsv);
        } else {
            fprintf(csv, "id,timestamp,x,y,z\n");
        }
    }

    cfg->requisicoes = cfg->falhasHttp = cfg->falhasParse = 0;
    cfg->repetidas = cfg->gravadasCsv = 0;

    char corpo[TAM_RESPOSTA];
    char caminho[] = CAMINHO_GET;
    uint64_t proximoId = 0;
    double ultimoTs = -1.0;
    bool temUltimo = false;

    double t0 = obterTempoAtualSegundos();
    double agora = t0;

    while ((agora = obterTempoAtualSegundos()) - t0 < cfg->duracaoSeg) {
        double x = 0, y = 0, z = 0, ts = 0;
        bool temTs = false;

        if (cfg->simulado) {
            double t = agora - t0;
            x = 0.8 * sin(2.0 * 3.14159265 * 1.5 * t);
            y = 0.5 * cos(2.0 * 3.14159265 * 0.7 * t);
            z = 9.81 + 0.3 * sin(2.0 * 3.14159265 * 2.0 * t);
            ts = t;
            temTs = true;
        } else {
            cfg->requisicoes++;
            if (httpGet(cfg->ip, cfg->porta, caminho, corpo, sizeof(corpo)) != 0) {
                cfg->falhasHttp++;
                dormirMs(cfg->intervaloMs > 0 ? cfg->intervaloMs : 10);
                continue;
            }
            if (parseAcelerometroJson(corpo, &x, &y, &z, &ts, &temTs) != 0) {
                cfg->falhasParse++;
                dormirMs(cfg->intervaloMs > 0 ? cfg->intervaloMs : 10);
                continue;
            }
        }

        if (!temTs) ts = agora - t0;   // sem acc_time: usa relogio local

        // Ignora leitura repetida (polling mais rapido que o sensor)
        if (temTs && temUltimo && ts == ultimoTs) {
            cfg->repetidas++;
            dormirMs(cfg->intervaloMs > 0 ? cfg->intervaloMs : 1);
            continue;
        }
        ultimoTs = ts;
        temUltimo = temTs;

        Amostra a;
        memset(&a, 0, sizeof(a));
        a.id = proximoId++;
        a.timestamp = ts;
        a.x = x;
        a.y = y;
        a.z = z;
        snprintf(a.sensor, sizeof(a.sensor), "Acelerometro");

        // Respeita a politica do buffer (Blocking pode suspender aqui)
        if (!bufferInserir(cfg->buffer, a)) break;

        if (csv != NULL) {
            fprintf(csv, "%" PRIu64 ",%.6f,%.6f,%.6f,%.6f\n", a.id, a.timestamp, a.x, a.y, a.z);
            cfg->gravadasCsv++;
        }

        dormirMs(cfg->intervaloMs);
    }

    cfg->tempoExecucaoSeg = obterTempoAtualSegundos() - t0;

    if (csv != NULL) fclose(csv);
    bufferEncerrar(cfg->buffer);   // consumidores drenam o que sobrou

#ifdef _WIN32
    if (!cfg->simulado) WSACleanup();
#endif
    return NULL;
}
