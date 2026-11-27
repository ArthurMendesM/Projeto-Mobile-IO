#ifndef LOGGER_H
#define LOGGER_H

#include "tipos.h"

// Converte o enum da politica para texto legivel
const char *nomePolitica(PoliticaBuffer politica);

// Imprime um resumo padronizado no terminal
void exibirResumoExecucao(const ConfigExecucao *config, const Estatisticas *stats, double tempoExecucaoSeg);

// Grava os resultados no arquivo de log exigido pelo projeto
int salvarLogExecucao(const char *nomeArquivo, const ConfigExecucao *config,
                      const Estatisticas *stats, double tempoExecucaoSeg);

// Utilitarios portaveis de tempo (Windows e Linux) para uso de todos no grupo
double obterTempoAtualSegundos(void);
void dormirMs(int milissegundos);

#endif // LOGGER_H