"""Simulador do escalonador por TAXA MONOTONICA (RM) - mesma logica do firmware do ESP32.

O laco e o mesmo do firmware (tempo virtual em microssegundos):
  1. le o tempo atual; 2. libera as tarefas cujo instante de ativacao chegou (prox += T);
  3. executa UM TRECHO da tarefa pronta de menor periodo; 4. se nao ha nenhuma, espera ate a
  proxima ativacao.  O processamento de audio (FIR, energia/evento, FFT, nota) e feito de verdade,
  em Python, bloco a bloco; as duracoes dos trechos seguem o modelo DUR_PADRAO (piores casos
  observados no ESP32).
"""
import math
from collections import deque

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np

import dsp
from dsp import N, FS

NOMES = ["tau1", "tau2", "tau3", "tau4"]
ATIVIDADES = ["Aquisição + FIR", "Energia e detecção de evento",
              "FFT + frequência + nota", "Atualização da saída (serial)"]
PERIODOS = [4000, 64000, 64000, 256000]          # T = D (us); ordem = prioridade RM
DELTA_FASE_US = 8000
FILA_JOBS = 4
LEITURA_MAX = 128
E_SINAL = 0.0003
BLOCOS_AQUECIMENTO = 8
INF = float("inf")

# Duracoes (us) dos trechos: piores casos observados no ESP32 (FIR ~3 us/amostra; FFT ~1,9 ms em
# 10 estagios + preparo/bit-reversal/pico; nota ate 725 us; saida ~8,5 ms em 10 linhas).
US_POR_AMOSTRA = 3.0
US_FIXO_TAU1 = 10.0
DUR_PADRAO = {
    "tau2": [97.0],
    "tau3": [100.0, 100.0] + [170.0] * 10 + [30.0, 725.0],
    "tau4": [900.0] + [800.0] * 7 + [1200.0, 800.0],
}


