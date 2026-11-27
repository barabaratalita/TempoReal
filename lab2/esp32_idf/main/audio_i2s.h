#pragma once
#include <stdint.h>

void audio_i2s_iniciar(void);
int  audio_i2s_ler(int32_t *dst, int max_amostras);