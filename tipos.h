#ifndef TIPOS_H
#define TIPOS_H

#include <stdint.h>
#include <stdbool.h>

// Politicas de gerenciamento quando o buffer circular fica cheio
typedef enum {
    POLITICA_BLOCKING = 0,    // Politica A: produtor aguarda espaco livre
    POLITICA_DROP_OLDEST = 1  // Politica B: descarta a amostra mais antiga
} PoliticaBuffer;

// Representa uma amostra capturada de um sensor do smartphone
typedef struct {
    uint64_t id;
    double timestamp;
    double x;
    double y;
    double z;
    char sensor[32];
} Amostra;

// Contadores de desempenho exigidos nos experimentos
typedef struct {
    uint64_t amostrasRecebidas;
    uint64_t amostrasProcessadas;
    uint64_t amostrasDescartadas;
    uint64_t bloqueiosProdutor;
} Estatisticas;

// Parametros de uma execucao (usado no registro de logs)
typedef struct {
    char nomeExperimento[64];
    char sensor[32];
    int tamanhoBuffer;
    PoliticaBuffer politica;
    int qtdConsumidores;
    int atrasoConsumidorMs;
} ConfigExecucao;

#endif // TIPOS_H