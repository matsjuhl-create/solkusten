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



def punch():
    tt = t(0.35)
    thud = np.sin(2*np.pi*(70+60*np.exp(-tt*40))*tt)*np.exp(-tt*22)
    slap = lp(noise(0.35), 3500)*np.exp(-tt*60)
    save("SFX_Punch", 1.3*thud + 0.6*slap, 0.8)

def whoosh():
    tt = t(0.3)
    x = bp(noise(0.3), 400, 2500) * np.sin(np.pi*tt/0.3)**2
    save("SFX_Whoosh", x, 0.5)

def smg():
    sec = 0.35
    tt = t(sec)
    x = lp(noise(sec), 6000)*np.exp(-tt*45)
    boom = np.sin(2*np.pi*(120*np.exp(-tt*10)+60)*tt)*np.exp(-tt*25)
    save("SFX_SMG", x + 1.2*boom, 0.85)

def shotgun():
    sec = 1.4
    tt = t(sec)
    x = lp(noise(sec), 5000)*np.exp(-tt*16)
    boom = np.sin(2*np.pi*(70*np.exp(-tt*6)+35)*tt)*np.exp(-tt*7)
    tail = lp(noise(sec), 900)*np.exp(-tt*3)*0.35
    pump = (tt > 0.65)*hp(noise(sec), 2000)*np.exp(-np.maximum(tt-0.65, 0)*60)*0.4 + (tt > 0.85)*hp(noise(sec), 1800)*np.exp(-np.maximum(tt-0.85, 0)*60)*0.4
    save("SFX_Shotgun", x + 1.8*boom + tail + pump, 0.95)

def radio_switch():
    tt = t(0.25)
    x = bp(noise(0.25), 1500, 6000)*0.6 + np.sin(2*np.pi*900*tt)*0.2
    save("SFX_Radio", x*np.exp(-tt*8), 0.5)

for fn in (punch, whoosh, smg, shotgun, radio_switch):
    fn()
print("ok")
