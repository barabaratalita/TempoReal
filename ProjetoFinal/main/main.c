#include <stdio.h>
#include "esp_log.h"
#include "config.h"
#include "app_tasks.h"

static const char *TAG = "main";

void app_main(void)
{
    ESP_LOGI(TAG, "STR - Trabalho Final: audio em tempo real com FreeRTOS");
    ESP_LOGI(TAG, "Fs=%d Hz | bloco=%d amostras (%lld ms) | FIR %d taps fc=%d Hz | FFT %d pts | fonte=INMP441/I2S",
             AUDIO_FS_HZ, BLOCK_SIZE, (long long)BLOCK_PERIOD_MS, FIR_NUM_TAPS,
             FIR_CUTOFF_HZ, FFT_SIZE);

    if (app_start() != ESP_OK) {
        ESP_LOGE(TAG, "falha ao iniciar a aplicacao");
    }
    /* app_main pode retornar: as tarefas continuam rodando */
}
