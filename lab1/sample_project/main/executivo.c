#include "executivo.h"
#include "exec_config.h"
#include "app_config.h"
#include "atividades.h"
#include "aquisicao.h"
#include "pingpong.h"
#include <stdio.h>
#include <stdbool.h>
#include <string.h>
#include "esp_timer.h"
#include "esp_cpu.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"         

typedef struct {
    const char *nome;
    void (*fn)(void);                 /* NULL = aquisicao (tratada a parte: devolve "bloco fechado") */
    bool conta_proc;                  /* entra no "tempo de processamento" do bloco */
    uint32_t t_max, n;
    uint64_t t_soma;
} ativ_t;

enum { A_AQUIS, A_VERIF, A_ENERGIA, A_FFT_INI, A_FFT_E1, A_FFT_E2, A_FFT_E3, A_FFT_PICO, A_NOTA, A_SAIDA, A_N };

static ativ_t at[A_N] = {
    {"aquisicao+FIR",   NULL,              false, 0, 0, 0},
    {"verificar_buffer", a_verificar_buffer, true, 0, 0, 0},
    {"energia_evento",  a_energia_evento,  true, 0, 0, 0},
    {"fft_inicio",      a_fft_inicio,      true, 0, 0, 0},
    {"fft_estagios_1",  a_fft_estagios_1,  true, 0, 0, 0},
    {"fft_estagios_2",  a_fft_estagios_2,  true, 0, 0, 0},
    {"fft_estagios_3",  a_fft_estagios_3,  true, 0, 0, 0},
    {"fft_pico",        a_fft_pico,        true, 0, 0, 0},
    {"nota",            a_nota,            true, 0, 0, 0},
    {"saida (1 linha)", a_saida,           false, 0, 0, 0},
};

/* TABELA CICLICA: atividades de cada quadro do ciclo maior (alem da aquisicao+FIR, que roda em todos) */
static const int8_t TAB[NQ][3] = {
    /* 0 */ {A_VERIF, A_ENERGIA, -1},
    /* 1 */ {A_FFT_INI, -1, -1},
    /* 2 */ {A_FFT_E1, -1, -1},
    /* 3 */ {A_FFT_E2, -1, -1},
    /* 4 */ {A_FFT_E3, -1, -1},
    /* 5 */ {A_FFT_PICO, A_NOTA, -1},
    /* 6..14: uma linha de saida por quadro */
    {A_SAIDA,-1,-1},{A_SAIDA,-1,-1},{A_SAIDA,-1,-1},{A_SAIDA,-1,-1},{A_SAIDA,-1,-1},
    {A_SAIDA,-1,-1},{A_SAIDA,-1,-1},{A_SAIDA,-1,-1},{A_SAIDA,-1,-1},
    /* 15 */ {-1, -1, -1},
};

static int      quadro = NQ - 1;        /* ocioso ate o primeiro bloco ficar pronto */
static uint32_t ciclo = 0;
static int64_t  prox_quadro;
static uint32_t acc_proc_us;
static uint32_t t_quadro_max[NQ];
static uint32_t quadro_max_geral, quadros_fora_prazo, quadros_total;

static inline int64_t agora(void) { return esp_timer_get_time(); }

uint32_t executivo_ciclo(void) { return ciclo; }

void executivo_iniciar(void)
{
    prox_quadro = agora() + QUADRO_US;
}

static void registrar(int id, uint32_t d)
{
    at[id].n++; at[id].t_soma += d;
    if (d > at[id].t_max) at[id].t_max = d;
}

static void executar_quadro(void)
{
    const int k = quadro;
    const int64_t q0 = agora();
    if (k == 0) acc_proc_us = 0;

    int64_t a = q0;
    bool fechado = aquisicao_passo();                     /* aquisicao + FIR + ping-pong, todo quadro */
    registrar(A_AQUIS, (uint32_t)(agora() - a));

    for (int j = 0; j < 3 && TAB[k][j] >= 0; j++) {       /* atividades da tabela */
        int id = TAB[k][j];
        a = agora();
        at[id].fn();
        uint32_t d = (uint32_t)(agora() - a);
        registrar(id, d);
        if (at[id].conta_proc) acc_proc_us += d;
    }
    if (k == QUADRO_FIM_PROC) atividades_set_tempo_quadro(acc_proc_us);

    uint32_t dq = (uint32_t)(agora() - q0);
    if (dq > t_quadro_max[k]) t_quadro_max[k] = dq;
    if (dq > quadro_max_geral) quadro_max_geral = dq;
    if (dq > (uint32_t)QUADRO_US) quadros_fora_prazo++;   /* prazo do quadro = 4 ms */
    quadros_total++;

    if (fechado) { ciclo++; quadro = 0; }                 /* ciclo maior sincronizado com o bloco */
    else if (quadro < NQ - 1) quadro++;
}

