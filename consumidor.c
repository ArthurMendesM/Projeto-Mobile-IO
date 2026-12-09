#include <stdio.h>
#include <math.h>
#include <float.h>
#include <inttypes.h>
#include "consumidor.h"
#include "logger.h"

void consumidorInicializarStats(StatsProcessamento *stats) {
    if (stats == NULL) {
        return;
    }

    stats->totalProcessadas = 0;
    stats->somaX = 0.0;
    stats->somaY = 0.0;
    stats->somaZ = 0.0;
    stats->somaMagnitude = 0.0;

    stats->minX = DBL_MAX;
    stats->minY = DBL_MAX;
    stats->minZ = DBL_MAX;
    stats->minMagnitude = DBL_MAX;

    stats->maxX = -DBL_MAX;
    stats->maxY = -DBL_MAX;
    stats->maxZ = -DBL_MAX;
    stats->maxMagnitude = -DBL_MAX;
}

void *threadConsumidora(void *arg) {
    ArgsConsumidor *args = (ArgsConsumidor *)arg;
    if (args == NULL || args->buffer == NULL) {
        return NULL;
    }

    consumidorInicializarStats(&args->stats);

    Amostra amostra;
    // Bloqueia quando o buffer esta vazio; encerra apenas quando bufferEncerrar()
    // foi sinalizado e todas as amostras pendentes foram drenadas.
    while (bufferRemover(args->buffer, &amostra)) {
        double mag = sqrt((amostra.x * amostra.x) +
                          (amostra.y * amostra.y) +
                          (amostra.z * amostra.z));

        args->stats.totalProcessadas++;
        args->stats.somaX += amostra.x;
        args->stats.somaY += amostra.y;
        args->stats.somaZ += amostra.z;
        args->stats.somaMagnitude += mag;

        if (amostra.x < args->stats.minX) args->stats.minX = amostra.x;
        if (amostra.y < args->stats.minY) args->stats.minY = amostra.y;
        if (amostra.z < args->stats.minZ) args->stats.minZ = amostra.z;
        if (mag < args->stats.minMagnitude) args->stats.minMagnitude = mag;

        if (amostra.x > args->stats.maxX) args->stats.maxX = amostra.x;
        if (amostra.y > args->stats.maxY) args->stats.maxY = amostra.y;
        if (amostra.z > args->stats.maxZ) args->stats.maxZ = amostra.z;
        if (mag > args->stats.maxMagnitude) args->stats.maxMagnitude = mag;

        // Simula carga computacional / latencia de processamento (Experimento 4)
        if (args->atrasoMs > 0) {
            dormirMs(args->atrasoMs);
        }
    }

    return NULL;
}

StatsProcessamento consumidorAgregarStats(const ArgsConsumidor *lista, int qtdConsumidores) {
    StatsProcessamento total;
    consumidorInicializarStats(&total);

    if (lista == NULL || qtdConsumidores <= 0) {
        return total;
    }

    for (int i = 0; i < qtdConsumidores; i++) {
        const StatsProcessamento *local = &lista[i].stats;
        if (local->totalProcessadas == 0) {
            continue;
        }

        total.totalProcessadas += local->totalProcessadas;
        total.somaX += local->somaX;
        total.somaY += local->somaY;
        total.somaZ += local->somaZ;
        total.somaMagnitude += local->somaMagnitude;

        if (local->minX < total.minX) total.minX = local->minX;
        if (local->minY < total.minY) total.minY = local->minY;
        if (local->minZ < total.minZ) total.minZ = local->minZ;
        if (local->minMagnitude < total.minMagnitude) total.minMagnitude = local->minMagnitude;

        if (local->maxX > total.maxX) total.maxX = local->maxX;
        if (local->maxY > total.maxY) total.maxY = local->maxY;
        if (local->maxZ > total.maxZ) total.maxZ = local->maxZ;
        if (local->maxMagnitude > total.maxMagnitude) total.maxMagnitude = local->maxMagnitude;
    }

    return total;
}

void consumidorExibirStats(const StatsProcessamento *stats, int qtdConsumidores) {
    if (stats == NULL) {
        return;
    }

    if (stats->totalProcessadas == 0) {
        printf("[Processamento] Nenhuma amostra foi processada.\n\n");
        return;
    }

    double n = (double)stats->totalProcessadas;
    printf("[Processamento (%d consumidor%s) - %" PRIu64 " amostras]\n",
           qtdConsumidores, (qtdConsumidores > 1) ? "es" : "", stats->totalProcessadas);
    printf("  Eixo X    -> Media: %8.4f | Min: %8.4f | Max: %8.4f\n",
           stats->somaX / n, stats->minX, stats->maxX);
    printf("  Eixo Y    -> Media: %8.4f | Min: %8.4f | Max: %8.4f\n",
           stats->somaY / n, stats->minY, stats->maxY);
    printf("  Eixo Z    -> Media: %8.4f | Min: %8.4f | Max: %8.4f\n",
           stats->somaZ / n, stats->minZ, stats->maxZ);
    printf("  Magnitude -> Media: %8.4f | Min: %8.4f | Max: %8.4f\n\n",
           stats->somaMagnitude / n, stats->minMagnitude, stats->maxMagnitude);
}

int consumidorSalvarStatsLog(const char *nomeArquivo, const StatsProcessamento *stats) {
    if (nomeArquivo == NULL || stats == NULL) {
        return -1;
    }

    FILE *arquivo = fopen(nomeArquivo, "a");
    if (arquivo == NULL) {
        return -1;
    }

    if (stats->totalProcessadas == 0) {
        fprintf(arquivo, "Processamento: nenhuma amostra processada.\n\n");
    } else {
        double n = (double)stats->totalProcessadas;
        fprintf(arquivo, "Metricas de Processamento (Acelerometro):\n");
        fprintf(arquivo, "  X (m/s^2):         media=%.4f, min=%.4f, max=%.4f\n",
                stats->somaX / n, stats->minX, stats->maxX);
        fprintf(arquivo, "  Y (m/s^2):         media=%.4f, min=%.4f, max=%.4f\n",
                stats->somaY / n, stats->minY, stats->maxY);
        fprintf(arquivo, "  Z (m/s^2):         media=%.4f, min=%.4f, max=%.4f\n",
                stats->somaZ / n, stats->minZ, stats->maxZ);
        fprintf(arquivo, "  Magnitude |a|:     media=%.4f, min=%.4f, max=%.4f\n\n",
                stats->somaMagnitude / n, stats->minMagnitude, stats->maxMagnitude);
    }

    fclose(arquivo);
    return 0;
}
