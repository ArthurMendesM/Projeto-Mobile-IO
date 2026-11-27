#include <stdlib.h>
#include <string.h>
#include "buffer.h"

// Aloca o vetor do buffer e inicializa mutex e variaveis de condicao
int bufferInicializar(BufferCircular *buffer, int capacidade, PoliticaBuffer politica) {
    if (buffer == NULL || capacidade <= 0) {
        return -1;
    }

    buffer->dados = (Amostra *)malloc((size_t)capacidade * sizeof(Amostra));
    if (buffer->dados == NULL) {
        return -1;
    }

    buffer->capacidade = capacidade;
    buffer->inicio = 0;
    buffer->fim = 0;
    buffer->quantidade = 0;
    buffer->politica = politica;
    buffer->encerrado = false;
    memset(&buffer->stats, 0, sizeof(Estatisticas));

    if (pthread_mutex_init(&buffer->mutex, NULL) != 0) {
        free(buffer->dados);
        buffer->dados = NULL;
        return -1;
    }

    if (pthread_cond_init(&buffer->naoCheio, NULL) != 0) {
        pthread_mutex_destroy(&buffer->mutex);
        free(buffer->dados);
        buffer->dados = NULL;
        return -1;
    }

    if (pthread_cond_init(&buffer->naoVazio, NULL) != 0) {
        pthread_cond_destroy(&buffer->naoCheio);
        pthread_mutex_destroy(&buffer->mutex);
        free(buffer->dados);
        buffer->dados = NULL;
        return -1;
    }

    return 0;
}

// Insere uma amostra aplicando a politica configurada (Blocking ou Drop Oldest)
bool bufferInserir(BufferCircular *buffer, Amostra amostra) {
    if (buffer == NULL) {
        return false;
    }

    pthread_mutex_lock(&buffer->mutex);

    if (buffer->politica == POLITICA_BLOCKING) {
        // Enquanto o buffer estiver cheio e ativo, o produtor dorme aguardando vaga
        while (buffer->quantidade == buffer->capacidade && !buffer->encerrado) {
            buffer->stats.bloqueiosProdutor++;
            pthread_cond_wait(&buffer->naoCheio, &buffer->mutex);
        }

        if (buffer->encerrado) {
            pthread_mutex_unlock(&buffer->mutex);
            return false;
        }
    } else {
        // Politica Drop Oldest: nunca bloqueia o produtor
        if (buffer->encerrado) {
            pthread_mutex_unlock(&buffer->mutex);
            return false;
        }

        if (buffer->quantidade == buffer->capacidade) {
            // Avanca o inicio para descartar a amostra mais antiga
            buffer->inicio = (buffer->inicio + 1) % buffer->capacidade;
            buffer->quantidade--;
            buffer->stats.amostrasDescartadas++;
        }
    }

    // Insere a nova amostra no final da fila circular
    buffer->dados[buffer->fim] = amostra;
    buffer->fim = (buffer->fim + 1) % buffer->capacidade;
    buffer->quantidade++;
    buffer->stats.amostrasRecebidas++;

    // Acorda uma thread consumidora que esteja esperando dados
    pthread_cond_signal(&buffer->naoVazio);
    pthread_mutex_unlock(&buffer->mutex);

    return true;
}

// Remove a amostra mais antiga do buffer para processamento
bool bufferRemover(BufferCircular *buffer, Amostra *destino) {
    if (buffer == NULL || destino == NULL) {
        return false;
    }

    pthread_mutex_lock(&buffer->mutex);

    // Enquanto nao houver dados e o sistema ainda estiver ativo, o consumidor dorme
    while (buffer->quantidade == 0 && !buffer->encerrado) {
        pthread_cond_wait(&buffer->naoVazio, &buffer->mutex);
    }

    // So encerra o consumidor quando o buffer estiver sinalizado E totalmente drenado
    if (buffer->quantidade == 0 && buffer->encerrado) {
        pthread_mutex_unlock(&buffer->mutex);
        return false;
    }

    // Retira a amostra do inicio da fila circular
    *destino = buffer->dados[buffer->inicio];
    buffer->inicio = (buffer->inicio + 1) % buffer->capacidade;
    buffer->quantidade--;
    buffer->stats.amostrasProcessadas++;

    // Avisa o produtor que abriu espaco livre (essencial na politica Blocking)
    pthread_cond_signal(&buffer->naoCheio);
    pthread_mutex_unlock(&buffer->mutex);

    return true;
}

// Sinaliza o fim da execucao e acorda todas as threads bloqueadas para evitar deadlock
void bufferEncerrar(BufferCircular *buffer) {
    if (buffer == NULL) {
        return;
    }

    pthread_mutex_lock(&buffer->mutex);
    buffer->encerrado = true;
    pthread_cond_broadcast(&buffer->naoCheio);
    pthread_cond_broadcast(&buffer->naoVazio);
    pthread_mutex_unlock(&buffer->mutex);
}

// Retorna uma copia consistente das estatisticas sob protecao do mutex
Estatisticas bufferObterEstatisticas(BufferCircular *buffer) {
    Estatisticas copia;
    memset(&copia, 0, sizeof(Estatisticas));

    if (buffer == NULL) {
        return copia;
    }

    pthread_mutex_lock(&buffer->mutex);
    copia = buffer->stats;
    pthread_mutex_unlock(&buffer->mutex);

    return copia;
}

// Libera os recursos de sincronizacao e a memoria dinamica do buffer
void bufferDestruir(BufferCircular *buffer) {
    if (buffer == NULL) {
        return;
    }

    pthread_mutex_destroy(&buffer->mutex);
    pthread_cond_destroy(&buffer->naoCheio);
    pthread_cond_destroy(&buffer->naoVazio);
    free(buffer->dados);

    buffer->dados = NULL;
    buffer->capacidade = 0;
    buffer->quantidade = 0;
}