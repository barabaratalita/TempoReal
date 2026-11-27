#include "atividades.h"
#include "app_config.h"
#include "exec_config.h"
#include "aquisicao.h"
#include "evento.h"
#include "executivo.h"
#include "fft.h"
#include "nota.h"
#include "pingpong.h"
#include <stdbool.h>
#include <stdio.h>

typedef struct {
    uint32_t bloco;
    float    energia, freq;
    nota_t   nota;
    uint32_t t_proc_us;
    bool     evento;
} res_t;

static struct {
    const float *y;          /* bloco filtrado a processar (NULL = nao ha) */
    uint32_t bloco;
    float    energia;
    float    freq;
    nota_t   nota;
    bool     evento_latch;
    bool     pronto_saida;   /* bloco totalmente processado e ainda nao impresso */
    uint32_t t_quadro_us;
} S;

void a_verificar_buffer(void)
{
    S.y = pingpong_obter_pronto(&S.bloco);
}

void a_energia_evento(void)
{
    if (!S.y) return;
    S.energia = evento_energia(S.y);
    if (evento_atualizar(S.energia)) S.evento_latch = true;
}

void a_fft_inicio(void)
{
    if (!S.y) return;
    fft_iniciar_bloco(S.y);
    pingpong_liberar();          /* dados copiados: buffer volta ao ping-pong */
}

void a_fft_estagios_1(void) { if (S.y) fft_estagios(4); }
void a_fft_estagios_2(void) { if (S.y) fft_estagios(3); }
void a_fft_estagios_3(void) { if (S.y) fft_estagios(16); }   /* termina o que faltar */

void a_fft_pico(void)
{
    if (!S.y) return;
    S.freq = fft_resultado_freq();
}

void a_nota(void)
{
    if (!S.y) return;
    nota_identificar(S.freq, &S.nota);
    S.pronto_saida = true;
}

void atividades_set_tempo_quadro(uint32_t us) { S.t_quadro_us = us; }

/* ---- saida: uma linha por quadro (cabe no quadro de 4 ms) ---- */
static res_t snap;

static void linha(int fase)
{
    switch (fase) {
    case 1: printf("t = %.3f s\n", snap.bloco * (float)N / FS); break;
    case 2: printf("Energia = %.3f\n", snap.energia); break;
    case 3: printf("Evento = %s\n", snap.evento ? "sim" : "nao"); break;
    case 4: printf("Frequência dominante = %.1f Hz\n", snap.freq); break;
    case 5: printf("Nota = %s\n", snap.nota.nome); break;
    case 6: printf("Erro = %.1f cents\n", snap.nota.cents); break;
    case 7: printf("Status = %s\n", snap.nota.status); break;
    case 8: printf("Tempo de processamento = %.3f ms\n", snap.t_proc_us / 1000.0f); break;
    case 9: {
        pingpong_stats_t p = pingpong_stats();
        aquisicao_stats_t q = aquisicao_stats();
        printf("[FIR %.3f ms (max %.3f) | sobrescritas %lu | perdidos %lu]\n\n",
               q.fir_bloco_us / 1000.0f, q.fir_max_us / 1000.0f,
               (unsigned long)p.sobrescritas, (unsigned long)p.blocos_perdidos);
        break; }
    }
}

void a_saida(void)
{
    static int fase;                 /* 0 = ocioso, 1..9 = linha da saida */
    static int rel_linha = -1;       /* >= 0: imprimindo relatorio de tempos */
    static uint32_t n_saidas;
    char buf[256];

    if (fase == 0 && rel_linha < 0) {
        if (executivo_ciclo() % SAIDA_CICLOS != 0 || !S.pronto_saida) return;
        snap.bloco = S.bloco; snap.energia = S.energia; snap.freq = S.freq; snap.nota = S.nota;
        snap.t_proc_us = S.t_quadro_us;
        snap.evento = S.evento_latch; S.evento_latch = false;     /* nao perde evento entre impressoes */
        S.pronto_saida = false;
        fase = 1;
    }
    if (fase >= 1) {
        linha(fase);
        if (++fase > 9) {
            fase = 0;
            if (++n_saidas % RELATORIO_SAIDAS == 0) rel_linha = 0;
        }
        return;
    }
    executivo_relatorio_linha(rel_linha, buf, sizeof buf);
    fputs(buf, stdout);
    if (++rel_linha >= executivo_relatorio_linhas()) rel_linha = -1;
}
