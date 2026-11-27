#include "rm.h"
#include "app_config.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#define MAX_TAREFAS 8

static rm_tarefa_t  tab[MAX_TAREFAS];
static int          ordem[MAX_TAREFAS];   /* ordem[0] = tarefa de maior prioridade */
static int          n_tar = 0;
static rm_tarefa_t *corrente = NULL;

int rm_adicionar(const char *nome, uint32_t T_us, uint32_t D_us, rm_passo_fn passo)
{
    if (n_tar >= MAX_TAREFAS) return -1;
    rm_tarefa_t *t = &tab[n_tar];
    memset(t, 0, sizeof *t);
    t->nome = nome; t->T_us = T_us; t->D_us = D_us ? D_us : T_us; t->passo = passo;
    return n_tar++;
}

rm_tarefa_t *rm_obter(int id) { return &tab[id]; }
int  rm_num_tarefas(void)     { return n_tar; }
void rm_job_vazio(void)       { if (corrente) corrente->vazio = true; }

/* Dorme ate 'alvo' sem estourar: vTaskDelay (tick) para a parte longa, espera ativa no final. */
static void esperar_ate(uint32_t alvo)
{
    for (;;) {
        int32_t falta = (int32_t)(alvo - micros());
        if (falta <= 0) return;
        if (falta > 2000) {
            uint32_t ticks = ((falta - 1000) / 1000) / portTICK_PERIOD_MS;
            if (ticks >= 1) vTaskDelay(ticks);
        }
    }
}

void rm_executar(void)
{
    /* prioridades RM: ordena por T crescente  */
    for (int i = 0; i < n_tar; i++) ordem[i] = i;
    for (int i = 1; i < n_tar; i++) {
        int v = ordem[i], j = i - 1;
        while (j >= 0 && tab[ordem[j]].T_us > tab[v].T_us) { ordem[j + 1] = ordem[j]; j--; }
        ordem[j + 1] = v;
    }
    for (int p = 0; p < n_tar; p++) tab[ordem[p]].prio = p + 1;

    uint32_t t0 = micros();
    for (int i = 0; i < n_tar; i++) tab[i].prox_lib = t0;   /* instante critico: todas liberadas juntas */

    for (;;) {
        uint32_t agora = micros();

        /* 1) libera tarefas cujo instante de ativacao chegou */
        for (int p = 0; p < n_tar; p++) {
            rm_tarefa_t *t = &tab[ordem[p]];
            if ((int32_t)(agora - t->prox_lib) >= 0) {
                if (t->pronta) {                       /* job anterior ainda nao acabou: perdeu prazo (D=T) */
                    if (!t->perdeu) { t->perdeu = true; t->perdas++; }
                } else {
                    t->pronta = true; t->perdeu = false; t->vazio = false;
                    t->lib = t->prox_lib; t->c_job = 0;
                }
                t->prox_lib += t->T_us;
            }
        }

        /* 2) entre as prontas, a de maior prioridade (menor T) */
        rm_tarefa_t *sel = NULL;
        for (int p = 0; p < n_tar; p++) {
            if (tab[ordem[p]].pronta) { sel = &tab[ordem[p]]; break; }
        }

        if (sel) {
            corrente = sel;
            uint32_t a = micros();
            bool fim = sel->passo();
            uint32_t b = micros();
            corrente = NULL;
            uint32_t d = b - a;
            sel->c_job += d;
            if (!sel->vazio && d > sel->trecho_max) sel->trecho_max = d;
            if (fim) {
                sel->pronta = false;
                if (!sel->vazio) {
                    uint32_t R = b - sel->lib;
                    sel->jobs++;
                    sel->c_ult = sel->c_job;
                    if (sel->c_job > sel->c_max) sel->c_max = sel->c_job;
                    sel->r_ult = R;
                    if (R > sel->r_max) sel->r_max = R;
                    sel->r_soma += R;
                    if (R > sel->D_us && !sel->perdeu) { sel->perdeu = true; sel->perdas++; }
                }
            }
        } else {
            /* 3) nada pronto: dorme ate a proxima ativacao */
            uint32_t alvo = tab[0].prox_lib;
            int32_t  menor = (int32_t)(alvo - agora);
            for (int i = 1; i < n_tar; i++) {
                int32_t d = (int32_t)(tab[i].prox_lib - agora);
                if (d < menor) { menor = d; alvo = tab[i].prox_lib; }
            }
            esperar_ate(alvo);
        }
    }
}

