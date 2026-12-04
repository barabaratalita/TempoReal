#include <stdint.h>
#include <stdio.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "esp_attr.h"
#include "esp_log.h"

#include "comum.h"
#include "pinos.h"
#include "lab07_notificacoes.h"

static const char *TAG = "LAB07";

#define LED_GPIO        LED1_GPIO
#define BOTAO_GPIO      BOTAO1_GPIO

/* Tempo minimo entre duas interrupcoes aceitas */
#define DEBOUNCE_MS     200

#define STACK_SIZE      3072
#define PRIORIDADE      5

static TaskHandle_t h_tarefa1 = NULL;
static TaskHandle_t h_tarefa2 = NULL;
static volatile TickType_t ultimo_acionamento = 0;

/* ISR do botao: notifica as duas tarefas */
static void IRAM_ATTR isr_botao(void *arg)
{
    (void)arg;

    TickType_t agora = xTaskGetTickCountFromISR();
    if ((agora - ultimo_acionamento) < pdMS_TO_TICKS(DEBOUNCE_MS)) {
        return;
    }
    ultimo_acionamento = agora;

    BaseType_t acordou_tarefa_maior = pdFALSE;

    if (h_tarefa1 != NULL) {
        vTaskNotifyGiveFromISR(h_tarefa1, &acordou_tarefa_maior);
    }
    if (h_tarefa2 != NULL) {
        vTaskNotifyGiveFromISR(h_tarefa2, &acordou_tarefa_maior);
    }

    portYIELD_FROM_ISR(acordou_tarefa_maior);
}

/* Tarefa 1: ao ser notificada, alterna o LED */
static void tarefa1_led(void *pv)
{
    (void)pv;
    int nivel_led = 0;

    for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);

        nivel_led = !nivel_led;
        gpio_set_level(LED_GPIO, nivel_led);
    }
}

/* Tarefa 2: ao ser notificada, escreve uma mensagem no terminal */
static void tarefa2_mensagem(void *pv)
{
    (void)pv;
    uint32_t contagem = 0;

    for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);

        contagem++;
        printf("Tarefa 2: botao apertado! (acionamento #%lu)\n", (unsigned long)contagem);
    }
}

void lab07_iniciar(void)
{
    if (!lab_reservar("Lab 07 - Notificacoes")) return;

    /* LED */
    gpio_config_t cfg_led = {
        .pin_bit_mask = (1ULL << LED_GPIO),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&cfg_led));
    gpio_set_level(LED_GPIO, 0);

    /* Botao: pull-up, interrupcao na borda de descida */
    gpio_config_t cfg_botao = {
        .pin_bit_mask = (1ULL << BOTAO_GPIO),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_NEGEDGE,
    };
    ESP_ERROR_CHECK(gpio_config(&cfg_botao));

    /* Tarefas primeiro: os handles precisam existir antes da ISR */
    xTaskCreate(tarefa1_led,      "Tarefa1_LED", STACK_SIZE, NULL, PRIORIDADE, &h_tarefa1);
    xTaskCreate(tarefa2_mensagem, "Tarefa2_Msg", STACK_SIZE, NULL, PRIORIDADE, &h_tarefa2);

    ESP_ERROR_CHECK(gpio_install_isr_service(0));
    ESP_ERROR_CHECK(gpio_isr_handler_add(BOTAO_GPIO, isr_botao, NULL));

    ESP_LOGI(TAG, "Interrupcao do botao (GPIO %d) habilitada. Aperte o botao.", (int)BOTAO_GPIO);
}