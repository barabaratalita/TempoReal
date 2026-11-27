#include "aquisicao.h"
#include "app_config.h"
#include "exec_config.h"
#include "audio_i2s.h"
#include "fir.h"
#include "pingpong.h"
#include "esp_timer.h"

static uint32_t t_fir_acum_us, t_fir_bloco_us, t_fir_max_us, t_fir_ns_max;

void aquisicao_iniciar(void)
{
    audio_i2s_iniciar();
}

bool aquisicao_passo(void)
{
    static int32_t raw[ACQ_MAX_POR_JOB];
    int n = audio_i2s_ler(raw, ACQ_MAX_POR_JOB);       /* NAO bloqueante: devolve o que o DMA ja tem */
    if (n <= 0) return false;

    bool bloco_fechado = false;
    int64_t t0 = esp_timer_get_time();
    for (int i = 0; i < n; i++) {
        /* INMP441: 24 bits nos bits altos de uma palavra de 32 */
        float x = (float)(raw[i] >> 8) / 8388608.0f * GANHO_MIC;
        float y = fir_process(x);                      /* FIR antes de escrever no buffer */
        if (pingpong_escrever(y)) bloco_fechado = true;
    }
    uint32_t dt = (uint32_t)(esp_timer_get_time() - t0);
    t_fir_acum_us += dt;
    uint32_t ns = (uint32_t)((uint64_t)dt * 1000u / (uint32_t)n);
    if (ns > t_fir_ns_max) t_fir_ns_max = ns;
    if (bloco_fechado) {
        t_fir_bloco_us = t_fir_acum_us;
        if (t_fir_acum_us > t_fir_max_us) t_fir_max_us = t_fir_acum_us;
        t_fir_acum_us = 0;
    }
    return bloco_fechado;
}

aquisicao_stats_t aquisicao_stats(void)
{
    aquisicao_stats_t s = {t_fir_bloco_us, t_fir_max_us, t_fir_ns_max};
    return s;
}
