"""Versao de teste em PC: mesmo fluxo por blocos do ESP32.

Uso:
    python simulador_pc.py melody.wav
    python simulador_pc.py tom440.wav --saida-cada 1
    python simulador_pc.py melody.wav --persample     # FIR amostra a amostra
"""
import argparse
import time
import wave
from collections import defaultdict

import numpy as np
from scipy.signal import resample_poly

import dsp
from dsp import N, FS

FRAME_S = N / FS          # 0,064 s
PRAZO_S = FRAME_S         # prazo de cada atividade de bloco = 64 ms


def ler_wav(caminho):
    with wave.open(caminho, "rb") as w:
        fs = w.getframerate()
        ch = w.getnchannels()
        raw = w.readframes(w.getnframes())
        assert w.getsampwidth() == 2, "use WAV de 16 bits"
    x = np.frombuffer(raw, dtype="<i2").astype(np.float64) / 32768.0
    if ch > 1:
        x = x.reshape(-1, ch)[:, 0]
    if fs != FS:
        from math import gcd
        g = gcd(fs, FS)
        x = resample_poly(x, FS // g, fs // g)
    return x


class Executivo:
    """Executivo ciclico simplificado.

    Ciclo menor (quadro) = 64 ms (um bloco). Ciclo maior = `maior` quadros.
    Cada tarefa: (nome, periodo_em_quadros, fase). Executa se ciclo % periodo == fase.
    """

    def __init__(self, funcoes, tabela):
        self.funcoes = funcoes
        self.tabela = tabela
        self.tempos = defaultdict(list)
        self.ciclo = 0

    def quadro(self):
        for nome, periodo, fase in self.tabela:
            if self.ciclo % periodo == fase:
                t0 = time.perf_counter()
                self.funcoes[nome]()
                self.tempos[nome].append(time.perf_counter() - t0)
        self.ciclo += 1


def processar(sinal, saida_cada=4, verbose=True, persample=False,
              interp=None):
    if interp is not None:
        dsp.USE_INTERP = interp

    fir = dsp.FIR() if persample else dsp.FIRBloco()
    det = dsp.DetectorEvento()

    buf = [np.zeros(N), np.zeros(N)]   # ping-pong
    ativo = 0                          # buffer que esta recebendo
    pronto = {"idx": None}
    estado = {"bloco": 0, "E": 0.0, "evento": False, "evento_latch": False,
              "f": 0.0, "nota": "-", "cents": 0.0, "status": "-",
              "t_proc": 0.0, "y": None}
    registros = []
    t_fir_blocos = []
    perdas = 0

    # ---- atividades do executivo -------------------------------------
    def verificar_buffer():
        estado["y"] = buf[pronto["idx"]] if pronto["idx"] is not None else None

    def energia_evento():
        if estado["y"] is None:
            return
        estado["E"] = dsp.energia_media(estado["y"])
        estado["evento"] = det.atualizar(estado["E"])
        estado["evento_latch"] |= estado["evento"]

    def fft_freq():
        if estado["y"] is None:
            return
        estado["f"], _ = dsp.fft_pico(estado["y"])

    def nota():
        if estado["y"] is None:
            return
        estado["nota"], estado["cents"], estado["status"] = \
            dsp.identificar_nota(estado["f"])

    def saida():
        if estado["y"] is None:
            return
        t = estado["bloco"] * FRAME_S
        ev = "sim" if estado["evento_latch"] else "nao"
        registros.append(dict(t=t, E=estado["E"], evento=estado["evento_latch"],
                              f=estado["f"], nota=estado["nota"],
                              cents=estado["cents"], status=estado["status"]))
        if verbose:
            print(f"t = {t:.3f} s\nEnergia = {estado['E']:.3f}\n"
                  f"Evento = {ev}\nFrequência dominante = {estado['f']:.1f} Hz\n"
                  f"Nota = {estado['nota']}\nErro = {estado['cents']:.1f} cents\n"
                  f"Status = {estado['status']}\n"
                  f"Tempo de processamento = {estado['t_proc']*1e3:.3f} ms\n")
        estado["evento_latch"] = False

    # Tabela do executivo: (atividade, periodo [quadros], fase)
    tabela = [("verificar_buffer", 1, 0), ("energia_evento", 1, 0),
              ("fft", 1, 0), ("nota", 1, 0), ("saida", saida_cada, saida_cada - 1)]
    funcoes = {"verificar_buffer": verificar_buffer, "energia_evento": energia_evento,
               "fft": fft_freq, "nota": nota, "saida": saida}
    ex = Executivo(funcoes, tabela)

    # ---- aquisicao + FIR + ping-pong + executivo -----------------------
    n_blocos = len(sinal) // N
    ocupado = None
    estourou = 0
    for k in range(n_blocos):
        bloco = sinal[k * N:(k + 1) * N]

        # aquisicao + FIR (uma amostra por vez no ESP32; aqui por bloco)
        t0 = time.perf_counter()
        if persample:
            y = np.array([fir.process(x) for x in bloco])
        else:
            y = fir.process(bloco)
        t_fir_blocos.append(time.perf_counter() - t0)
        buf[ativo][:] = y

        # buffer completo -> troca ping-pong
        if pronto["idx"] is not None and ocupado == pronto["idx"]:
            perdas += 1
        pronto["idx"] = ativo
        ativo ^= 1
        estado["bloco"] = k + 1

        # o executivo roda enquanto o outro buffer e preenchido
        ta = time.perf_counter()
        ex.quadro()
        dur = time.perf_counter() - ta
        estado["t_proc"] = dur
        if dur > PRAZO_S:
            estourou += 1

    return dict(registros=registros, tempos=ex.tempos, t_fir=t_fir_blocos,
                estouros=estourou, perdas=perdas, tabela=tabela, n_blocos=n_blocos)


def relatorio_tempos(res):
    print("=== Tempos medidos (PC) ===")
    print(f"{'Atividade':<18}{'Periodo':>10}{'Prazo':>10}{'medio(ms)':>12}{'max(ms)':>10}")
    per = {n: p for n, p, _ in res["tabela"]}
    linhas = [("FIR (por bloco)", res["t_fir"], "64 ms")]
    for nome, lst in res["tempos"].items():
        linhas.append((nome, lst, f"{per[nome]*64} ms"))
    for nome, lst, p in linhas:
        a = np.array(lst) * 1e3
        print(f"{nome:<18}{p:>10}{p:>10}{a.mean():>12.4f}{a.max():>10.4f}")
    soma = sum(max(v) for v in res["tempos"].values()) * 1e3
    print(f"Soma dos piores casos do quadro: {soma:.3f} ms (prazo 64 ms)")
    print(f"Quadros que estouraram o prazo: {res['estouros']} | blocos perdidos: {res['perdas']}")


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("wav")
    ap.add_argument("--saida-cada", type=int, default=4)
    ap.add_argument("--persample", action="store_true")
    ap.add_argument("--interp", action="store_true")
    a = ap.parse_args()
    sinal = ler_wav(a.wav)
    r = processar(sinal, a.saida_cada, True, a.persample, a.interp or None)
    relatorio_tempos(r)
