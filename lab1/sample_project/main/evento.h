/* evento.h - energia media do bloco e deteccao de evento (histerese + tempo refratario) */
#pragma once
#include <stdbool.h>
#include <stdint.h>

float evento_energia(const float *y);        /* E = (1/N) sum y^2 */
bool  evento_atualizar(float energia);       /* true = NOVO evento neste bloco */