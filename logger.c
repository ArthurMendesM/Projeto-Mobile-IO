#ifndef _WIN32
#define _POSIX_C_SOURCE 199309L
#endif

#include <stdio.h>
#include <time.h>
#include <inttypes.h>
#include "logger.h"

#ifdef _WIN32
#include <windows.h>
#endif

const char *nomePolitica(PoliticaBuffer politica) {
    return (politica == POLITICA_BLOCKING) ? "Blocking (Politica A)" : "Drop Oldest (Politica B)";
}

// Retorna o tempo de relogio em segundos com alta precisao
double obterTempoAtualSegundos(void) {
#ifdef _WIN32
    LARGE_INTEGER freq, contador;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&contador);
    return (double)contador.QuadPart / (double)freq.QuadPart;
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec / 1e9;
#endif
}

// Pausa a thread atual por uma quantidade de milissegundos
void dormirMs(int milissegundos) {
    if (milissegundos <= 0) {
        return;
    }
#ifdef _WIN32
    Sleep((DWORD)milissegundos);
#else
    struct timespec req;
    req.tv_sec = milissegundos / 1000;
    req.tv_nsec = (long)(milissegundos % 1000) * 1000000L;
    nanosleep(&req, NULL);
#endif
}

// Escreve o bloco formatado em qualquer fluxo (stdout ou arquivo)
static void escreverRelatorioFluxo(FILE *destino, const char *horario, const ConfigExecucao *config,
                                   const Estatisticas *stats, double tempoExecucaoSeg) {
    double taxaAquisicao = (tempoExecucaoSeg > 0.0) ? ((double)stats->amostrasRecebidas / tempoExecucaoSeg) : 0.0;
    double taxaProcessamento = (tempoExecucaoSeg > 0.0) ? ((double)stats->amostrasProcessadas / tempoExecucaoSeg) : 0.0;
    double taxaDescarte = (stats->amostrasRecebidas > 0)
                              ? (100.0 * (double)stats->amostrasDescartadas / (double)stats->amostrasRecebidas)
                              : 0.0;

    fprintf(destino, "--------------------------------------------------\n");
    fprintf(destino, "Experimento:          %s\n", config->nomeExperimento);
    fprintf(destino, "Horario da execucao:  %s\n", horario);
    fprintf(destino, "Sensor:               %s\n", config->sensor);
    fprintf(destino, "Tamanho do buffer:    %d posicoes\n", config->tamanhoBuffer);
    fprintf(destino, "Politica de buffer:   %s\n", nomePolitica(config->politica));
    fprintf(destino, "Consumidores:         %d\n", config->qtdConsumidores);
    fprintf(destino, "Atraso consumidor:    %d ms\n", config->atrasoConsumidorMs);
    fprintf(destino, "Tempo de execucao:    %.3f s\n", tempoExecucaoSeg);
    fprintf(destino, "Amostras recebidas:   %" PRIu64 "\n", stats->amostrasRecebidas);
    fprintf(destino, "Amostras processadas: %" PRIu64 "\n", stats->amostrasProcessadas);
    fprintf(destino, "Amostras descartadas: %" PRIu64 " (%.2f%%)\n", stats->amostrasDescartadas, taxaDescarte);
    fprintf(destino, "Bloqueios produtor:   %" PRIu64 "\n", stats->bloqueiosProdutor);
    fprintf(destino, "Taxa de aquisicao:    %.2f amostras/s\n", taxaAquisicao);
    fprintf(destino, "Taxa processamento:   %.2f amostras/s\n", taxaProcessamento);
    fprintf(destino, "--------------------------------------------------\n\n");
}

void exibirResumoExecucao(const ConfigExecucao *config, const Estatisticas *stats, double tempoExecucaoSeg) {
    char horario[32];
    time_t agora = time(NULL);
    struct tm *infoTempo = localtime(&agora);
    strftime(horario, sizeof(horario), "%d/%m/%Y %H:%M:%S", infoTempo);

    escreverRelatorioFluxo(stdout, horario, config, stats, tempoExecucaoSeg);
}

int salvarLogExecucao(const char *nomeArquivo, const ConfigExecucao *config,
                      const Estatisticas *stats, double tempoExecucaoSeg) {
    if (nomeArquivo == NULL || config == NULL || stats == NULL) {
        return -1;
    }

    // Modo "a" (append) preserva execucoes anteriores no mesmo arquivo de log
    FILE *arquivo = fopen(nomeArquivo, "a");
    if (arquivo == NULL) {
        return -1;
    }

    char horario[32];
    time_t agora = time(NULL);
    struct tm *infoTempo = localtime(&agora);
    strftime(horario, sizeof(horario), "%d/%m/%Y %H:%M:%S", infoTempo);

    escreverRelatorioFluxo(arquivo, horario, config, stats, tempoExecucaoSeg);
    fclose(arquivo);
    return 0;
}