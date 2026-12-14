"""Solkustens ljudeffekter, syntetiserade från grunden (inga lånade ljud)."""
import numpy as np
from scipy.io import wavfile
from scipy.signal import butter, sosfilt
import os

SR = 44100
OUT = os.path.join(os.path.dirname(__file__), "out")
os.makedirs(OUT, exist_ok=True)
rng = np.random.default_rng(7)


def t(sec):
    return np.arange(int(sec * SR)) / SR


def lp(x, f, order=2):
    return sosfilt(butter(order, f, "low", fs=SR, output="sos"), x)


def hp(x, f, order=2):
    return sosfilt(butter(order, f, "high", fs=SR, output="sos"), x)


def bp(x, lo, hi, order=2):
    return sosfilt(butter(order, [lo, hi], "band", fs=SR, output="sos"), x)


def noise(sec):
    return rng.uniform(-1, 1, int(sec * SR))


def env(n, a=0.005, d=0.2):
    tt = np.arange(n) / SR
    return np.minimum(tt / max(a, 1e-4), 1.0) * np.exp(-tt / d)


def save(name, x, peak=0.9):
    x = np.asarray(x, dtype=np.float64)
    m = np.max(np.abs(x)) + 1e-9
    x = x / m * peak
    wavfile.write(os.path.join(OUT, name + ".wav"), SR, (x * 32767).astype(np.int16))


def loop_fade(x, fade=0.25):
    """Gör ett ljud sömlöst loopbart genom att blanda in slutet i början."""
    n = int(fade * SR)
    head, body, tail = x[:n], x[n:-n], x[-n:]
    w = np.linspace(0, 1, n)
    return np.concatenate([tail * (1 - w) + head * w, body])




def rifle():
    sec = 0.6
    tt = t(sec)
    crack = hp(noise(sec), 1500)*np.exp(-tt*70)
    body = lp(noise(sec), 4000)*np.exp(-tt*22)
    boom = np.sin(2*np.pi*(95*np.exp(-tt*9)+45)*tt)*np.exp(-tt*14)
    tail = lp(noise(sec), 700)*np.exp(-tt*5)*0.3
    save("SFX_Rifle", 0.7*crack + body + 1.5*boom + tail, 0.9)

rifle()
print("ok")
