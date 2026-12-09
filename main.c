#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <inttypes.h>
#include <pthread.h>

#include "tipos.h"
#include "buffer.h"
#include "logger.h"
#include "io_mobile.h"
#include "consumidor.h"

#define MAX_CONSUMIDORES 16

typedef struct {
    const char *nomeExperimento;
    const char *arquivoLog;
    int tamanhoBuffer;
    PoliticaBuffer politica;
    int qtdConsumidores;
    int atrasoConsumidorMs;
    int duracaoSeg;
} CenarioExecucao;

static void imprimirAjuda(const char *prog) {
    printf("Uso:\n");
    printf("  1) Bateria automatizada dos Experimentos 2, 3 e 4 (padrao):\n");
    printf("     %s --ip <IP_CELULAR> [--duracao <seg>] [--sim]\n\n", prog);
    printf("  2) Execucao individual customizada:\n");
    printf("     %s --ip <IP_CELULAR> --single [opcoes]\n", prog);
    printf("     Opcoes para --single:\n");
    printf("       --duracao <seg>        Tempo de coleta em segundos (padrao: 15)\n");
    printf("       --buffer <tam>         Capacidade do buffer circular (padrao: 100)\n");
    printf("       --politica <A|B>       blocking (A) ou drop (B) (padrao: blocking)\n");
    printf("       --consumidores <n>     Numero de threads consumidoras (padrao: 1)\n");
    printf("       --atraso <ms>          Atraso por amostra no consumidor em ms (padrao: 0)\n");
    printf("       --log <arquivo.log>    Arquivo de log de saida (padrao: execucao.log)\n");
    printf("       --sim                  Usa gerador sintetico local (sem smartphone)\n\n");
    printf("Exemplos:\n");
    printf("  %s --ip 192.168.0.15 --duracao 15\n", prog);
    printf("  %s --ip 0.0.0.0 --duracao 5 --sim\n", prog);
    printf("  %s --ip 192.168.0.15 --single --buffer 10 --politica drop --consumidores 2 --atraso 35\n", prog);
}

static PoliticaBuffer parsePolitica(const char *str) {
    if (str == NULL) {
        return POLITICA_BLOCKING;
    }
    if (strcmp(str, "drop") == 0 || strcmp(str, "DROP") == 0 ||
        strcmp(str, "drop_oldest") == 0 || strcmp(str, "B") == 0 || strcmp(str, "b") == 0) {
        return POLITICA_DROP_OLDEST;
    }
    return POLITICA_BLOCKING;
}