class RMSim:
    def __init__(self, audio, dur=None, tau4_dividida=True, verbose=False):
        self.audio = np.asarray(audio, dtype=np.float64)
        d = dict(DUR_PADRAO if dur is None else dur)
        self.dur3 = d["tau3"]
        self.dur4 = d["tau4"] if tau4_dividida else [sum(d["tau4"])]
        self.dur2 = d["tau2"][0]
        self.n_etapas = [1, 1, len(self.dur3), len(self.dur4)]
        self.verbose = verbose

        # escalonador
        self.prox = [0.0, INF, INF, float(PERIODOS[3])]
        self.fila = [deque() for _ in range(4)]
        self.etapa = [0] * 4
        self.c_acum = [0.0] * 4
        z = lambda: [0.0] * 4
        self.jobs = [0] * 4
        self.perdas = [0] * 4
        self.estouro = [0] * 4
        self.c_max, self.l_max, self.r_max = z(), z(), z()
        self.c_soma, self.r_soma = z(), z()
        self.trace = []                       # (id, ini_us, fim_us)
        self.liberacoes = [[] for _ in range(4)]

        # processamento
        self.fir = dsp.FIRBloco()
        self.det = dsp.DetectorEvento()
        self.buf = [np.zeros(N), np.zeros(N)]
        self.pos = 0
        self.idx_esc = 0
        self.pronto = None
        self.em_uso = None
        self.num_pronto = 0
        self.blocos = 0
        self.sobrescritas = self.perdidos = self.sem_buffer = self.atrasos = 0
        self.consumidas = 0
        self.fase_definida = False
        self.buf_atual = None
        self.bloco_atual = 0
        self.aquecendo = False
        self.energia = 0.0
        self.freq = 0.0
        self.nota = ("-", 0.0, "-")
        self.t_ini_bloco = 0.0
        self.evento_latch = False
        self.eventos = []                     # instantes (us) dos eventos detectados
        self.pub = None
        self.snap = None
        self.registros = []
        self.fir_bloco_us = 0.0

    # ---------------- tarefas (cada funcao executa um trecho e devolve a duracao em us) ----------------
    def _escrever(self, y, t_fim_job):
        i = 0
        while i < len(y):
            m = min(N - self.pos, len(y) - i)
            self.buf[self.idx_esc][self.pos:self.pos + m] = y[i:i + m]
            self.pos += m
            i += m
            if self.pos == N:                              # buffer completo -> troca ping-pong
                if self.pronto is not None:
                    self.perdidos += 1
                self.pronto = self.idx_esc
                self.blocos += 1
                self.num_pronto = self.blocos
                self.idx_esc ^= 1
                if self.em_uso == self.idx_esc:
                    self.sobrescritas += 1
                self.pos = 0
                if not self.fase_definida:
                    self.fase_definida = True
                    for j in (1, 2):
                        if self.prox[j] == INF:
                            self.prox[j] = t_fim_job + DELTA_FASE_US

    def _tau1(self, k, t):
        disp = int(t * FS / 1e6) - self.consumidas
        n = max(0, min(LEITURA_MAX, disp, len(self.audio) - self.consumidas))
        dur = US_FIXO_TAU1 + US_POR_AMOSTRA * n
        if n > 0:
            y = self.fir.process(self.audio[self.consumidas:self.consumidas + n])
            self.consumidas += n
            self._escrever(y, t + dur)
        return dur

    def _tau2(self, k, t):
        if self.em_uso is not None:
            self.atrasos += 1
            return self.dur2
        if self.pronto is None:
            self.sem_buffer += 1
            return self.dur2
        self.em_uso, self.pronto = self.pronto, None
        self.buf_atual = self.buf[self.em_uso]
        self.bloco_atual = self.num_pronto
        self.t_ini_bloco = t
        self.energia = dsp.energia_media(self.buf_atual)
        self.aquecendo = self.bloco_atual <= BLOCOS_AQUECIMENTO
        ev = False if self.aquecendo else self.det.atualizar(self.energia)
        if ev:
            self.eventos.append(t + self.dur2)
        self.evento_latch |= ev
        return self.dur2

    def _tau3(self, k, t):
        d = self.dur3[k]
        if self.buf_atual is None:
            return 1.0
        if k == len(self.dur3) - 2:                       # FFT concluida: pico
            f, _ = dsp.fft_pico(self.buf_atual)
            self.freq = 0.0 if (self.aquecendo or self.energia < E_SINAL) else f
        elif k == len(self.dur3) - 1:                     # nota + publicacao
            self.nota = dsp.identificar_nota(self.freq) if self.freq > 0 else ("-", 0.0, "-")
            self.pub = dict(bloco=self.bloco_atual, E=self.energia, f=self.freq, nota=self.nota,
                            t_proc=(t + d) - self.t_ini_bloco)
            self.em_uso = None
            self.buf_atual = None
        return d

    def _tau4(self, k, t):
        d = self.dur4[k]
        ultimo = len(self.dur4) - 1
        if k == 0 or len(self.dur4) == 1:
            self.snap = None
            if self.pub is not None:
                self.snap = dict(self.pub, evento=self.evento_latch)
                self.evento_latch = False
        if k == ultimo and self.snap is not None:
            s = self.snap
            nome, cents, status = s["nota"]
            reg = dict(t=s["bloco"] * N / FS, E=s["E"], evento=s["evento"], f=s["f"], nota=nome,
                       cents=cents, status=status, t_proc=s["t_proc"] / 1000.0)
            self.registros.append(reg)
            if self.verbose:
                self._imprimir(reg)
        return d

    @staticmethod
    def _imprimir(r):
        print(f"t = {r['t']:.3f} s\nEnergia = {r['E']:.4f}\nEvento = {'sim' if r['evento'] else 'nao'}")
        if r["f"] > 0:
            print(f"Frequência dominante = {r['f']:.1f} Hz\nNota = {r['nota']}\nErro = {r['cents']:.1f} cents")
        else:
            print("Frequência dominante = sem sinal\nNota = -\nErro = -")
        print(f"Status = {r['status']}\nTempo de processamento = {r['t_proc']:.3f} ms\n")

    # ---------------- escalonador ----------------
    def _liberar(self, t):
        for i in range(4):
            while self.prox[i] != INF and t >= self.prox[i]:
                if len(self.fila[i]) >= FILA_JOBS:
                    self.estouro[i] += 1
                else:
                    self.fila[i].append(self.prox[i])
                self.liberacoes[i].append(self.prox[i])
                self.prox[i] += PERIODOS[i]                # proxima_ativacao += T

    def rodar(self, t_fim_us=None):
        if t_fim_us is None:
            t_fim_us = len(self.audio) / FS * 1e6
        trechos = [self._tau1, self._tau2, self._tau3, self._tau4]
        t = 0.0
        while t < t_fim_us:
            self._liberar(t)                               # 1-2. tempo atual e liberacao
            i = next((j for j in range(4) if self.fila[j]), None)   # 3. maior prioridade pronta
            if i is None:                                  # 4. nada pronto: delay ate a proxima ativacao
                t = max(t, min(self.prox))
                continue
            k = self.etapa[i]
            dur = trechos[i](k, t)
            t0, t = t, t + dur
            self.c_acum[i] += dur
            self.l_max[i] = max(self.l_max[i], dur)
            self.trace.append((i, t0, t))
            self.etapa[i] += 1
            if self.etapa[i] >= self.n_etapas[i]:          # fim do job
                lib = self.fila[i].popleft()
                r = t - lib
                self.jobs[i] += 1
                self.c_soma[i] += self.c_acum[i]
                self.c_max[i] = max(self.c_max[i], self.c_acum[i])
                self.r_soma[i] += r
                self.r_max[i] = max(self.r_max[i], r)
                if r > PERIODOS[i]:
                    self.perdas[i] += 1
                self.c_acum[i] = 0.0
                self.etapa[i] = 0
        return self


