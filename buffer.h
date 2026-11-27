#ifndef BUFFER_H
#define BUFFER_H

#include <pthread.h>
#include <stdbool.h>
#include "tipos.h"

// Estrutura do buffer circular sincronizado para produtor-consumidor
typedef struct {
    Amostra *dados;
    int capacidade;
    int inicio;
    int fim;
    int quantidade;
    PoliticaBuffer politica;
    bool encerrado;

    pthread_mutex_t mutex;
    pthread_cond_t naoCheio;
    pthread_cond_t naoVazio;

    Estatisticas stats;
} BufferCircular;

// Ciclo de vida do buffer
int bufferInicializar(BufferCircular *buffer, int capacidade, PoliticaBuffer politica);
void bufferEncerrar(BufferCircular *buffer);
void bufferDestruir(BufferCircular *buffer);

// Operacoes concorrentes (chamadas por produtor e consumidores)
bool bufferInserir(BufferCircular *buffer, Amostra amostra);
bool bufferRemover(BufferCircular *buffer, Amostra *destino);

// Leitura segura das estatisticas acumuladas
Estatisticas bufferObterEstatisticas(BufferCircular *buffer);

#endif // BUFFER_H