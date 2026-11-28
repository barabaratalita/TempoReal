"""Gera os WAVs de teste (16 kHz, mono, 16 bits) na pasta atual."""
import wave
import numpy as np

FS = 16000
FADE_MS = 5
AMP = 0.8


def tom(freq, dur, amp=AMP):
    n = int(FS * dur)
    i = np.arange(n)
    fade = int(FS * FADE_MS / 1000)
    env = np.minimum(1.0, np.minimum(i / fade, (n - 1 - i) / fade))
    return amp * env * np.sin(2 * np.pi * freq * i / FS)


def silencio(dur):
    return np.zeros(int(FS * dur))


def palma(dur=0.06, amp=1.0, seed=0):
    """Rajada de ruido com decaimento exponencial (palma/batida)."""
    rng = np.random.default_rng(seed)
    n = int(FS * dur)
    return amp * rng.standard_normal(n) * np.exp(-np.arange(n) / (0.012 * FS)) / 2


def salvar(nome, x):
    x = np.clip(x, -1, 1)
    pcm = (x * 32767).astype("<i2")
    with wave.open(nome, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(FS)
        w.writeframes(pcm.tobytes())
    print("gerado:", nome)


def melodia():
    notas = [262, 262, 294, 262, 349, 330,
             262, 262, 294, 262, 392, 349,
             262, 262, 523, 440, 349, 330, 294,
             466, 466, 440, 349, 392, 349]
    durs = [0.5, 0.5, 1, 1, 1, 2,
            0.5, 0.5, 1, 1, 1, 2,
            0.5, 0.5, 1, 1, 1, 1, 2,
            0.5, 0.5, 1, 1, 1, 2]
    assert len(notas) == len(durs)
    partes = []
    for f, d in zip(notas, durs):
        partes += [tom(f, d), silencio(0.05)]
    return np.concatenate(partes)


if __name__ == "__main__":
    for f in (220, 440, 880):
        salvar(f"tom{f}.wav", tom(f, 2.0))
    salvar("melody.wav", melodia())
    # 3 palmas separadas por silencio + inicio de uma nota
    ev = np.concatenate([silencio(0.5), palma(seed=1), silencio(0.6),
                         palma(seed=2), silencio(0.6), palma(seed=3),
                         silencio(0.6), tom(440, 0.5), silencio(0.5)])
    salvar("eventos.wav", ev)
