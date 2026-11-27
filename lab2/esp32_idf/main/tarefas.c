#include "tarefas.h"
#include "app_config.h"
#include "audio_i2s.h"
#include "fir.h"
#include "fft.h"
#include "evento.h"
#include "nota.h"
#include "pingpong.h"
#include "rm.h"
#include "saida.h"
#include "esp_cpu.h"
#include <stdio.h>

resultado_t g_res;
int ID_AQ, ID_EVENTO, ID_FFT, ID_SAIDA;

/* ================= tau1: aquisicao + FIR (T = 8 ms) =================
 * Drena o que o DMA ja tem (0..MAX_LEITURA amostras), filtra amostra a amostra
 * e grava no buffer ping-pong ativo. O estado do FIR nunca e reiniciado. */
static int32_t  raw[MAX_LEITURA];
static float    dc = 0.0f;
static uint64_t fir_ciclos = 0, fir_amostras = 0;

static bool tarefa_aquisicao(void)
{
    int n = audio_i2s_ler(raw, MAX_LEITURA);
    if (n == 0) { rm_job_vazio(); return true; }

    for (int i = 0; i < n; i++) {
        /* INMP441: 24 bits uteis nos MSB de 32; normaliza p/ +-1 e aplica ganho */
        float x = (float)(raw[i] >> 8) * (GANHO_MIC / 8388608.0f);
#if REMOVER_DC
        dc += DC_ALPHA * (x - dc);
        x -= dc;
#endif
        uint32_t c0 = esp_cpu_get_cycle_count();
        float y = fir_process(x);
        fir_ciclos += (uint32_t)(esp_cpu_get_cycle_count() - c0);
        pp_escrever(y);                 /* troca ping-pong dentro, quando completa N amostras */
    }
    fir_amostras += n;
    return true;
}

float tarefas_fir_us_por_amostra(void)
{
    if (fir_amostras == 0) return 0.0f;
    return (float)((double)fir_ciclos / (double)fir_amostras / CPU_MHZ);
}

/* ================= tau2: energia + deteccao de evento (T = 64 ms) =================
 * Um unico trecho (~1024 MACs). Maior prioridade que tau3 (mesmo T): e curta,
 * e o resultado alimenta a decisao "ha sinal" usada por tau3. */
static uint32_t ev_ultimo = 0;

static bool tarefa_evento(void)
{
    uint32_t seq;
    const float *y = pp_obter(&seq);
    if (!y || seq == ev_ultimo) { rm_job_vazio(); return true; }

    if (seq > ev_ultimo + 1) g_res.blocos_pulados += seq - ev_ultimo - 1;
    ev_ultimo = seq;

    if (seq <= BLOCOS_AQUECIMENTO) {          /* ignora transitorio do microfone/FIR */
        evento_reset();
        pp_consumir(PP_EVENTO, seq);
        rm_job_vazio();
        return true;
    }

    float e = evento_energia(y);
    bool ev = evento_atualizar(e);
    g_res.energia = e;
    g_res.seq_evento = seq;
    if (ev) { g_res.n_eventos++; g_res.evento_pendente = true; }
    pp_consumir(PP_EVENTO, seq);
    return true;
}

/* ================= tau3: FFT + frequencia dominante + nota (T = 64 ms) =================
 * Fatiada: passo 0 copia+janela; depois bit-reversal e 10 estagios (1 trecho cada);
 * ultimo trecho faz busca do pico e nota. Cada trecho ~ dezenas/centenas de us. */
static int      fft_estado = 0;
static uint32_t fft_ultimo = 0, fft_seq = 0;
static float    fft_energia = 0;

static bool tarefa_fft(void)
{
    if (fft_estado == 0) {
        uint32_t seq;
        const float *y = pp_obter(&seq);
        if (!y || seq == fft_ultimo) { rm_job_vazio(); return true; }

        if (seq > fft_ultimo + 1) g_res.blocos_pulados += seq - fft_ultimo - 1;
        fft_ultimo = seq;

        if (seq <= BLOCOS_AQUECIMENTO) {
            pp_consumir(PP_FFT, seq);
            rm_job_vazio();
            return true;
        }
        fft_energia = (g_res.seq_evento == seq) ? g_res.energia : evento_energia(y);
        fft_seq = seq;
        fft_iniciar(y);                   /* copia + janela: depois disso o buffer pode ser liberado */
        pp_consumir(PP_FFT, seq);
        fft_estado = 1;
        return false;
    }

    if (!fft_passo()) return false;       /* ainda ha estagios: devolve o controle ao escalonador */

    fft_estado = 0;
    float f = (fft_energia < E_SINAL) ? 0.0f : fft_resultado();
    g_res.freq = f;
    g_res.nota = nota_da_frequencia(f);
    g_res.seq_fft = fft_seq;
    return true;
}


void tarefas_registrar(void)
{
    g_res.nota = nota_da_frequencia(0.0f);
    ID_AQ     = rm_adicionar("tau1_aq",  PERIODO_AQUISICAO_US, 0, tarefa_aquisicao);
    ID_EVENTO = rm_adicionar("tau2_ev",  PERIODO_EVENTO_US,    0, tarefa_evento);
    ID_FFT    = rm_adicionar("tau3_fft", PERIODO_FFT_US,       0, tarefa_fft);
    ID_SAIDA  = rm_adicionar("tau4_out", PERIODO_SAIDA_US,     0, tarefa_saida);
}

void tarefas_linha_extra(char *b, size_t n)
{
    snprintf(b, n, "FIR(%d taps)=%.2f us/amostra | PP blocos=%lu overruns=%lu pulados=%lu\n",
             fir_num_taps(), (double)tarefas_fir_us_por_amostra(),
             (unsigned long)pp_blocos(), (unsigned long)pp_overruns(),
             (unsigned long)g_res.blocos_pulados);
}
