#include <stdbool.h>
#include <stdint.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "esp_log.h"

#include "comum.h"
#include "pinos.h"
#include "lab03_tarefas.h"

static const char *TAG = "LAB03";

/* Periodos de cada LED (ms) */
#define PERIODO_T1_MS   1000
#define PERIODO_T2_MS   500
#define PERIODO_T3_MS   250

/* Passo de varredura dos botoes (ms)  */
#define PASSO_BOTAO_MS  10

#define STACK_SIZE      3072
#define PRIORIDADE      5

/* Handles e estados de pausa  */
static TaskHandle_t h_tarefa2 = NULL;
static TaskHandle_t h_tarefa3 = NULL;
static volatile bool tarefa2_pausada = false;
static volatile bool tarefa3_pausada = false;


static void configurar_gpio(bool com_botoes)
{
    gpio_config_t cfg_leds = {
        .pin_bit_mask = (1ULL << LED1_GPIO) | (1ULL << LED2_GPIO) | (1ULL << LED3_GPIO),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&cfg_leds));
    gpio_set_level(LED1_GPIO, 0);
    gpio_set_level(LED2_GPIO, 0);
    gpio_set_level(LED3_GPIO, 0);

    if (com_botoes) {
        gpio_config_t cfg_botoes = {
            .pin_bit_mask = (1ULL << BOTAO1_GPIO) | (1ULL << BOTAO2_GPIO),
            .mode = GPIO_MODE_INPUT,
            .pull_up_en = GPIO_PULLUP_ENABLE,
            .pull_down_en = GPIO_PULLDOWN_DISABLE,
            .intr_type = GPIO_INTR_DISABLE,
        };
        ESP_ERROR_CHECK(gpio_config(&cfg_botoes));
    }
}

/* Detecta borda de descida (botao apertado, logica ativa em nivel baixo) */
static bool botao_foi_pressionado(gpio_num_t pino, bool *nivel_anterior)
{
    bool nivel_atual = gpio_get_level(pino);
    bool pressionado = (*nivel_anterior == true) && (nivel_atual == false);
    *nivel_anterior = nivel_atual;
    return pressionado;
}

/* Alterna entre pausar e retomar a tarefa  */
static void alternar_tarefa(TaskHandle_t alvo, volatile bool *pausada, const char *nome)
{
    if (*pausada) {
        vTaskResume(alvo);
        *pausada = false;
        ESP_LOGI(TAG, "%s RESUMIDA", nome);
    } else {
        vTaskSuspend(alvo);
        *pausada = true;
        ESP_LOGI(TAG, "%s PAUSADA", nome);
    }
}

/* ===================== PARTE 1 ===================== */
static void piscar_led(gpio_num_t led, uint32_t periodo_ms)
{
    TickType_t ultimo_despertar = xTaskGetTickCount();
    bool nivel = false;

    for (;;) {
        nivel = !nivel;
        gpio_set_level(led, nivel);
        vTaskDelayUntil(&ultimo_despertar, pdMS_TO_TICKS(periodo_ms / 2));
    }
}

static void tarefa1_p1(void *pv) { (void)pv; piscar_led(LED1_GPIO, PERIODO_T1_MS); }
static void tarefa2_p1(void *pv) { (void)pv; piscar_led(LED2_GPIO, PERIODO_T2_MS); }
static void tarefa3(void *pv)    { (void)pv; piscar_led(LED3_GPIO, PERIODO_T3_MS); }  

/* ============ PARTE 2 ============== */
static void tarefa1_p2(void *pv)
{
    (void)pv;
    TickType_t ultimo_despertar = xTaskGetTickCount();
    bool nivel_led = false;
    bool nivel_botao = true;          /* repouso = nivel alto (pull-up) */
    uint32_t acumulado_ms = 0;

    for (;;) {
        vTaskDelayUntil(&ultimo_despertar, pdMS_TO_TICKS(PASSO_BOTAO_MS));
        acumulado_ms += PASSO_BOTAO_MS;

        if (acumulado_ms >= PERIODO_T1_MS / 2) {
            acumulado_ms = 0;
            nivel_led = !nivel_led;
            gpio_set_level(LED1_GPIO, nivel_led);
        }

        /* Botao 1 -> pausa/resume a Tarefa 2 */
        if (botao_foi_pressionado(BOTAO1_GPIO, &nivel_botao)) {
            alternar_tarefa(h_tarefa2, &tarefa2_pausada, "Tarefa 2");
        }
    }
}

static void tarefa2_p2(void *pv)
{
    (void)pv;
    TickType_t ultimo_despertar = xTaskGetTickCount();
    bool nivel_led = false;
    bool nivel_botao = true;
    uint32_t acumulado_ms = 0;

    for (;;) {
        vTaskDelayUntil(&ultimo_despertar, pdMS_TO_TICKS(PASSO_BOTAO_MS));
        acumulado_ms += PASSO_BOTAO_MS;

        if (acumulado_ms >= PERIODO_T2_MS / 2) {
            acumulado_ms = 0;
            nivel_led = !nivel_led;
            gpio_set_level(LED2_GPIO, nivel_led);
        }

        /* Botao 2 -> pausa/resume a Tarefa 3 */
        if (botao_foi_pressionado(BOTAO2_GPIO, &nivel_botao)) {
            alternar_tarefa(h_tarefa3, &tarefa3_pausada, "Tarefa 3");
        }
    }
}


void lab03_parte1_iniciar(void)
{
    if (!lab_reservar("Lab 03 - Parte 1")) return;

    configurar_gpio(false);

    xTaskCreate(tarefa3,    "Tarefa3", STACK_SIZE, NULL, PRIORIDADE, NULL);
    xTaskCreate(tarefa2_p1, "Tarefa2", STACK_SIZE, NULL, PRIORIDADE, NULL);
    xTaskCreate(tarefa1_p1, "Tarefa1", STACK_SIZE, NULL, PRIORIDADE, NULL);
}

void lab03_parte2_iniciar(void)
{
    if (!lab_reservar("Lab 03 - Parte 2")) return;

    configurar_gpio(true);

    xTaskCreate(tarefa3,    "Tarefa3", STACK_SIZE, NULL, PRIORIDADE, &h_tarefa3);
    xTaskCreate(tarefa2_p2, "Tarefa2", STACK_SIZE, NULL, PRIORIDADE, &h_tarefa2);
    xTaskCreate(tarefa1_p2, "Tarefa1", STACK_SIZE, NULL, PRIORIDADE, NULL);
}
