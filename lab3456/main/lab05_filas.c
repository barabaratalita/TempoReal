#include <stdint.h>
#include <stdio.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "esp_log.h"

#include "comum.h"
#include "pinos.h"
#include "lab05_filas.h"

static const char *TAG = "LAB05";

#define TAXA_AMOSTRAGEM_HZ   100
#define PERIODO_AMOSTRA_MS   (1000 / TAXA_AMOSTRAGEM_HZ)   /* 10 ms */
#define TAMANHO_JANELA       100     /* media a cada 100 amostras */
#define TAMANHO_FILA         50

/* A Tarefa 1 tem prioridade maior para manter o periodo de amostragem
 * estavel mesmo enquanto a Tarefa 2 imprime. */
#define TAREFA1_STACK_SIZE   3072
#define TAREFA2_STACK_SIZE   4096
#define TAREFA1_PRIORIDADE   6
#define TAREFA2_PRIORIDADE   5

static QueueHandle_t fila_amostras = NULL;

/* Tarefa 1: amostra a 100 Hz e envia cada amostra pela fila */
static void tarefa1_amostragem(void *pv)
{
    (void)pv;
    TickType_t ultimo_despertar = xTaskGetTickCount();

    for (;;) {
        vTaskDelayUntil(&ultimo_despertar, pdMS_TO_TICKS(PERIODO_AMOSTRA_MS));

        int amostra = 0;
        if (!adc_comum_ler(&amostra)) {
            continue;
        }

        /* Timeout 0: nunca bloqueia, para nao perder o periodo */
        if (xQueueSend(fila_amostras, &amostra, 0) != pdTRUE) {
            ESP_LOGW(TAG, "Fila cheia: amostra descartada");
        }
    }
}

/* Tarefa 2: guarda no vetor e, a cada 100 amostras, exibe a media */
static void tarefa2_media(void *pv)
{
    (void)pv;

    int vetor[TAMANHO_JANELA];
    int indice = 0;
    int amostra;

    for (;;) {
        if (xQueueReceive(fila_amostras, &amostra, portMAX_DELAY) == pdTRUE) {
            vetor[indice++] = amostra;

            if (indice >= TAMANHO_JANELA) {
                indice = 0;

                int64_t soma = 0;
                for (int i = 0; i < TAMANHO_JANELA; i++) {
                    soma += vetor[i];
                }
                float media = (float)soma / TAMANHO_JANELA;

                int mv = 0;
                if (adc_comum_para_mv((int)(media + 0.5f), &mv)) {
                    printf("Media de %d amostras: %7.2f (bruto) | %4d mV\n",
                           TAMANHO_JANELA, media, mv);
                } else {
                    printf("Media de %d amostras: %7.2f (bruto)\n", TAMANHO_JANELA, media);
                }
            }
        }
    }
}

void lab05_iniciar(void)
{
    if (!lab_reservar("Lab 05 - Filas")) return;

    adc_comum_iniciar();

    fila_amostras = xQueueCreate(TAMANHO_FILA, sizeof(int));
    if (fila_amostras == NULL) {
        ESP_LOGE(TAG, "Falha ao criar a fila");
        return;
    }

    xTaskCreate(tarefa2_media,      "Tarefa2_Media",      TAREFA2_STACK_SIZE, NULL, TAREFA2_PRIORIDADE, NULL);
    xTaskCreate(tarefa1_amostragem, "Tarefa1_Amostragem", TAREFA1_STACK_SIZE, NULL, TAREFA1_PRIORIDADE, NULL);

    ESP_LOGI(TAG, "Amostragem a %d Hz, media a cada %d amostras",
             TAXA_AMOSTRAGEM_HZ, TAMANHO_JANELA);
}