// Executa um cenario completo: inicializa buffer, dispara produtor e consumidores,
// aguarda encerramento, salva logs e libera recursos antes do proximo teste.
static int executarCenarioIntegrado(const CenarioExecucao *cenario, const char *ip,
                                    int porta, int intervaloPollingMs, bool simulado,
                                    const char *arquivoLogConsolidado) {
    if (cenario == NULL || cenario->qtdConsumidores <= 0 || cenario->qtdConsumidores > MAX_CONSUMIDORES) {
        fprintf(stderr, "[erro] Configuracao de cenario invalida.\n");
        return -1;
    }

    printf("============================================================\n");
    printf("Iniciando: %s\n", cenario->nomeExperimento);
    printf("Buffer: %d | Politica: %s | Consumidores: %d | Atraso: %d ms | Duracao: %d s\n",
           cenario->tamanhoBuffer, nomePolitica(cenario->politica),
           cenario->qtdConsumidores, cenario->atrasoConsumidorMs, cenario->duracaoSeg);
    printf("============================================================\n");

    BufferCircular buffer;
    if (bufferInicializar(&buffer, cenario->tamanhoBuffer, cenario->politica) != 0) {
        fprintf(stderr, "[erro] Falha ao inicializar buffer circular.\n");
        return -1;
    }

    ConfigProdutor cfgProd;
    produtorConfigPadrao(&cfgProd, &buffer, ip);
    cfgProd.porta = porta;
    cfgProd.duracaoSeg = cenario->duracaoSeg;
    cfgProd.intervaloMs = intervaloPollingMs;
    cfgProd.arquivoCsv[0] = '\0'; // Evita sobrescrever dados_exp1.csv
    cfgProd.simulado = simulado;

    pthread_t threadProd;
    pthread_t threadsCons[MAX_CONSUMIDORES];
    ArgsConsumidor argsCons[MAX_CONSUMIDORES];

    double inicio = obterTempoAtualSegundos();

    for (int i = 0; i < cenario->qtdConsumidores; i++) {
        argsCons[i].buffer = &buffer;
        argsCons[i].idConsumidor = i + 1;
        argsCons[i].atrasoMs = cenario->atrasoConsumidorMs;
        consumidorInicializarStats(&argsCons[i].stats);

        if (pthread_create(&threadsCons[i], NULL, threadConsumidora, &argsCons[i]) != 0) {
            fprintf(stderr, "[erro] Falha ao criar thread consumidora #%d.\n", i + 1);
            bufferEncerrar(&buffer);
            for (int j = 0; j < i; j++) {
                pthread_join(threadsCons[j], NULL);
            }
            bufferDestruir(&buffer);
            return -1;
        }
    }

    if (pthread_create(&threadProd, NULL, produtorMobile, &cfgProd) != 0) {
        fprintf(stderr, "[erro] Falha ao criar thread produtora.\n");
        bufferEncerrar(&buffer);
        for (int i = 0; i < cenario->qtdConsumidores; i++) {
            pthread_join(threadsCons[i], NULL);
        }
        bufferDestruir(&buffer);
        return -1;
    }

    // Aguarda fim da aquisicao e drenagem completa do buffer pelos consumidores
    pthread_join(threadProd, NULL);
    for (int i = 0; i < cenario->qtdConsumidores; i++) {
        pthread_join(threadsCons[i], NULL);
    }

    double duracaoReal = obterTempoAtualSegundos() - inicio;

    Estatisticas statsBuffer = bufferObterEstatisticas(&buffer);
    StatsProcessamento statsProc = consumidorAgregarStats(argsCons, cenario->qtdConsumidores);

    ConfigExecucao cfgLog;
    memset(&cfgLog, 0, sizeof(cfgLog));
    snprintf(cfgLog.nomeExperimento, sizeof(cfgLog.nomeExperimento), "%s", cenario->nomeExperimento);
    snprintf(cfgLog.sensor, sizeof(cfgLog.sensor), "%s",
             simulado ? "Acelerometro (Simulado)" : "Acelerometro (phyphox)");
    cfgLog.tamanhoBuffer = cenario->tamanhoBuffer;
    cfgLog.politica = cenario->politica;
    cfgLog.qtdConsumidores = cenario->qtdConsumidores;
    cfgLog.atrasoConsumidorMs = cenario->atrasoConsumidorMs;

    exibirResumoExecucao(&cfgLog, &statsBuffer, duracaoReal);
    consumidorExibirStats(&statsProc, cenario->qtdConsumidores);

    for (int i = 0; i < cenario->qtdConsumidores; i++) {
        printf("  -> Consumidor #%d processou %" PRIu64 " amostras\n",
               argsCons[i].idConsumidor, argsCons[i].stats.totalProcessadas);
    }
    if (!simulado) {
        printf("  -> HTTP: %" PRIu64 " reqs | %" PRIu64 " falhas HTTP | %" PRIu64 " falhas parse | %" PRIu64 " repetidas\n",
               cfgProd.requisicoes, cfgProd.falhasHttp, cfgProd.falhasParse, cfgProd.repetidas);
    }
    printf("\n");

    if (cenario->arquivoLog != NULL && cenario->arquivoLog[0] != '\0') {
        salvarLogExecucao(cenario->arquivoLog, &cfgLog, &statsBuffer, duracaoReal);
        consumidorSalvarStatsLog(cenario->arquivoLog, &statsProc);
    }

    if (arquivoLogConsolidado != NULL && arquivoLogConsolidado[0] != '\0') {
        salvarLogExecucao(arquivoLogConsolidado, &cfgLog, &statsBuffer, duracaoReal);
        consumidorSalvarStatsLog(arquivoLogConsolidado, &statsProc);
    }

    bufferDestruir(&buffer);
    return 0;
}

