#pragma once
#include <stdint.h>
#include "esp_err.h"


esp_err_t audio_start(void);
int audio_read(float *out, int n);
uint32_t audio_dropped_chunks(void);