/* ---------------- Analise de escalonabilidade ---------------- */
typedef struct { float lhs, lim; bool ll_ok; uint32_t B, R; bool r_ok; } analise_t;

static analise_t analisar(int p)
{
    analise_t a;
    rm_tarefa_t *t = &tab[ordem[p]];
    float u = 0;
    for (int q = 0; q <= p; q++) u += (float)tab[ordem[q]].c_max / (float)tab[ordem[q]].T_us;
    uint32_t B = 0;
    for (int q = p + 1; q < n_tar; q++)
        if (tab[ordem[q]].trecho_max > B) B = tab[ordem[q]].trecho_max;

    a.B = B;
    a.lhs = u + (float)B / (float)t->T_us;
    a.lim = (float)(p + 1) * (powf(2.0f, 1.0f / (float)(p + 1)) - 1.0f);
    a.ll_ok = a.lhs <= a.lim;

    uint32_t C = t->c_max, R = C + B;
    for (int it = 0; it < 50; it++) {
        uint32_t Rn = C + B;
        for (int q = 0; q < p; q++) {
            rm_tarefa_t *h = &tab[ordem[q]];
            Rn += (uint32_t)ceilf((float)R / (float)h->T_us) * h->c_max;
        }
        if (Rn == R) break;
        R = Rn;
        if (R > t->D_us) break;
    }
    a.R = R; a.r_ok = R <= t->D_us;
    return a;
}

int rm_relatorio_num_linhas(void) { return n_tar + 3; }

void rm_relatorio_linha(int i, char *b, size_t n)
{
    if (i == 0) {
        snprintf(b, n, "%-8s P %6s %8s %7s %8s %8s %5s %s\n",
                 "tarefa", "T(ms)", "Cmax(us)", "B(us)", "Rcalc", "Rmax", "perd", "LL");
    } else if (i <= n_tar) {
        int p = i - 1;
        rm_tarefa_t *t = &tab[ordem[p]];
        analise_t a = analisar(p);
        snprintf(b, n, "%-8s %d %6.1f %8lu %7lu %8lu %8lu %5lu %s\n",
                 t->nome, t->prio, t->T_us / 1000.0f,
                 (unsigned long)t->c_max, (unsigned long)a.B, (unsigned long)a.R,
                 (unsigned long)t->r_max, (unsigned long)t->perdas,
                 a.ll_ok ? "ok" : "inconcl.");
    } else if (i == n_tar + 1) {
        float u = 0;
        for (int q = 0; q < n_tar; q++) u += (float)tab[q].c_max / (float)tab[q].T_us;
        float lim = (float)n_tar * (powf(2.0f, 1.0f / (float)n_tar) - 1.0f);
        snprintf(b, n, "U = %.4f | limite LL(n=%d) = %.4f -> %s\n",
                 u, n_tar, lim, u <= lim ? "escalonavel" : "inconclusivo");
    } else {
        bool ok = true; uint32_t perdas = 0;
        for (int p = 0; p < n_tar; p++) { ok = ok && analisar(p).r_ok; perdas += tab[p].perdas; }
        snprintf(b, n, "Resposta: %s | perdas de prazo observadas = %lu\n",
                 ok ? "Ri<=Di p/ todas (ESCALONAVEL)" : "Ri>Di (NAO escalonavel)", (unsigned long)perdas);
    }
}
