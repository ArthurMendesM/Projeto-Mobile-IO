#ifndef CONSUMIDOR_H
#define CONSUMIDOR_H

#include <stdint.h>
#include "buffer.h"

// Estatisticas de processamento calculadas pelas threads consumidoras
typedef struct {
    uint64_t totalProcessadas;
    double somaX;
    double somaY;
    double somaZ;
    double somaMagnitude;

    double minX;
    double minY;
    double minZ;
    double minMagnitude;

    double maxX;
    double maxY;
    double maxZ;
    double maxMagnitude;
} StatsProcessamento;

// Argumentos individuais passados para cada thread consumidora
typedef struct {
    BufferCircular *buffer;
    int idConsumidor;
    int atrasoMs;
    StatsProcessamento stats;
} ArgsConsumidor;

// Inicializa a estrutura de estatisticas de processamento
void consumidorInicializarStats(StatsProcessamento *stats);

// Rotina executada por cada thread consumidora (pthread_create)
void *threadConsumidora(void *arg);

// Consolida as metricas locais de todas as threads consumidoras apos pthread_join
StatsProcessamento consumidorAgregarStats(const ArgsConsumidor *lista, int qtdConsumidores);

// Exibe media, minimo e maximo (eixos X, Y, Z e magnitude) no terminal
void consumidorExibirStats(const StatsProcessamento *stats, int qtdConsumidores);

// Grava o complemento de processamento (media, min, max) no arquivo de log
int consumidorSalvarStatsLog(const char *nomeArquivo, const StatsProcessamento *stats);

#endif // CONSUMIDOR_H