# ---------------- analise de escalonabilidade ----------------
def analisar(C, L, T):
    """C, L, T em us (ordem = prioridade RM). Retorna uma linha por tarefa."""
    n = len(C)
    B = [max(L[i + 1:], default=0.0) for i in range(n)]
    linhas = []
    acc = 0.0
    for i in range(n):
        acc += C[i] / T[i]
        ll = acc + B[i] / T[i]
        lim = (i + 1) * (2 ** (1.0 / (i + 1)) - 1)
        r = C[i] + B[i]
        while True:                                       # Ri = Ci + Bi + soma ceil(Ri/Tj) Cj
            nr = C[i] + B[i] + sum(math.ceil(r / T[j]) * C[j] for j in range(i))
            if nr == r or nr > T[i]:
                r = nr
                break
            r = nr
        linhas.append(dict(C=C[i], L=L[i], T=T[i], B=B[i], ci_ti=C[i] / T[i], ll=ll, lim=lim,
                           R=r, ok_ll=ll <= lim, ok_rta=r <= T[i]))
    return linhas


def tabela_texto(sim, titulo=""):
    a = analisar(sim.c_max, sim.l_max, PERIODOS)
    out = [titulo] if titulo else []
    out.append(f"{'Tarefa':<7}{'Atividade':<32}{'T(ms)':>7}{'D(ms)':>7}{'C(ms)':>8}{'Prio':>6}"
               f"{'Ci/Ti':>8}{'L(ms)':>8}{'B(ms)':>8}{'R calc':>8}{'R obs.':>8}{'Perdas':>7}")
    for i, x in enumerate(a):
        out.append(f"{NOMES[i]:<7}{ATIVIDADES[i]:<32}{x['T']/1000:>7.0f}{x['T']/1000:>7.0f}{x['C']/1000:>8.3f}"
                   f"{i+1:>6}{x['ci_ti']:>8.4f}{x['L']/1000:>8.3f}{x['B']/1000:>8.3f}{x['R']/1000:>8.3f}"
                   f"{sim.r_max[i]/1000:>8.3f}{sim.perdas[i] + sim.estouro[i]:>7}")
    out.append("(R obs. = tempo de resposta máximo observado na simulação; Prio 1 = maior)")
    out.append(f"Utilização total U = {sum(x['ci_ti'] for x in a)*100:.2f} %")
    out.append("Teste de Liu & Layland com bloqueio: Σ(Cj/Tj, j≤i) + Bi/Ti ≤ i·(2^(1/i) − 1)")
    for i, x in enumerate(a):
        out.append(f"  {NOMES[i]}: {x['ll']*100:6.2f} % <= {x['lim']*100:6.2f} % -> "
                   f"{'ok' if x['ok_ll'] else 'inconclusivo (aplicar a análise do tempo de resposta)'};"
                   f"  R = {x['R']/1000:.3f} ms {'<=' if x['ok_rta'] else '>'} D = {x['T']/1000:.0f} ms")
    ok = all(x['ok_rta'] for x in a)
    out.append("Conjunto escalonável por RM: " + ("SIM" if ok else "NÃO"))
    return "\n".join(out)


# ---------------- diagrama de Gantt ----------------
def plotar_gantt(trace, t_ini, t_fim, caminho, liberacoes=None, titulo=""):
    """trace: lista de (id 0..3, ini_us, fim_us). Janela [t_ini, t_fim] em us."""
    cores = ["#1f77b4", "#2ca02c", "#d62728", "#9467bd"]
    fig, ax = plt.subplots(figsize=(13, 3.6))
    for (i, a, b) in trace:
        if b < t_ini or a > t_fim:
            continue
        ax.barh(i, (b - a) / 1000.0, left=(a - t_ini) / 1000.0, height=0.55, color=cores[i],
                edgecolor="black", linewidth=0.25)
    if liberacoes is not None:
        for i, lst in enumerate(liberacoes):
            xs = [(x - t_ini) / 1000.0 for x in lst if t_ini <= x <= t_fim]
            ax.plot(xs, [i + 0.38] * len(xs), "v", color="black", markersize=4)
    ax.set_yticks(range(4))
    ax.set_yticklabels([f"{NOMES[i]} (T={PERIODOS[i]//1000} ms)" for i in range(4)])
    ax.invert_yaxis()
    ax.set_xlim(0, (t_fim - t_ini) / 1000.0)
    ax.set_xlabel("tempo (ms)   ▼ = liberação da tarefa")
    ax.set_title(titulo or "Diagrama de Gantt da escala RM (1 hiperperíodo = 256 ms)")
    ax.grid(True, axis="x", alpha=0.3)
    fig.tight_layout()
    fig.savefig(caminho, dpi=140)
    plt.close(fig)
