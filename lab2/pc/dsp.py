"""Blocos de processamento (mesmo algoritmo do firmware do ESP32)."""
import math
import numpy as np
from scipy.signal import lfilter

from coeficientes import B, FS

N = 1024
F_MIN = 80.0
F_MAX = 1200.0
RES = FS / N  # 15,625 Hz

# Parametros de deteccao de evento (histerese + tempo refratario)
E_ON = 0.004       # energia que dispara o evento
E_OFF = 0.002      # energia abaixo da qual o evento termina (histerese)
REFRATARIO = 3     # blocos bloqueados apos um evento (3 x 64 ms)

USE_HANN = True    # janela de Hann antes da FFT (reduz vazamento espectral)
USE_INTERP = False  # True = interpolacao parabolica do pico

NOMES = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"]


class FIR:
    """FIR amostra a amostra com estado preservado entre blocos."""

    def __init__(self, b=B):
        self.b = np.asarray(b, dtype=np.float64)
        self.hist = np.zeros(len(b))

    def process(self, x):
        self.hist = np.roll(self.hist, 1)
        self.hist[0] = x
        return float(np.dot(self.b, self.hist))


class FIRBloco:
    """Equivalente ao FIR acima, vetorizado (lfilter com estado zi)."""

    def __init__(self, b=B):
        self.b = np.asarray(b)
        self.zi = np.zeros(len(b) - 1)

    def process(self, x):
        y, self.zi = lfilter(self.b, [1.0], x, zi=self.zi)
        return y


class DetectorEvento:
    def __init__(self):
        self.ativo = False
        self.bloqueio = 0

    def atualizar(self, energia):
        """Retorna True apenas na borda de subida (um evento por som)."""
        evento = False
        if self.bloqueio > 0:
            self.bloqueio -= 1
        if not self.ativo:
            if energia > E_ON and self.bloqueio == 0:
                self.ativo = True
                evento = True
        else:
            if energia < E_OFF:
                self.ativo = False
                self.bloqueio = REFRATARIO
        return evento


def energia_media(y):
    return float(np.mean(np.square(y)))


def fft_pico(y, interp=USE_INTERP, hann=USE_HANN):
    """Retorna (freq_dominante_Hz, indice_do_pico)."""
    x = np.asarray(y, dtype=np.float64)
    x = x - x.mean()   # remove offset DC (igual ao firmware)
    if hann:
        x = x * np.hanning(len(x))
    mag = np.abs(np.fft.rfft(x))
    k_min = int(math.ceil(F_MIN / RES))
    k_max = int(math.floor(F_MAX / RES))
    k = k_min + int(np.argmax(mag[k_min:k_max + 1]))  # ignora DC
    f = k * RES
    if interp and 1 <= k < len(mag) - 1:
        a, b, c = (math.log(mag[k - 1] + 1e-20), math.log(mag[k] + 1e-20),
                   math.log(mag[k + 1] + 1e-20))
        den = a - 2 * b + c
        if den != 0:
            f = (k + 0.5 * (a - c) / den) * RES
    return f, k


def identificar_nota(f):
    """Retorna (nome, cents, status)."""
    m = round(69 + 12 * math.log2(f / 440.0))
    f_ref = 440.0 * 2 ** ((m - 69) / 12)
    cents = 1200 * math.log2(f / f_ref)
    nome = f"{NOMES[m % 12]}{m // 12 - 1}"
    if abs(cents) <= 10:
        status = "afinado"
    elif cents < -10:
        status = "abaixo"
    else:
        status = "acima"
    return nome, cents, status
