// Experimento 1 - aquisicao com smartphone (phyphox)
// Uso:  ./exp1 <IP_DO_CELULAR> [duracao_seg] [sim]
//   ex.: ./exp1 192.168.0.15 60
//        ./exp1 0 5 sim        (teste sem celular)
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include "buffer.h"
#include "io_mobile.h"
#include "logger.h"

// Consumidor simples e rapido (sem atraso) so para esvaziar o buffer
static void *consumidorSimples(void *arg) {
    BufferCircular *buf = (BufferCircular *)arg;
    Amostra a;
    while (bufferRemover(buf, &a)) { /* processamento do Integrante 3 entra aqui */ }
    return NULL;
}

int main(int argc, char **argv) {
    if (argc < 2) {
        printf("Uso: %s <IP_DO_CELULAR> [duracao_seg] [sim]\n", argv[0]);
        return 1;
    }
    const char *ip = argv[1];
    int duracao = (argc >= 3) ? atoi(argv[2]) : 60;
    bool simulado = (argc >= 4 && strcmp(argv[3], "sim") == 0);

    BufferCircular buf;
    if (bufferInicializar(&buf, 100, POLITICA_BLOCKING) != 0) {
        fprintf(stderr, "Falha ao inicializar o buffer\n");
        return 1;
    }

    ConfigProdutor prod;
    produtorConfigPadrao(&prod, &buf, ip);
    prod.duracaoSeg = duracao;
    prod.simulado = simulado;

    pthread_t tProd, tCons;
    pthread_create(&tCons, NULL, consumidorSimples, &buf);
    pthread_create(&tProd, NULL, produtorMobile, &prod);
    pthread_join(tProd, NULL);
    pthread_join(tCons, NULL);

    Estatisticas st = bufferObterEstatisticas(&buf);
    ConfigExecucao cfg;
    memset(&cfg, 0, sizeof(cfg));
    snprintf(cfg.nomeExperimento, sizeof(cfg.nomeExperimento), "Experimento 1 - Aquisicao smartphone");
    snprintf(cfg.sensor, sizeof(cfg.sensor), "Acelerometro");
    cfg.tamanhoBuffer = 100;
    cfg.politica = POLITICA_BLOCKING;
    cfg.qtdConsumidores = 1;
    cfg.atrasoConsumidorMs = 0;

    exibirResumoExecucao(&cfg, &st, prod.tempoExecucaoSeg);
    salvarLogExecucao("exp1.log", &cfg, &st, prod.tempoExecucaoSeg);

    printf("Requisicoes: %llu | Falhas HTTP: %llu | Falhas parse: %llu | Repetidas: %llu\n",
           (unsigned long long)prod.requisicoes, (unsigned long long)prod.falhasHttp,
           (unsigned long long)prod.falhasParse, (unsigned long long)prod.repetidas);

    bufferDestruir(&buf);
    return 0;
}