void executivo_passo(void)
{
    int64_t gap = prox_quadro - agora();
    while (gap > 0) {                                     /* espera o inicio do proximo quadro */
        if (gap >= 2000) vTaskDelay(pdMS_TO_TICKS((gap / 1000) - 1));
        gap = prox_quadro - agora();                      /* resto (<2 ms): espera ativa lendo o tempo */
    }
    executar_quadro();
    prox_quadro += QUADRO_US;                             /* grade fixa: se um quadro estourar, o seguinte comeca logo */
}

void executivo_rodar(void)
{
    for (;;) executivo_passo();
}

/* ------------------------------------------------------------ relatorio */
int executivo_relatorio_linhas(void) { return A_N + 6; }

void executivo_relatorio_linha(int i, char *b, size_t sz)
{
    if (i == 0) {
        snprintf(b, sz, "\n=== EXECUTIVO CICLICO: quadro %ld us | ciclo maior %d quadros (%d ms) | nucleo %d ===\n",
                 (long)QUADRO_US, NQ, (int)(NQ * QUADRO_US / 1000), (int)esp_cpu_get_core_id());
    } else if (i == 1) {
        snprintf(b, sz, "Atividade          | quadros do ciclo     | medio(us) | max(us) |      n\n");
    } else if (i < A_N + 2) {
        int id = i - 2;
        char q[48] = ""; size_t l = 0;
        if (id == A_AQUIS) snprintf(q, sizeof q, "todos");
        else for (int k = 0; k < NQ && l < sizeof q - 4; k++)
            for (int j = 0; j < 3; j++) if (TAB[k][j] == id) l += snprintf(q + l, sizeof q - l, "%d,", k);
        if (l) q[l - 1] = 0;
        uint32_t med = at[id].n ? (uint32_t)(at[id].t_soma / at[id].n) : 0;
        snprintf(b, sz, "%-19s | %-20.20s | %9lu | %7lu | %6lu\n", at[id].nome, q,
                 (unsigned long)med, (unsigned long)at[id].t_max, (unsigned long)at[id].n);
    } else if (i == A_N + 2) {
        aquisicao_stats_t q = aquisicao_stats();
        pingpong_stats_t p = pingpong_stats();
        snprintf(b, sz, "FIR: %lu us/bloco (max %lu) = %lu ns/amostra | blocos %lu | sobrescritas %lu | perdidos %lu\n",
                 (unsigned long)q.fir_bloco_us, (unsigned long)q.fir_max_us, (unsigned long)q.fir_ns_amostra_max,
                 (unsigned long)p.blocos_completos, (unsigned long)p.sobrescritas, (unsigned long)p.blocos_perdidos);
    } else if (i == A_N + 3) {
        int l = snprintf(b, sz, "Tempo maximo por quadro (us):");
        for (int k = 0; k < NQ && l < (int)sz - 8; k++) l += snprintf(b + l, sz - l, " %d:%lu", k, (unsigned long)t_quadro_max[k]);
        snprintf(b + l, sz - l, "\n");
    } else if (i == A_N + 4) {
        snprintf(b, sz, "Quadros: %lu | pior caso %lu us (prazo %ld us) | fora do prazo: %lu\n",
                 (unsigned long)quadros_total, (unsigned long)quadro_max_geral, (long)QUADRO_US, (unsigned long)quadros_fora_prazo);
    } else {
        snprintf(b, sz, "CONCLUSAO: %s\n\n", quadros_fora_prazo == 0
                 ? "todos os quadros cabem em 4 ms: tabela ciclica valida (sem perda de prazo observada)."
                 : "ha quadros acima de 4 ms: redistribua atividades na tabela (TAB) ou divida mais a FFT.");
    }
}
