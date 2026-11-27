#include <stdio.h>
#include <string.h>
#include <inttypes.h>
#include <pthread.h>
#include "tipos.h"
#include "buffer.h"
#include "logger.h"

#define MAX_CONSUMIDORES_TESTE 4

typedef struct {
    BufferCircular *buffer;
    int totalAmostras;
    int intervaloMs;
} ArgsProdutor;

typedef struct {
    BufferCircular *buffer;
    int idConsumidor;
    int atrasoMs;
    uint64_t consumidasLocal;
} ArgsConsumidor;

// Simula o smartphone enviando amostras do acelerometro em ritmo constante
static void *threadProdutoraSimulada(void *arg) {
    ArgsProdutor *dados = (ArgsProdutor *)arg;

    for (int i = 1; i <= dados->totalAmostras; i++) {
        Amostra amostra;
        amostra.id = (uint64_t)i;
        amostra.timestamp = obterTempoAtualSegundos();
        amostra.x = 0.1 * i;
        amostra.y = -0.05 * i;
        amostra.z = 9.81;
        strncpy(amostra.sensor, "Acelerometro (Simulado)", sizeof(amostra.sensor) - 1);
        amostra.sensor[sizeof(amostra.sensor) - 1] = '\0';

        bufferInserir(dados->buffer, amostra);
        dormirMs(dados->intervaloMs);
    }

    // Avisa que nao chegarao mais amostras
    bufferEncerrar(dados->buffer);
    return NULL;
}

// Simula um consumidor processando as amostras com atraso configuravel
static void *threadConsumidoraSimulada(void *arg) {
    ArgsConsumidor *dados = (ArgsConsumidor *)arg;
    Amostra amostra;

    while (bufferRemover(dados->buffer, &amostra)) {
        dormirMs(dados->atrasoMs);
        dados->consumidasLocal++;
    }

    return NULL;
}

// Executa um cenario completo de teste e valida a invariante do buffer
static void executarCenario(const char *nome, int tamBuffer, PoliticaBuffer politica,
                            int totalAmostras, int intervaloProdMs, int qtdConsumidores, int atrasoConsMs) {
    BufferCircular buffer;
    if (bufferInicializar(&buffer, tamBuffer, politica) != 0) {
        printf("Erro ao inicializar o buffer no cenario: %s\n", nome);
        return;
    }

    pthread_t produtor;
    pthread_t consumidores[MAX_CONSUMIDORES_TESTE];
    ArgsConsumidor argsCons[MAX_CONSUMIDORES_TESTE];

    ArgsProdutor argsProd = { &buffer, totalAmostras, intervaloProdMs };

    double inicio = obterTempoAtualSegundos();

    for (int i = 0; i < qtdConsumidores; i++) {
        argsCons[i].buffer = &buffer;
        argsCons[i].idConsumidor = i + 1;
        argsCons[i].atrasoMs = atrasoConsMs;
        argsCons[i].consumidasLocal = 0;
        pthread_create(&consumidores[i], NULL, threadConsumidoraSimulada, &argsCons[i]);
    }

    pthread_create(&produtor, NULL, threadProdutoraSimulada, &argsProd);

    pthread_join(produtor, NULL);
    for (int i = 0; i < qtdConsumidores; i++) {
        pthread_join(consumidores[i], NULL);
    }

    double duracao = obterTempoAtualSegundos() - inicio;
    Estatisticas stats = bufferObterEstatisticas(&buffer);

    ConfigExecucao config;
    strncpy(config.nomeExperimento, nome, sizeof(config.nomeExperimento) - 1);
    config.nomeExperimento[sizeof(config.nomeExperimento) - 1] = '\0';
    strncpy(config.sensor, "Acelerometro (Simulado)", sizeof(config.sensor) - 1);
    config.sensor[sizeof(config.sensor) - 1] = '\0';
    config.tamanhoBuffer = tamBuffer;
    config.politica = politica;
    config.qtdConsumidores = qtdConsumidores;
    config.atrasoConsumidorMs = atrasoConsMs;

    exibirResumoExecucao(&config, &stats, duracao);
    salvarLogExecucao("teste_estudante1.log", &config, &stats, duracao);

    // Confere se a soma das threads consumidoras bate com as estatisticas globais
    uint64_t somaLocal = 0;
    for (int i = 0; i < qtdConsumidores; i++) {
        printf("  -> Consumidor #%d processou %" PRIu64 " amostras\n",
               argsCons[i].idConsumidor, argsCons[i].consumidasLocal);
        somaLocal += argsCons[i].consumidasLocal;
    }

    bool invarianteOk = (stats.amostrasRecebidas == stats.amostrasProcessadas + stats.amostrasDescartadas) &&
                        (somaLocal == stats.amostrasProcessadas);

    printf("  -> Validacao de integridade: %s\n\n", invarianteOk ? "OK" : "FALHA");

    bufferDestruir(&buffer);
}

int main(void) {
    printf("=== TESTE ISOLADO DA INFRAESTRUTURA DE BUFFER E CONCORRENCIA (ESTUDANTE 1) ===\n\n");

    // Limpa log anterior de teste para manter saida limpa
    remove("teste_estudante1.log");

    // Cenario 1: Sobrecarga em Blocking (produtor 10ms, consumidor 40ms, buffer 5)
    // Esperado: 0 descartes, varios bloqueios do produtor, tempo total maior
    executarCenario("Teste 1 - Sobrecarga Blocking (1 consumidor)",
                    5, POLITICA_BLOCKING, 30, 10, 1, 40);

    // Cenario 2: Mesma sobrecarga em Drop Oldest
    // Esperado: 0 bloqueios do produtor, descartes > 0, tempo total bem menor
    executarCenario("Teste 2 - Sobrecarga Drop Oldest (1 consumidor)",
                    5, POLITICA_DROP_OLDEST, 30, 10, 1, 40);

    // Cenario 3: Concorrencia com 2 consumidores sob Drop Oldest
    // Esperado: trabalho dividido entre 2 threads, menos descartes e integridade OK
    executarCenario("Teste 3 - Concorrencia Drop Oldest (2 consumidores)",
                    10, POLITICA_DROP_OLDEST, 50, 10, 2, 35);

    printf("Log gerado com sucesso em: teste_estudante1.log\n");
    return 0;
}