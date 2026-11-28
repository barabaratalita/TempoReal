"""Versao de teste em PC: mesmo fluxo por blocos e mesmo escalonador RM do ESP32.

Uso:
    python3 simulador_pc.py melody.wav
    python3 simulador_pc.py tom440.wav --sem-divisao     # tau4 sem trechos (mostra a perda de prazo)
"""
import argparse
import wave
from math import gcd

import numpy as np
from scipy.signal import resample_poly

from dsp import FS
from rm_sim import RMSim, tabela_texto, plotar_gantt, PERIODOS


def ler_wav(caminho):
    with wave.open(caminho, "rb") as w:
        fs, ch, raw = w.getframerate(), w.getnchannels(), w.readframes(w.getnframes())
        assert w.getsampwidth() == 2, "use WAV de 16 bits"
    x = np.frombuffer(raw, dtype="<i2").astype(np.float64) / 32768.0
    if ch > 1:
        x = x.reshape(-1, ch)[:, 0]
    if fs != FS:
        g = gcd(fs, FS)
        x = resample_poly(x, FS // g, fs // g)
    return x


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("wav")
    ap.add_argument("--sem-divisao", action="store_true")
    a = ap.parse_args()
    sim = RMSim(ler_wav(a.wav), tau4_dividida=not a.sem_divisao, verbose=True).rodar()
    print(tabela_texto(sim, "=== Análise RM (versão PC) ==="))
