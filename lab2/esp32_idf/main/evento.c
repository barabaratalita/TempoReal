#include "evento.h"
#include "app_config.h"

static bool    ev_ativo = false;
static uint8_t ev_bloqueio = 0;

float evento_energia(const float *y)
{
    float acc = 0;
    for (int i = 0; i < N; i++) acc += y[i] * y[i];
    return acc / N;
}

bool evento_atualizar(float energia)
{
    bool evento = false;
    if (ev_bloqueio > 0) ev_bloqueio--;
    if (!ev_ativo) {
        if (energia > E_ON && ev_bloqueio == 0) { ev_ativo = true; evento = true; }
    } else if (energia < E_OFF) {
        ev_ativo = false;
        ev_bloqueio = REFRATARIO;
    }
    return evento;
}

void evento_reset(void) { ev_ativo = false; ev_bloqueio = 0; }