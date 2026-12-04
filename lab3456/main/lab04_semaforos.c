#include <stdbool.h>
#include <stdio.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "driver/gpio.h"
#include "esp_log.h"

#include "comum.h"
#include "pinos.h"
#include "lab04_semaforos.h"

static const char *TAG = "LAB04";

#define PASSO_BOTAO_MS      10
#define TAREFA1_STACK_SIZE  2048
#define TAREFA2_STACK_SIZE  4096
#define PRIORIDADE          5

static SemaphoreHandle_t sem_botao = NULL;

/* Tarefa 1: varre o botao; na borda de descida libera o semaforo */
static void tarefa1_botao(void *pv)
{
    (void)pv;
    TickType_t ultimo_despertar = xTaskGetTickCount();
    bool nivel_anterior = true;          /* repouso = nivel alto (pull-up) */

    for (;;) {
        vTaskDelayUntil(&ultimo_despertar, pdMS_TO_TICKS(PASSO_BOTAO_MS));

        bool nivel_atual = gpio_get_level(BOTAO1_GPIO);

        if (nivel_anterior && !nivel_atual) {     /* borda de descida */
            ESP_LOGI(TAG, "Tarefa 1: botao apertado, sinalizando Tarefa 2");
            xSemaphoreGive(sem_botao);
        }
        nivel_anterior = nivel_atual;
    }
}

/* Tarefa 2: bloqueia no semaforo; ao receber, le o ADC e exibe */
static void tarefa2_adc(void *pv)
{
    (void)pv;

    for (;;) {
        if (xSemaphoreTake(sem_botao, portMAX_DELAY) == pdTRUE) {
            int bruto = 0, mv = 0;

            if (!adc_comum_ler(&bruto)) {
                continue;
            }

            if (adc_comum_para_mv(bruto, &mv)) {
                printf("Tarefa 2: ADC bruto = %4d | tensao = %4d mV\n", bruto, mv);
            } else {
                printf("Tarefa 2: ADC bruto = %4d\n", bruto);
            }
        }
    }
}

void lab04_iniciar(void)
{
    if (!lab_reservar("Lab 04 - Semaforos")) return;

    /* Botao 1 como entrada com pull-up */
    gpio_config_t cfg_botao = {
        .pin_bit_mask = (1ULL << BOTAO1_GPIO),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&cfg_botao));

    adc_comum_iniciar();

    sem_botao = xSemaphoreCreateBinary();     /* comeca "vazio" */
    if (sem_botao == NULL) {
        ESP_LOGE(TAG, "Falha ao criar o semaforo binario");
        return;
    }

    xTaskCreate(tarefa2_adc,   "Tarefa2_ADC",   TAREFA2_STACK_SIZE, NULL, PRIORIDADE, NULL);
    xTaskCreate(tarefa1_botao, "Tarefa1_Botao", TAREFA1_STACK_SIZE, NULL, PRIORIDADE, NULL);

    ESP_LOGI(TAG, "Tarefas criadas. Aperte o botao para ler o ADC.");
}
