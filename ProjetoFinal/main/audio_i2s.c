#include "audio_i2s.h"
#include "config.h"
#include "driver/i2s_std.h"
#include "esp_attr.h"
#include "freertos/FreeRTOS.h"
#include "freertos/stream_buffer.h"

static i2s_chan_handle_t    s_rx;
static StreamBufferHandle_t s_sb;
static volatile uint32_t    s_dropped;
static int32_t              s_raw[I2S_CHUNK_SAMPLES];
#if AUDIO_REMOVE_DC
static float                s_dc;
#endif

/*
 * ISR do I2S: chamada quando um descritor DMA (128 amostras = 8 ms) fica cheio.
 * Copia o chunk inteiro para o stream buffer e acorda a tarefa de aquisicao.
 * So envia se couber o chunk inteiro (mantem o alinhamento de 4 bytes).
 */
static bool IRAM_ATTR i2s_on_recv(i2s_chan_handle_t handle, i2s_event_data_t *ev, void *ctx)
{
    BaseType_t woken = pdFALSE;
    if (xStreamBufferSpacesAvailable(s_sb) >= ev->size) {
        xStreamBufferSendFromISR(s_sb, ev->dma_buf, ev->size, &woken);
    } else {
        s_dropped++;
    }
    return woken == pdTRUE;
}

esp_err_t audio_init(void)
{
    s_sb = xStreamBufferCreate(AUDIO_STREAM_CHUNKS * I2S_CHUNK_SAMPLES * sizeof(int32_t),
                               sizeof(int32_t));
    if (!s_sb) return ESP_ERR_NO_MEM;

    i2s_chan_config_t chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_AUTO, I2S_ROLE_MASTER);
    chan_cfg.dma_desc_num  = 8;
    chan_cfg.dma_frame_num = I2S_CHUNK_SAMPLES;
    esp_err_t err = i2s_new_channel(&chan_cfg, NULL, &s_rx);
    if (err != ESP_OK) return err;

    i2s_std_config_t std_cfg = {
        .clk_cfg  = I2S_STD_CLK_DEFAULT_CONFIG(AUDIO_FS_HZ),
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_MONO),
        .gpio_cfg = {
            .mclk = I2S_GPIO_UNUSED,
            .bclk = I2S_BCLK_GPIO,
            .ws   = I2S_WS_GPIO,
            .dout = I2S_GPIO_UNUSED,
            .din  = I2S_DIN_GPIO,
            .invert_flags = { .mclk_inv = false, .bclk_inv = false, .ws_inv = false },
        },
    };
    std_cfg.slot_cfg.slot_mask = I2S_STD_SLOT_LEFT;   /* L/R do INMP441 em GND */

    err = i2s_channel_init_std_mode(s_rx, &std_cfg);
    if (err != ESP_OK) return err;

    i2s_event_callbacks_t cbs = { .on_recv = i2s_on_recv };
    return i2s_channel_register_event_callbacks(s_rx, &cbs, NULL);
}

esp_err_t audio_start(void)
{
    return i2s_channel_enable(s_rx);
}

int audio_read(float *out, int n)
{
    size_t want = (size_t)n * sizeof(int32_t), have = 0;
    uint8_t *p = (uint8_t *)s_raw;
    while (have < want)
        have += xStreamBufferReceive(s_sb, p + have, want - have, portMAX_DELAY);

    for (int i = 0; i < n; i++) {
        /* INMP441: dado de 24 bits justificado a esquerda em 32 bits */
        float x = (float)(s_raw[i] >> 8) / 8388608.0f;
#if AUDIO_REMOVE_DC
        s_dc += 0.001f * (x - s_dc);          /* estimador DC (passa-baixas 1 polo) */
        x -= s_dc;
#endif
        out[i] = x * AUDIO_GAIN;
    }
    return n;
}

uint32_t audio_dropped_chunks(void) { return s_dropped; }
