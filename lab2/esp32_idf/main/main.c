#include <stdio.h>
#include "app_config.h"
#include "audio_i2s.h"
#include "coeficientes.h"
#include "fft.h"
#include "pingpong.h"
#include "rm.h"
#include "tarefas.h"

void app_main(void)
{
    printf("\n=== Audio RT: RM + FIR + FFT ===\n");
    printf("Fs=%d Hz  N=%d  bloco=%lu us  res=%.3f Hz\n", FS, N, (unsigned long)FRAME_US, (double)RES_HZ);
    printf("FIR passa-baixas fc=4000 Hz, %d taps, janela Hamming (scipy.signal.firwin)\n", FIR_TAPS);

    fft_init();
    pp_iniciar();
    tarefas_registrar();
    audio_i2s_iniciar();
    rm_executar();      /* nao retorna */
}