static int executarBateriaExperimentos(const char *ip, int porta, int duracaoPorCenarioSeg, bool simulado) {
    // Limpa logs anteriores da bateria para evitar mistura de execucoes antigas
    remove("exp2_buffering.log");
    remove("exp3_concorrencia.log");
    remove("exp4_sobrecarga.log");
    remove("experimentos_2_3_4_completo.log");

    // Bateria completa cobrindo Experimentos 2, 3 e 4 sob a mesma taxa de aquisicao
    const CenarioExecucao bateria[] = {
        // Experimento 2 - Buffering: tamanhos 10, 100 e 1000 (Blocking vs Drop Oldest)
        { "Exp 2.1 - Buffer 10 | Blocking",      "exp2_buffering.log",    10, POLITICA_BLOCKING,    1, 45, duracaoPorCenarioSeg },
        { "Exp 2.2 - Buffer 10 | Drop Oldest",   "exp2_buffering.log",    10, POLITICA_DROP_OLDEST, 1, 45, duracaoPorCenarioSeg },
        { "Exp 2.3 - Buffer 100 | Blocking",     "exp2_buffering.log",   100, POLITICA_BLOCKING,    1, 45, duracaoPorCenarioSeg },
        { "Exp 2.4 - Buffer 100 | Drop Oldest",  "exp2_buffering.log",   100, POLITICA_DROP_OLDEST, 1, 45, duracaoPorCenarioSeg },
        { "Exp 2.5 - Buffer 1000 | Blocking",    "exp2_buffering.log",  1000, POLITICA_BLOCKING,    1, 45, duracaoPorCenarioSeg },
        { "Exp 2.6 - Buffer 1000 | Drop Oldest", "exp2_buffering.log",  1000, POLITICA_DROP_OLDEST, 1, 45, duracaoPorCenarioSeg },

        // Experimento 3 - Concorrencia: 1 consumidor vs 2 consumidores
        { "Exp 3.1 - 1 Consumidor | Blocking",     "exp3_concorrencia.log", 50, POLITICA_BLOCKING,    1, 60, duracaoPorCenarioSeg },
        { "Exp 3.2 - 2 Consumidores | Blocking",   "exp3_concorrencia.log", 50, POLITICA_BLOCKING,    2, 60, duracaoPorCenarioSeg },
        { "Exp 3.3 - 1 Consumidor | Drop Oldest",  "exp3_concorrencia.log", 50, POLITICA_DROP_OLDEST, 1, 60, duracaoPorCenarioSeg },
        { "Exp 3.4 - 2 Consumidores | Drop Oldest","exp3_concorrencia.log", 50, POLITICA_DROP_OLDEST, 2, 60, duracaoPorCenarioSeg },

        // Experimento 4 - Sobrecarga: processamento muito mais lento que aquisicao (80 ms/amostra)
        { "Exp 4.1 - Sobrecarga | Blocking",     "exp4_sobrecarga.log",   50, POLITICA_BLOCKING,    1, 100, duracaoPorCenarioSeg },
        { "Exp 4.2 - Sobrecarga | Drop Oldest",  "exp4_sobrecarga.log",   50, POLITICA_DROP_OLDEST, 1, 100, duracaoPorCenarioSeg }
    };

    int totalCenarios = (int)(sizeof(bateria) / sizeof(bateria[0]));
    printf("\n>>> INICIANDO BATERIA AUTOMATIZADA DOS EXPERIMENTOS 2, 3 E 4 <<<\n");
    printf("Alvo: %s:%d | Modo: %s | Cenarios: %d | Duracao por cenario: %d s\n\n",
           ip, porta, simulado ? "SIMULADO" : "SMARTPHONE REAL (phyphox)",
           totalCenarios, duracaoPorCenarioSeg);

    for (int i = 0; i < totalCenarios; i++) {
        printf("[%d/%d] ", i + 1, totalCenarios);
        if (executarCenarioIntegrado(&bateria[i], ip, porta, 20, simulado,
                                     "experimentos_2_3_4_completo.log") != 0) {
            fprintf(stderr, "[erro] Falha durante o cenario %d. Abortando bateria.\n", i + 1);
            return 1;
        }
        if (i + 1 < totalCenarios) {
            dormirMs(500);
        }
    }

    printf(">>> BATERIA CONCLUIDA COM SUCESSO! <<<\n");
    printf("Arquivos gerados:\n");
    printf("  - exp2_buffering.log\n");
    printf("  - exp3_concorrencia.log\n");
    printf("  - exp4_sobrecarga.log\n");
    printf("  - experimentos_2_3_4_completo.log\n");
    return 0;
}

