#include "saida.h"
#include "tarefas.h"
#include "rm.h"
#include "app_config.h"
#include <stdio.h>

#define LINHAS_BLOCO 9

static resultado_t snap;
static float       c_proc_ms;
static int         passo = 0;
static uint32_t    jobs = 0;
static bool        tabela = false;

static void linha_bloco(int i, char *b, size_t n)
{
    bool ok = snap.nota.midi >= 0;
    switch (i) {
    case 0: snprintf(b, n, "t = %.3f s\n", (double)snap.seq_fft * ((double)N / FS)); break;
    case 1: snprintf(b, n, "Energia = %.4f\n", (double)snap.energia); break;
    case 2: snprintf(b, n, "Evento = %s (total %lu)\n", snap.evento_pendente ? "sim" : "nao",
                     (unsigned long)snap.n_eventos); break;
    case 3: if (ok) snprintf(b, n, "Frequencia dominante = %.1f Hz\n", (double)snap.freq);
            else    {
            snprintf(b, n, "Frequencia dominante = ----\n");
        }
        break;
    case 4: snprintf(b, n, "Nota = %s\n", snap.nota.nome); break;
    case 5: if (ok) snprintf(b, n, "Erro = %.1f cents\n", (double)snap.nota.cents);
            else {
            snprintf(b, n, "Erro = ----\n");
        }
        break;
    case 6: snprintf(b, n, "Status = %s\n", snap.nota.status); break;
    case 7: snprintf(b, n, "Tempo de processamento = %.2f ms\n", (double)c_proc_ms); break;
    default: snprintf(b, n, "\n"); break;
    }
}

bool tarefa_saida(void)
{
    char linha[110];

    if (passo == 0) {   /* "foto" consistente do resultado */
        snap = g_res;
        g_res.evento_pendente = false;
        c_proc_ms = (rm_obter(ID_EVENTO)->c_ult + rm_obter(ID_FFT)->c_ult) / 1000.0f;
        jobs++;
        tabela = (jobs % SAIDAS_POR_TABELA) == 0;
    }

    int total = LINHAS_BLOCO + (tabela ? rm_relatorio_num_linhas() + 1 : 0);

    if (passo < LINHAS_BLOCO) {
        linha_bloco(passo, linha, sizeof linha);
    } else {
        int k = passo - LINHAS_BLOCO;
        if (k < rm_relatorio_num_linhas()) rm_relatorio_linha(k, linha, sizeof linha);
        else                               tarefas_linha_extra(linha, sizeof linha);
    }
    fputs(linha, stdout);

    if (++passo >= total) { passo = 0; return true; }
    return false;
}
