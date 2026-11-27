#include <stdio.h>
#include "app_config.h"
#include "fir.h"
#include "pingpong.h"
#include "fft.h"
#include "aquisicao.h"
#include "executivo.h"

void app_main(void)
{
    printf("Audio RT - executivo ciclico | Fs=16 kHz, N=1024, FIR %d taps\n", fir_num_taps());
    pingpong_init();
    fft_init();
    aquisicao_iniciar();      /* so configura I2S/DMA (nenhuma task) */
    executivo_iniciar();
    executivo_rodar();        /* laco do executivo ciclico (nao retorna) */
}
