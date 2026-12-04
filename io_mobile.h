#ifndef IO_MOBILE_H
#define IO_MOBILE_H

#include <stdint.h>
#include <stdbool.h>
#include "buffer.h"

// Parametros e resultados da thread produtora (acelerometro via phyphox)
typedef struct {
    // ---- entrada (preencher antes de criar a thread) ----
    BufferCircular *buffer;      // buffer compartilhado ja inicializado
    char ip[64];                 // IP do celular (ex.: "192.168.0.15")
    int porta;                   // porta do Acesso Remoto do phyphox (padrao 8080)
    int duracaoSeg;              // duracao da coleta em segundos
    int intervaloMs;             // pausa entre requisicoes (polling), ex.: 20
    char arquivoCsv[128];        // CSV com os dados brutos ("" = nao grava)
    bool simulado;               // true = gera dados sinteticos (sem celular)

    // ---- saida (preenchido pela thread) ----
    uint64_t requisicoes;        // requisicoes HTTP tentadas
    uint64_t falhasHttp;         // falhas de conexao/timeout
    uint64_t falhasParse;        // respostas sem JSON valido
    uint64_t repetidas;          // leituras ignoradas por timestamp repetido
    uint64_t gravadasCsv;        // linhas gravadas no CSV
    double tempoExecucaoSeg;     // duracao real da coleta
} ConfigProdutor;

// Preenche valores padrao (porta 8080, 60 s, 20 ms, CSV dados_exp1.csv)
void produtorConfigPadrao(ConfigProdutor *cfg, BufferCircular *buffer, const char *ip);

// Funcao da thread: pthread_create(&t, NULL, produtorMobile, &cfg);
// Ao terminar chama bufferEncerrar() para os consumidores drenarem o buffer.
void *produtorMobile(void *arg);

// Extrai x, y, z e timestamp do JSON do /get. Retorna 0 em sucesso.
// *temTimestamp indica se o buffer acc_time veio na resposta.
int parseAcelerometroJson(const char *json, double *x, double *y, double *z,
                          double *timestamp, bool *temTimestamp);

#endif // IO_MOBILE_H
