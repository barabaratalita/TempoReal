#include "pingpong.h"
#include "app_config.h"
#include <stddef.h>

static float buffer_A[N];
static float buffer_B[N];
static float *const bufs[2] = {buffer_A, buffer_B};

static uint16_t pos = 0; //Posição onde será armazenada a próxima amostra.
static uint8_t  idx_escrita = 0;    //Indica qual buffer está recebendo amostras.
static int8_t   idx_pronto = -1;       /* buffer pronto p/ processar */
static int8_t   idx_em_uso = -1;       //Indica qual buffer está sendo processado.
static uint32_t blocos_completos = 0;
static uint32_t num_pronto = 0;       //Indica qual buffer terminou de ser preenchido e está aguardando processamento.
static uint32_t sobrescritas = 0;
static uint32_t blocos_perdidos = 0;

void pingpong_init(void)
{
    pos = 0; idx_escrita = 0; idx_pronto = -1; idx_em_uso = -1;
    blocos_completos = num_pronto = sobrescritas = blocos_perdidos = 0;
}

bool pingpong_escrever(float y)
{
    bufs[idx_escrita][pos++] = y;
    if (pos < N) return false;    //verifica se obuffer já  recebeu todas as amostras

    if (idx_pronto != -1) blocos_perdidos++;   //Verifica se já existe um bloco aguardando processamento.
    idx_pronto = (int8_t)idx_escrita;           /* marca buffer pronto */
    blocos_completos++;
    num_pronto = blocos_completos;
    idx_escrita ^= 1;                           /* troca ping-pong */
    if (idx_em_uso == idx_escrita) sobrescritas++;
    pos = 0;
    return true;
}

const float *pingpong_obter_pronto(uint32_t *num_bloco)
{
    int8_t i = idx_pronto;
    if (i < 0) return NULL;
    idx_em_uso = i;
    idx_pronto = -1;
    if (num_bloco) *num_bloco = num_pronto;
    return bufs[i];
}

void pingpong_liberar(void)
{
    idx_em_uso = -1;
}

pingpong_stats_t pingpong_stats(void)
{
    pingpong_stats_t s = {blocos_completos, sobrescritas, blocos_perdidos};
    return s;
}
