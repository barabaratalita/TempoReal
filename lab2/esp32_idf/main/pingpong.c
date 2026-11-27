#include "pingpong.h"
#include "app_config.h"
#include <string.h>

static float    buf[2][N];
static int      idx_escrita = 0;
static int      pos = 0;
static int      idx_pronto = -1;
static uint32_t seq_pronto = 0;
static uint32_t consumido[PP_NUM_CONSUMIDORES];
static uint32_t overruns = 0;

void pp_iniciar(void)
{
    memset(buf, 0, sizeof buf);
    memset(consumido, 0, sizeof consumido);
    idx_escrita = 0; pos = 0; idx_pronto = -1; seq_pronto = 0; overruns = 0;
}

void pp_escrever(float y)
{
    buf[idx_escrita][pos++] = y;
    if (pos < N) return;

    /* Bloco completo. O proximo bloco sera gravado sobre o buffer do bloco
     * anterior (seq_pronto): ele precisa ja ter sido consumido por todos. */
    if (seq_pronto > 0) {
        for (int c = 0; c < PP_NUM_CONSUMIDORES; c++) {
            if (consumido[c] < seq_pronto) { overruns++; break; }
        }
    }
    idx_pronto = idx_escrita;
    seq_pronto++;
    idx_escrita = 1 - idx_escrita;
    pos = 0;
}

const float *pp_obter(uint32_t *seq)
{
    if (idx_pronto < 0) return NULL;
    *seq = seq_pronto;
    return buf[idx_pronto];
}

void pp_consumir(int c, uint32_t seq) { if (seq > consumido[c]) consumido[c] = seq; }
uint32_t pp_blocos(void)   { return seq_pronto; }
uint32_t pp_overruns(void) { return overruns; }
