#pragma once
#include <stdint.h>
#include "esp_err.h"

/* Cria o canal I2S (INMP441), o stream buffer e registra o callback de ISR.
 * Ainda NAO inicia a captura. */
esp_err_t audio_init(void);

/* Habilita o I2S: a partir daqui a ISR passa a alimentar o stream buffer. */
esp_err_t audio_start(void);

/* Le exatamente n amostras normalizadas (-1..1) do stream buffer.
 * Bloqueia (portMAX_DELAY) ate haver dados. n <= I2S_CHUNK_SAMPLES. */
int audio_read(float *out, int n);

/* Chunks descartados na ISR por stream buffer cheio */
uint32_t audio_dropped_chunks(void);
