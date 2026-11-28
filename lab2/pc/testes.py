"""Testes obrigatorios 1-4 (versao PC, escalonador RM). Execute: python3 testes.py"""
import numpy as np
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from scipy.signal import welch

import dsp
from dsp import N, FS
from gerar_sinais import tom, silencio, palma
from rm_sim import RMSim, tabela_texto, plotar_gantt, PERIODOS


def teste1():
    print("\n===== Teste 1 - Frequencia conhecida =====")
    print(f"{'Tom':>6} | {'f bin':>8} {'nota':>5} {'cents':>8} {'status':>8} |"
          f" {'f interp':>9} {'nota':>5} {'cents':>8} {'status':>8}")
    for f0 in (220, 440, 880):
        x = tom(f0, 3.0)
        sim = RMSim(x).rodar()
        reg = [r for r in sim.registros if r["f"] > 0][-1]          # ultimo resultado impresso por tau4
        yb = dsp.FIRBloco().process(x)[5 * N:6 * N]
        fi, _ = dsp.fft_pico(yb, interp=True)
        ni, ci, si = dsp.identificar_nota(fi)
        print(f"{f0:>6} | {reg['f']:>8.1f} {reg['nota']:>5} {reg['cents']:>8.1f} {reg['status']:>8} |"
              f" {fi:>9.2f} {ni:>5} {ci:>8.1f} {si:>8}")


def sinal_eventos():
    return np.concatenate([silencio(1.0), palma(seed=1), silencio(0.8), palma(seed=2), silencio(0.8),
                           palma(seed=3), silencio(0.8), tom(440, 0.5), silencio(0.8)])


def teste2():
    print("\n===== Teste 2 - Deteccao de evento =====")
    sim = RMSim(sinal_eventos()).rodar()
    inst = [round(t / 1e6, 3) for t in sim.eventos]
    print(f"Esperados: 4 | detectados: {len(inst)} | instantes (s): {inst}")
    print("OK" if len(inst) == 4 else "FALHOU (ajuste E_ON/E_OFF/REFRATARIO)")
    sim = RMSim(np.concatenate([silencio(1.0), tom(440, 1.5), silencio(0.5)])).rodar()
    print(f"Nota continua de 1,5 s: {len(sim.eventos)} evento(s) (esperado 1)")


def teste3():
    print("\n===== Teste 3 - Filtro FIR =====")
    rng = np.random.default_rng(0)
    x = 0.3 * rng.standard_normal(FS * 4)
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
    plt.close()
    for lo, hi in ((500, 1500), (4500, 5500), (6000, 7500)):
        m = (f >= lo) & (f <= hi)
        print(f"Banda {lo}-{hi} Hz: variacao {10*np.log10(Py[m].mean()/Px[m].mean()):6.1f} dB")
    for ft in (1000, 6000):
        t = tom(ft, 1.0, amp=0.5)
        yt = dsp.FIRBloco().process(t)
        print(f"Tom {ft} Hz: ganho {20*np.log10(np.std(yt[200:])/np.std(t[200:])):6.1f} dB")
    print("Figura: teste3_espectro_fir.png")


def teste4():
    print("\n===== Teste 4 - Escalonabilidade por taxa monotonica =====")
    audio = np.concatenate([tom(262, 1.0), silencio(0.4), palma(seed=5), silencio(0.6), tom(880, 1.0),
                            silencio(0.4), palma(seed=6), silencio(0.8), tom(440, 1.0)] * 2)
    sim = RMSim(audio).rodar()
    print(tabela_texto(sim, "--- Tau4 DIVIDIDA em 10 trechos (1 linha por trecho) ---"))
    print(f"Sobrescritas: {sim.sobrescritas} | blocos perdidos: {sim.perdidos} | "
          f"jobs sem buffer: {sim.sem_buffer} | atrasos de tau3: {sim.atrasos}")
    # Gantt de um hiperperiodo (256 ms) em regime, com as preempcoes
    t_ini = 256000 * 5
    plotar_gantt(sim.trace, t_ini, t_ini + 256000, "gantt_rm.png", sim.liberacoes,
                 "Gantt da escala RM (simulação) - 1 hiperperíodo = 256 ms")
    print("Figura: gantt_rm.png")

    sim2 = RMSim(audio, tau4_dividida=False).rodar()
    print()
    print(tabela_texto(sim2, "--- Contraexemplo: tau4 SEM dividir (1 trecho de ~8,5 ms) ---"))


if __name__ == "__main__":
    teste1()
    teste2()
    teste3()
    teste4()
