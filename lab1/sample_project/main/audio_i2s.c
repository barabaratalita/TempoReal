/* configuracao do microfone - leitura NAO bloqueante (timeout 0) */
#include "audio_i2s.h"
#include "app_config.h"
#include <stddef.h>
#include <stdint.h>
#include "freertos/FreeRTOS.h"
#include "esp_err.h"
#include "esp_log.h"
#include "driver/i2s_std.h"

static const char *TAG = "audio_i2s";

static i2s_chan_handle_t rx_chan;

void audio_i2s_iniciar(void)
{
    i2s_chan_config_t chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_AUTO, I2S_ROLE_MASTER);
    chan_cfg.dma_desc_num = 16;              /* 16 x CHUNK amostras de folga (>= 64 ms com CHUNK=64) */
    chan_cfg.dma_frame_num = CHUNK;
    ESP_ERROR_CHECK(i2s_new_channel(&chan_cfg, NULL, &rx_chan));

    i2s_std_config_t std_cfg = {
        .clk_cfg  = I2S_STD_CLK_DEFAULT_CONFIG(FS),
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_MONO),
        .gpio_cfg = {
            .mclk = I2S_GPIO_UNUSED,
            .bclk = PIN_BCLK,
            .ws   = PIN_WS,
            .dout = I2S_GPIO_UNUSED,
            .din  = PIN_SD,
            .invert_flags = { .mclk_inv = false, .bclk_inv = false, .ws_inv = false },
        },
    };
    std_cfg.slot_cfg.slot_mask = I2S_STD_SLOT_LEFT;   /* L/R do INMP441 em GND */
    ESP_ERROR_CHECK(i2s_channel_init_std_mode(rx_chan, &std_cfg));
    ESP_ERROR_CHECK(i2s_channel_enable(rx_chan));
}

int audio_i2s_ler(int32_t *dst, int max_amostras)
{
    size_t bytes = 0;
    /* timeout = 0: nunca bloqueia o escalonador. ESP_ERR_TIMEOUT = "menos dados que o pedido" (normal). */
    esp_err_t err = i2s_channel_read(rx_chan, dst, max_amostras * sizeof(int32_t), &bytes, 0);
    if (err != ESP_OK && err != ESP_ERR_TIMEOUT) {
        ESP_LOGW(TAG, "falha na leitura I2S: %s (verifique a ligacao do INMP441)", esp_err_to_name(err));
        return 0;
    }
    return (int)(bytes / sizeof(int32_t));
}
