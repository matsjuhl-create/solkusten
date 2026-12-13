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


# Motor: grundton 40 Hz (tomgång) med övertoner och lite skrammel. Spelet höjer tonhöjden med farten.
def engine():
    sec = 1.0
    tt = t(sec)
    f = 40.0  # 40 hela svängningar på en sekund -> sömlös loop
    x = np.zeros_like(tt)
    for k, a in [(1, 1.0), (2, 0.6), (3, 0.45), (4, 0.3), (6, 0.18), (8, 0.1)]:
        x += a * np.sin(2 * np.pi * f * k * tt + k * 0.7)
    puls = 0.5 + 0.5 * np.sign(np.sin(2 * np.pi * f * 2 * tt))   # cylindertändningar
    x = x * (0.7 + 0.3 * puls)
    rough = lp(noise(sec), 900) * (0.6 + 0.4 * puls)
    x = lp(x + rough * 0.5, 2200)
    save("SFX_Engine", loop_fade(np.concatenate([x, x]), 0.05)[: int(SR * 1.0)], 0.8)


def horn():
    tt = t(0.7)
    x = np.sign(np.sin(2 * np.pi * 415 * tt)) + np.sign(np.sin(2 * np.pi * 523 * tt))
    x = lp(x, 3500)
    e = np.minimum(tt / 0.02, 1) * np.minimum((0.7 - tt) / 0.05, 1)
    save("SFX_Horn", x * e)


def siren():
    sec = 3.0
    tt = t(sec)
    f = 950 + 380 * np.sin(2 * np.pi * tt / sec - np.pi / 2)
    ph = 2 * np.pi * np.cumsum(f) / SR
    x = np.sin(ph) + 0.35 * np.sin(2 * ph) + 0.15 * np.sign(np.sin(ph))
    save("SFX_Siren", lp(x, 5000), 0.75)


def alarm():
    sec = 1.0
    tt = t(sec)
    x = np.zeros_like(tt)
    for k in range(25):  # klocka som slås 25 ggr/s
        s = int(k * SR / 25)
        n = len(tt) - s
        tk = np.arange(n) / SR
        x[s:] += np.exp(-tk * 60) * (np.sin(2 * np.pi * 2800 * tk) + 0.5 * np.sin(2 * np.pi * 4200 * tk))
    save("SFX_Alarm", x, 0.7)


def crash():
    sec = 1.4
    tt = t(sec)
    x = lp(noise(sec), 6000) * np.exp(-tt * 5)
    thump = np.sin(2 * np.pi * 55 * tt) * np.exp(-tt * 9)
    metal = sum(np.sin(2 * np.pi * f * tt) * np.exp(-tt * d) for f, d in [(610, 4), (1270, 6), (1990, 7), (3170, 9)])
    glass = hp(noise(sec), 4000) * np.exp(-((tt - 0.12) ** 2) / 0.004) * 0.8
    save("SFX_Crash", x + 1.4 * thump + 0.35 * metal + glass)


def gunshot():
    sec = 0.9
    tt = t(sec)
    x = lp(noise(sec), 7000) * np.exp(-tt * 28)
    boom = np.sin(2 * np.pi * (90 * np.exp(-tt * 8) + 40) * tt) * np.exp(-tt * 12)
    tail = lp(noise(sec), 1200) * np.exp(-tt * 4) * 0.25
    save("SFX_Shot", x + 1.5 * boom + tail)


def footsteps():
    for i in range(4):
        sec = 0.18
        tt = t(sec)
        heel = lp(noise(sec), 2500 + i * 300) * np.exp(-tt * 70)
        thud = np.sin(2 * np.pi * (90 + i * 8) * tt) * np.exp(-tt * 45)
        scuff = bp(noise(sec), 2000, 6000) * np.exp(-((tt - 0.05) ** 2) / 0.0006) * 0.2
        save(f"SFX_Step{i + 1}", heel + 0.8 * thud + scuff, 0.6)


def doors():
    tt = t(0.5)
    click = hp(noise(0.5), 2500) * np.exp(-tt * 90)
    open_ = click + 0.3 * np.sin(2 * np.pi * 180 * tt) * np.exp(-tt * 20)
    save("SFX_DoorOpen", open_, 0.6)
    slam = lp(noise(0.5), 1500) * np.exp(-tt * 25) + 1.2 * np.sin(2 * np.pi * 70 * tt) * np.exp(-tt * 18)
    save("SFX_DoorClose", slam + click * 0.5, 0.8)


def cash():
    tt = t(1.0)
    bell = sum(np.sin(2 * np.pi * f * tt) * np.exp(-tt * 3) for f in (1568, 2093, 3136))
    drawer = lp(noise(1.0), 3000) * np.exp(-((tt - 0.08) ** 2) / 0.0008)
    save("SFX_Cash", bell * (tt > 0.15) + drawer, 0.7)


def phone():
    tt = t(0.6)
    x = np.zeros_like(tt)
    for s, f in [(0.0, 1318), (0.15, 1760)]:
        m = (tt >= s)
        tk = tt - s
        x += m * np.sin(2 * np.pi * f * tk) * np.exp(-np.maximum(tk, 0) * 8)
    save("SFX_Phone", x, 0.6)


def skid():
    sec = 1.0
    tt = t(sec)
    f = 1300 + 120 * np.sin(2 * np.pi * 7 * tt)
    ph = 2 * np.pi * np.cumsum(f) / SR
    x = np.sin(ph) * (0.6 + 0.4 * lp(noise(sec), 30) * 3) + 0.5 * bp(noise(sec), 900, 3000)
    save("SFX_Skid", loop_fade(np.concatenate([x, x]), 0.1)[:SR], 0.6)


def ambience():
    """Stadsljud: avlägsen trafik, vind, ibland en tuta långt bort och fåglar. 20 s loop."""
    sec = 21.0
    tt = t(sec)
    traffic = lp(noise(sec), 250) * (0.8 + 0.2 * np.sin(2 * np.pi * tt / 7))
    traffic += 0.4 * lp(noise(sec), 700) * (0.5 + 0.5 * np.sin(2 * np.pi * tt / 4.3) ** 2)
    wind = bp(noise(sec), 300, 1200) * 0.15 * (0.6 + 0.4 * np.sin(2 * np.pi * tt / 11))
    x = traffic + wind
    for s in (3.2, 12.7):  # avlägsna tutor
        tk = tt - s
        m = (tk > 0) & (tk < 0.4)
        x += m * 0.08 * lp(np.sign(np.sin(2 * np.pi * 440 * tk)), 1500)
    for s in (1.5, 6.1, 9.4, 15.8, 18.2):  # fågelkvitter
        for j in range(3):
            tk = tt - s - j * 0.12
            m = (tk > 0) & (tk < 0.08)
            x += m * 0.06 * np.sin(2 * np.pi * (3200 + 1500 * tk / 0.08) * tk)
    save("SFX_City", loop_fade(x, 1.0), 0.5)


def waves():
    sec = 13.0
    tt = t(sec)
    surge = (0.5 + 0.5 * np.sin(2 * np.pi * tt / 6.5 - 1.2)) ** 2
    x = lp(noise(sec), 1800) * surge + 0.3 * hp(noise(sec), 3000) * surge ** 3
    save("SFX_Waves", loop_fade(x, 1.0), 0.5)


for fn in (engine, horn, siren, alarm, crash, gunshot, footsteps, doors, cash, phone, skid, ambience, waves):
    fn()
print(sorted(os.listdir(OUT)))
