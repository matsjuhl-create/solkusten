"""Solkusten – egen lugn hiphop-beat (88 BPM, F-moll). Allt syntetiserat."""
import numpy as np
from scipy.io import wavfile
from scipy.signal import butter, sosfilt
import os

SR = 44100
import sys
BPM = float(sys.argv[1]) if len(sys.argv) > 1 else 88
BEAT = 60 / BPM
BAR = 4 * BEAT
rng = np.random.default_rng(int(sys.argv[3]) if len(sys.argv) > 3 else 3)
OUT = os.path.join(os.path.dirname(__file__), "out")


def lp(x, f):
    return sosfilt(butter(2, f, "low", fs=SR, output="sos"), x)


def hp(x, f):
    return sosfilt(butter(2, f, "high", fs=SR, output="sos"), x)


def midi(n):
    return 440.0 * 2 ** ((n - 69) / 12)


# Sektioner: (namn, takter)
SECTIONS = [("intro", 4), ("A", 16), ("break", 4), ("A2", 16), ("outro", 4)]
NBARS = sum(b for _, b in SECTIONS)
N = int((NBARS * BAR + 3) * SR)
L = np.zeros(N)
R = np.zeros(N)


def add(sig, start, pan=0.0, gain=1.0):
    s = int(start * SR)
    e = min(N, s + len(sig))
    if e <= s:
        return
    sig = sig[: e - s] * gain
    L[s:e] += sig * np.sqrt(0.5 * (1 - pan))
    R[s:e] += sig * np.sqrt(0.5 * (1 + pan))


def section_at(bar):
    b = 0
    for name, n in SECTIONS:
        if bar < b + n:
            return name, bar - b
        b += n
    return "end", 0


# ---------- instrument
def kick():
    tt = np.arange(int(0.5 * SR)) / SR
    f = 50 + 90 * np.exp(-tt * 30)
    ph = 2 * np.pi * np.cumsum(f) / SR
    return np.sin(ph) * np.exp(-tt * 6) + 0.3 * lp(rng.uniform(-1, 1, len(tt)), 3000) * np.exp(-tt * 120)


def snare():
    tt = np.arange(int(0.35 * SR)) / SR
    body = np.sin(2 * np.pi * 185 * tt) * np.exp(-tt * 25)
    sn = hp(lp(rng.uniform(-1, 1, len(tt)), 7000), 1200) * np.exp(-tt * 14)
    return 0.6 * body + sn


def hat(open_=False):
    d = 0.25 if open_ else 0.05
    tt = np.arange(int(d * 2 * SR)) / SR
    return hp(rng.uniform(-1, 1, len(tt)), 7000) * np.exp(-tt / (d / 3))


def rhodes(note, dur):
    """Elpiano-liknande FM-ton."""
    tt = np.arange(int((dur + 0.6) * SR)) / SR
    f = midi(note)
    mod = np.sin(2 * np.pi * f * tt) * 1.4 * np.exp(-tt * 3)
    x = np.sin(2 * np.pi * f * tt + mod) * np.exp(-tt * 1.1)
    x += 0.15 * np.sin(2 * np.pi * 2 * f * tt) * np.exp(-tt * 4)
    rel = np.clip((dur + 0.6 - tt) / 0.6, 0, 1)
    trem = 1 + 0.12 * np.sin(2 * np.pi * 4.5 * tt)
    return x * rel * trem


def bass(note, dur):
    tt = np.arange(int(dur * SR)) / SR
    f = midi(note)
    x = np.sin(2 * np.pi * f * tt) + 0.25 * np.sin(2 * np.pi * 2 * f * tt)
    e = np.minimum(tt / 0.01, 1) * np.clip((dur - tt) / 0.05, 0, 1) * (0.75 + 0.25 * np.exp(-tt * 4))
    return lp(x * e, 600)


def lead(note, dur):
    tt = np.arange(int((dur + 0.3) * SR)) / SR
    f = midi(note) * (1 + 0.004 * np.sin(2 * np.pi * 5.5 * tt) * np.minimum(tt / 0.3, 1))
    ph = 2 * np.pi * np.cumsum(f) / SR
    x = np.sin(ph) + 0.3 * np.sin(2 * ph) + 0.1 * np.sin(3 * ph)
    e = np.minimum(tt / 0.03, 1) * np.clip((dur + 0.3 - tt) / 0.3, 0, 1)
    return lp(x * e, 3000)


