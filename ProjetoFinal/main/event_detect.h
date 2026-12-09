#pragma once
#include <stdbool.h>

typedef struct {
    bool active;        /* som em andamento (histerese) */
} event_det_t;

void  event_init(event_det_t *d);
float event_energy(const float *y, int n);          /* E = (1/N) sum y^2 */
/*
 * Atualiza o detector. `blocked` = tempo refratario ativo (controlado por um
 * timer one-shot do FreeRTOS). Retorna true apenas na DETECCAO de um novo evento.
 */
bool  event_update(event_det_t *d, float energy, bool blocked);
