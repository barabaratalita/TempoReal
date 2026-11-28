"""Projeto do FIR passa-baixas (fc = 4 kHz, Fs = 16 kHz, janela de Hamming).

Gera:
  - pc/coeficientes.py            (usado pela versão de teste em PC)
  - esp32_idf/main/coeficientes.h (usado pelo firmware do ESP32)
"""
import os
import numpy as np
from scipy.signal import firwin, freqz

FS = 16000
FC = 4000
NUM_TAPS = 31
JANELA = "hamming"

AQUI = os.path.dirname(os.path.abspath(__file__))
RAIZ = os.path.dirname(AQUI)


def projetar():
    return firwin(NUM_TAPS, FC, fs=FS, window=JANELA)


def main():
    b = projetar()

    with open(os.path.join(AQUI, "coeficientes.py"), "w") as f:
        f.write("# Gerado por projeto_fir.py - nao editar\n")
        f.write(f"FS = {FS}\nFC = {FC}\nNUM_TAPS = {NUM_TAPS}\n")
        f.write("B = [\n")
        for c in b:
            f.write(f"    {c:.10f},\n")
        f.write("]\n")

    with open(os.path.join(RAIZ, "esp32_idf", "main", "coeficientes.h"), "w") as f:
        f.write("// Gerado por projeto_fir.py - nao editar\n")
        f.write(f"// FIR passa-baixas, fc = {FC} Hz, Fs = {FS} Hz, "
                f"{NUM_TAPS} taps, janela {JANELA} (scipy.signal.firwin)\n")
        f.write("#pragma once\n")
        f.write(f"#define FIR_TAPS {NUM_TAPS}\n")
        f.write("static const float FIR_B[FIR_TAPS] = {\n")
        for c in b:
            f.write(f"    {c:.10f}f,\n")
        f.write("};\n")

    print(f"Taps: {NUM_TAPS}  | metodo: firwin (janelas), janela {JANELA}")
    print("Coeficientes:")
    for i, c in enumerate(b):
        print(f"  b[{i:2d}] = {c:.10f}")
    print(f"Soma dos coeficientes (ganho DC): {b.sum():.6f}")

    w, h = freqz(b, worN=4096, fs=FS)
    for f0 in (1000, 4000, 5000, 6000, 7000):
        i = np.argmin(abs(w - f0))
        print(f"  |H({f0} Hz)| = {20*np.log10(abs(h[i])+1e-12):7.2f} dB")

    try:
        import matplotlib
        matplotlib.use("Agg")
        import matplotlib.pyplot as plt
        plt.figure(figsize=(7, 4))
        plt.plot(w, 20 * np.log10(abs(h) + 1e-12))
        plt.axvline(FC, color="r", ls="--", label="fc = 4 kHz")
        plt.ylim(-90, 5)
        plt.xlabel("Frequencia (Hz)")
        plt.ylabel("Ganho (dB)")
        plt.title(f"Resposta em frequencia do FIR ({NUM_TAPS} taps)")
        plt.grid(True)
        plt.legend()
        plt.tight_layout()
        plt.savefig(os.path.join(AQUI, "resposta_fir.png"), dpi=130)
        print("Figura: pc/resposta_fir.png")
    except Exception as e:  # matplotlib opcional
        print("Sem grafico:", e)


if __name__ == "__main__":
    main()