# Ackord (Fm9, Dbmaj7, Bbm9, C7b9) – en takt var
CHORD_SETS = {
    "f": [(41, [56, 60, 63, 67]), (37, [53, 56, 60, 65]), (46, [53, 56, 61, 65]), (36, [52, 55, 58, 61])],
    "a": [(45, [60, 64, 67, 71]), (41, [57, 60, 64, 67]), (43, [55, 59, 62, 66]), (40, [56, 59, 62, 64])],
    "d": [(38, [53, 57, 60, 64]), (43, [53, 55, 59, 62]), (36, [52, 55, 59, 62]), (45, [52, 55, 57, 61])],
}
CHORDS = CHORD_SETS[sys.argv[4] if len(sys.argv) > 4 else "f"]
# Melodi för A2 (F-moll pentatonik), (takt-offset i slag, ton, längd i slag)
MELODY = [(0, 72, 1.5), (1.5, 75, 0.5), (2, 77, 1), (3, 75, 1),
          (4, 72, 2), (6, 70, 1), (7, 68, 1),
          (8, 70, 1.5), (9.5, 72, 0.5), (10, 75, 2),
          (12, 72, 1), (13, 70, 1), (14, 67, 2)]

K, S = kick(), snare()
HC, HO = hat(False), hat(True)
SWING = 0.06 * BEAT  # lite släpig känsla

for bar in range(NBARS):
    name, local = section_at(bar)
    t0 = bar * BAR
    root, chord = CHORDS[bar % 4]

    # Elpiano – ackord, spelat lite efter slaget
    keys_gain = 0.35 if name != "break" else 0.25
    for i, n in enumerate(chord):
        add(rhodes(n, BAR * 0.95), t0 + 0.012 * i, pan=-0.3 + 0.2 * i, gain=keys_gain)
    if bar % 2 == 1:
        for i, n in enumerate(chord[1:]):
            add(rhodes(n + 12, BEAT * 0.4), t0 + 2.5 * BEAT + 0.01 * i, pan=0.4, gain=0.12)

    drums = name in ("A", "A2") or (name == "outro" and local < 2)
    if drums:
        # Kick: boom-bap-mönster
        for b in (0, 1.75, 2.5) if bar % 2 == 0 else (0, 2.25, 2.75):
            add(K, t0 + b * BEAT, gain=0.9)
        for b in (1, 3):
            add(S, t0 + b * BEAT, pan=0.05, gain=0.55)
        for i in range(8):
            sw = SWING if i % 2 == 1 else 0
            open_ = (i == 7 and bar % 4 == 3)
            add(HO if open_ else HC, t0 + i * BEAT / 2 + sw, pan=0.35, gain=0.18 if i % 2 else 0.24)
        # Bas
        pattern = [(0, 1.5, 0), (1.75, 0.5, 0), (2.5, 1.0, 7 if bar % 2 else 0), (3.5, 0.5, 12)]
        for b, d, iv in pattern:
            add(bass(root + iv - 12 + 12, d * BEAT), t0 + b * BEAT, gain=0.55)
    elif name == "break":
        add(bass(root, BAR * 0.9), t0, gain=0.4)
        for i in range(4):
            add(HC, t0 + i * BEAT, pan=0.35, gain=0.12)

    if name == "A2":
        phrase = local % 4
        for (o, n, d) in MELODY:
            if int(o // 4) == phrase:
                add(lead(n, d * BEAT * 0.9), t0 + (o % 4) * BEAT, pan=-0.15, gain=0.2)

# Vinylknaster
crack = np.zeros(N)
idx = rng.integers(0, N, size=int(NBARS * BAR * 18))
crack[idx] = rng.uniform(-1, 1, len(idx))
crack = hp(crack, 2000) * 0.25 + lp(rng.uniform(-1, 1, N), 400) * 0.01
L += crack
R += crack

# Mjuk mastring
mix = np.stack([L, R], axis=1)
mix = lp(mix.T, 14000).T
mix = np.tanh(mix / (np.max(np.abs(mix)) * 0.6)) * 0.85
fade = int(2.5 * SR)
mix[-fade:] *= np.linspace(1, 0, fade)[:, None]
mix[: int(0.05 * SR)] *= np.linspace(0, 1, int(0.05 * SR))[:, None]
wavfile.write(os.path.join(OUT, (sys.argv[2] if len(sys.argv) > 2 else "MUS_Palmviken") + ".wav"), SR, (mix * 32767).astype(np.int16))
print("längd", round(N / SR, 1), "s")
