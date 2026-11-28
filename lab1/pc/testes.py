"""Testes obrigatorios 1-4 (versao PC). Execute: python testes.py"""
import numpy as np
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from scipy.signal import welch

import dsp
from dsp import N, FS
from gerar_sinais import tom, silencio, palma, FS as FS_GER
from simulador_pc import processar, relatorio_tempos

assert FS == FS_GER


def teste1():
    print("\n===== Teste 1 - Frequencia conhecida =====")
    print(f"{'Tom':>6} | {'f bin':>8} {'nota':>5} {'cents':>8} {'status':>8} |"
          f" {'f interp':>9} {'nota':>5} {'cents':>8} {'status':>8}")
    for f0 in (220, 440, 880):
        y = tom(f0, 1.0)
        out = []
        for interp in (False, True):
            f, _ = dsp.fft_pico(y[:N * 4][N:2 * N], interp=interp)
            out.append((f,) + dsp.identificar_nota(f))
        (f1, n1, c1, s1), (f2, n2, c2, s2) = out
        print(f"{f0:>6} | {f1:>8.1f} {n1:>5} {c1:>8.1f} {s1:>8} |"
              f" {f2:>9.2f} {n2:>5} {c2:>8.1f} {s2:>8}")


def teste2():
    print("\n===== Teste 2 - Deteccao de evento =====")
    x = np.concatenate([silencio(0.5), palma(seed=1), silencio(0.6),
                        palma(seed=2), silencio(0.6), palma(seed=3),
                        silencio(0.6), tom(440, 0.5), silencio(0.5)])
    esperado = 4
    r = processar(x, saida_cada=1, verbose=False)
    eventos = [(round(g["t"], 3)) for g in r["registros"] if g["evento"]]
    print(f"Esperados: {esperado} | detectados: {len(eventos)} | instantes (s): {eventos}")
    print("OK" if len(eventos) == esperado else "FALHOU (ajuste E_ON/E_OFF/REFRATARIO)")

    # uma nota longa nao deve gerar varios eventos
    r = processar(tom(440, 1.5), saida_cada=1, verbose=False)
    n = sum(g["evento"] for g in r["registros"])
    print(f"Nota continua de 1,5 s: {n} evento(s) (esperado 1)")


def teste3():
    print("\n===== Teste 3 - Filtro FIR =====")
    rng = np.random.default_rng(0)
    x = 0.3 * rng.standard_normal(FS * 4)   # ruido branco: todas as frequencias
    y = dsp.FIRBloco().process(x)
    f, Px = welch(x, FS, nperseg=1024)
    _, Py = welch(y, FS, nperseg=1024)
    plt.figure(figsize=(7, 4))
    plt.semilogy(f, Px, label="antes do FIR")
    plt.semilogy(f, Py, label="depois do FIR")
    plt.axvline(4000, color="r", ls="--", label="4 kHz")
    plt.xlabel("Frequencia (Hz)")
    plt.ylabel("Densidade espectral")
    plt.legend()
    plt.grid(True, which="both")
    plt.tight_layout()
    plt.savefig("teste3_espectro_fir.png", dpi=130)
    for lo, hi in ((500, 1500), (4500, 5500), (6000, 7500)):
        m = (f >= lo) & (f <= hi)
        att = 10 * np.log10(Py[m].mean() / Px[m].mean())
        print(f"Banda {lo}-{hi} Hz: variacao {att:6.1f} dB")
    # tons: 1 kHz passa, 6 kHz e atenuado
    for ft in (1000, 6000):
        t = tom(ft, 1.0, amp=0.5)
        yt = dsp.FIRBloco().process(t)
        g = 20 * np.log10(np.std(yt[200:]) / np.std(t[200:]))
        print(f"Tom {ft} Hz: ganho {g:6.1f} dB")
    print("Figura: teste3_espectro_fir.png")


def teste4():
    print("\n===== Teste 4 - Executivo ciclico e prazos =====")
    x = np.concatenate([tom(262, 1), silencio(0.3), palma(seed=5),
                        silencio(0.5), tom(880, 1)] * 10)
    r = processar(x, saida_cada=4, verbose=False)
    relatorio_tempos(r)
    tab = r["tabela"]
    print("\nTabela do executivo (ciclo maior = 4 quadros de 64 ms):")
    print(f"{'Atividade':<18}" + "".join(f"{'Q'+str(i):>6}" for i in range(4)))
    for nome, per, fase in tab:
        print(f"{nome:<18}" + "".join(f"{'X' if i % per == fase else '-':>6}" for i in range(4)))
    soma = sum(max(v) for v in r["tempos"].values()) * 1e3
    print(f"\nFactivel no PC? {'SIM' if soma < 64 and r['estouros'] == 0 else 'NAO'} "
          f"(pior caso {soma:.3f} ms < 64 ms)")


if __name__ == "__main__":
    teste1()
    teste2()
    teste3()
    teste4()