int main(int argc, char **argv) {
    const char *ip = NULL;
    int porta = 8080;
    int duracaoSeg = 15;
    int tamanhoBuffer = 100;
    PoliticaBuffer politica = POLITICA_BLOCKING;
    int qtdConsumidores = 1;
    int atrasoMs = 0;
    const char *arquivoLog = "execucao.log";
    bool modoSingle = false;
    bool simulado = false;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            imprimirAjuda(argv[0]);
            return 0;
        } else if (strcmp(argv[i], "--ip") == 0 && i + 1 < argc) {
            ip = argv[++i];
        } else if (strcmp(argv[i], "--porta") == 0 && i + 1 < argc) {
            porta = atoi(argv[++i]);
        } else if (strcmp(argv[i], "--duracao") == 0 && i + 1 < argc) {
            duracaoSeg = atoi(argv[++i]);
        } else if (strcmp(argv[i], "--buffer") == 0 && i + 1 < argc) {
            tamanhoBuffer = atoi(argv[++i]);
        } else if (strcmp(argv[i], "--politica") == 0 && i + 1 < argc) {
            politica = parsePolitica(argv[++i]);
        } else if (strcmp(argv[i], "--consumidores") == 0 && i + 1 < argc) {
            qtdConsumidores = atoi(argv[++i]);
        } else if (strcmp(argv[i], "--atraso") == 0 && i + 1 < argc) {
            atrasoMs = atoi(argv[++i]);
        } else if (strcmp(argv[i], "--log") == 0 && i + 1 < argc) {
            arquivoLog = argv[++i];
        } else if (strcmp(argv[i], "--single") == 0) {
            modoSingle = true;
        } else if (strcmp(argv[i], "--sim") == 0) {
            simulado = true;
        } else if (argv[i][0] != '-' && ip == NULL) {
            ip = argv[i];
        } else {
            fprintf(stderr, "Argumento desconhecido: %s\n\n", argv[i]);
            imprimirAjuda(argv[0]);
            return 1;
        }
    }

    if (ip == NULL) {
        if (simulado) {
            ip = "127.0.0.1";
        } else {
            fprintf(stderr, "Erro: informe o IP do smartphone via --ip <IP> (ou use --sim para teste offline).\n\n");
            imprimirAjuda(argv[0]);
            return 1;
        }
    }

    if (!modoSingle) {
        return executarBateriaExperimentos(ip, porta, duracaoSeg, simulado);
    }

    CenarioExecucao cenarioIndividual = {
        .nomeExperimento = "Execucao Individual - Mobile I/O Manager",
        .arquivoLog = arquivoLog,
        .tamanhoBuffer = tamanhoBuffer,
        .politica = politica,
        .qtdConsumidores = qtdConsumidores,
        .atrasoConsumidorMs = atrasoMs,
        .duracaoSeg = duracaoSeg
    };

    return executarCenarioIntegrado(&cenarioIndividual, ip, porta, 20, simulado, NULL);
}
