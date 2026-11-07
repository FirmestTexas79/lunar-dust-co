# Zvuky Bellwethera, vlastní syntéza (numpy + scipy), žádné cizí nahrávky. Výstup WAV 48 kHz mono do složky z argumentu
# (výchozí ./audio_bell), import do Unrealu: LUNAR_AUDIO=<složka> Tools/import_audio.py.
#   SFX_Bell          hluboký kovový zvon, jako by šel přes vysílačku (pásmová propust, zkreslení, praskání, šum)
#   SFX_BellNear      stejný zvon zblízka a čistě: hlubší, s dozvukem (skutečná poloha entity)
#   SFX_Bell_Sting    dotyk: nesouzvučný shluk zvonů, šumový náraz a padající skřek
#   SFX_Radio_Static  krátký výbuch šumu vysílačky (rámuje přehrávání tvých vlastních zvuků)
#   SFX_PowerDown     nouzová páka: proud padá (klesající bzučení, cvaknutí relé)
#   SFX_PowerUp       páka zpět: proud naskočí
#   SFX_Void_Loop     skrytý konec: nízké dunění s rázy a šeptavým šumem, bezešvá smyčka
#   SFX_Catch_Grab    chycení: tupý podzvukový úder, mokré prasknutí a obrácený (nasávaný) shluk zvonů, pod tím nádech chóru
#   SFX_Catch_Devour  pojídání: rostoucí dunění s rázy, mokré trhání, klesající „hrdlo“ (formanty), šepot, na konci utne
import os, sys
import numpy as np
from scipy.signal import butter, sosfilt
from scipy.io import wavfile

SR = 48000
OUT = sys.argv[1] if len(sys.argv) > 1 else "audio_bell"
os.makedirs(OUT, exist_ok=True)
rng = np.random.default_rng(23)
PARTIALS = [(0.5, 0.9, 7.0), (1.0, 1.0, 5.0), (1.19, 0.55, 3.2), (1.5, 0.5, 2.6), (2.0, 0.6, 2.2), (2.51, 0.32, 1.6), (2.66, 0.3, 1.5),
            (3.01, 0.25, 1.2), (4.16, 0.18, 0.8), (5.43, 0.12, 0.55), (6.8, 0.07, 0.35)]   # poměr, hlasitost, dozvuk [s] (mollová tercie 1,19 = temný zvon)


def t_(sec): return np.arange(int(SR * sec)) / SR


def bell(f0, sec, detune=0.0015, bright=1.0):
    t = t_(sec); s = np.zeros_like(t)
    for r, a, d in PARTIALS:
        for dt in (-detune, detune):                                    # dva lehce rozladěné hlasy = kovové rázy
            f = f0 * r * (1 + dt)
            s += a * (bright if r > 2 else 1.0) * np.exp(-t / d) * np.sin(2 * np.pi * f * t + rng.uniform(0, 6.28))
    strike = rng.standard_normal(len(t)) * np.exp(-t / 0.012) * 0.6   # úder srdce zvonu
    s += sosfilt(butter(2, [400, 4000], "bandpass", fs=SR, output="sos"), strike)
    return s * np.minimum(1, t / 0.004)


def band(x, lo, hi, order=4): return sosfilt(butter(order, [lo, hi], "bandpass", fs=SR, output="sos"), x)
def low(x, f, order=4): return sosfilt(butter(order, f, "lowpass", fs=SR, output="sos"), x)


def reverb(x, sec=2.5, wet=0.35):
    """Levný dozvuk: čtyři zpožďovací linky se zpětnou vazbou (Schroeder)."""
    out = x.copy(); y = np.concatenate([x, np.zeros(int(SR * sec))])
    acc = np.zeros_like(y)
    for d_ms, g in ((29.7, 0.77), (37.1, 0.75), (41.1, 0.73), (43.7, 0.71)):
        d = int(SR * d_ms / 1000); b = np.zeros_like(y)
        for i in range(0, len(y), d):                                   # zpětná vazba po blocích (rychlé)
            seg = y[i:i + d] + (b[i - d:i - d + len(y[i:i + d])] * g if i >= d else 0)
            b[i:i + len(seg)] = seg
        acc += b
    acc = low(acc, 3500) * 0.25
    return np.concatenate([out, np.zeros(int(SR * sec))]) * (1 - wet) + acc * wet


def radio(x, amount=1.0):
    """Vysílačka: pásmová propust, tvrdé zkreslení, praskání, šum, kolísání hlasitosti."""
    y = band(x, 320, 2900)
    y = np.tanh(y * 3.5) / np.tanh(3.5)
    n = len(y); t = np.arange(n) / SR
    y *= 0.8 + 0.2 * np.sin(2 * np.pi * 0.7 * t + 1.3) * np.sin(2 * np.pi * 3.1 * t)
    hiss = band(rng.standard_normal(n), 800, 6000) * 0.08
    crack = np.zeros(n); idx = rng.integers(0, n, int(n / SR * 22)); crack[idx] = rng.uniform(-1, 1, len(idx))
    crack = band(crack, 1000, 7000, 2) * 2.5
    drop = np.ones(n)
    for _ in range(int(n / SR * 1.5)):                                  # krátké výpadky signálu
        a = rng.integers(0, n - 2000); drop[a:a + rng.integers(400, 2500)] = rng.uniform(0.05, 0.4)
    return (y * drop + (hiss + crack) * amount)


def norm(x, peak=0.89): return x / (np.max(np.abs(x)) + 1e-9) * peak


def fade(x, fin=0.005, fout=0.3):
    n = len(x); a = np.ones(n)
    i, o = int(SR * fin), int(SR * fout)
    a[:i] = np.linspace(0, 1, i); a[n - o:] = np.linspace(1, 0, o)
    return x * a


def save(name, x):
    wavfile.write(os.path.join(OUT, name + ".wav"), SR, (np.clip(x, -1, 1) * 32767).astype(np.int16))
    print("AUDIO_OK", name, round(len(x) / SR, 2), "s")


save("SFX_Bell", fade(norm(radio(reverb(bell(98.0, 5.5), 1.2, 0.25)[:int(SR * 6.2)], 0.45))))
near = bell(73.4, 7.0, 0.0022, 0.8) + 0.5 * low(rng.standard_normal(int(SR * 7.0)), 60) * np.exp(-t_(7.0) / 1.5)  # podzvuk
save("SFX_BellNear", fade(norm(reverb(near, 3.0, 0.4)), fout=1.0))
st = sum(bell(f, 2.6, 0.004, 1.4) * a for f, a in ((92.0, 1.0), (97.5, 0.9), (138.6, 0.7), (196.0, 0.5), (277.0, 0.4)))  # nesouzvuk
tt = t_(2.6); sweep = np.sin(2 * np.pi * np.cumsum(1800 * np.exp(-tt * 1.6) + 120) / SR + 3 * np.sin(2 * np.pi * 37 * tt))
st += 0.7 * sweep * np.exp(-tt / 0.9) + band(rng.standard_normal(len(tt)), 200, 6000) * np.exp(-tt / 0.08) * 2.0
save("SFX_Bell_Sting", fade(norm(np.tanh(st * 1.5)), fout=0.4))
save("SFX_Radio_Static", fade(norm(radio(np.zeros(int(SR * 1.3)), 1.4)), 0.01, 0.15))
tt = t_(2.4); hum = np.sin(2 * np.pi * np.cumsum(np.interp(tt, [0, 2.4], [120, 28])) / SR)
hum = (hum + 0.4 * np.sign(hum)) * np.exp(-tt / 1.1)
klik = np.zeros(len(tt)); klik[[0, int(SR * 0.05), int(SR * 0.9)]] = 1; klik = band(klik, 300, 5000, 2) * 30
save("SFX_PowerDown", fade(norm(low(hum, 900) + klik)))
tt = t_(1.6); hum = np.sin(2 * np.pi * np.cumsum(np.interp(tt, [0, 1.6], [30, 120])) / SR) * np.minimum(1, tt / 0.8)
klik = np.zeros(len(tt)); klik[int(SR * 0.02)] = 1; klik = band(klik, 300, 5000, 2) * 30
save("SFX_PowerUp", fade(norm(low(hum + 0.3 * np.sign(hum) * np.minimum(1, tt / 0.8), 900) + klik)))
L = 8.0; tt = t_(L)                                                     # smyčka: celé periody, ať navazuje
drone = sum(a * np.sin(2 * np.pi * f * tt) for f, a in ((41.25, 1.0), (41.875, 0.8), (55.0, 0.5), (61.875, 0.35), (82.5, 0.25)))
wh = band(rng.standard_normal(len(tt)), 1800, 5200) * (0.5 + 0.5 * np.sin(2 * np.pi * tt / L * 3)) * 0.05
x = drone + wh
x = x * 0.7 + np.roll(x, len(x) // 2) * 0.3                             # navázání konce na začátek
save("SFX_Void_Loop", norm(x, 0.7))

# ---------- chycení a pojídání ----------
L = 3.2; tt = t_(L)
thump = np.sin(2 * np.pi * np.cumsum(np.interp(tt, [0, 0.4, L], [70, 32, 28])) / SR) * np.exp(-tt / 0.5) * 1.4
crack = band(rng.standard_normal(len(tt)), 900, 7000) * np.exp(-tt / 0.03) * 1.2
cl = sum(bell(f, L, 0.006, 1.2) * a for f, a in ((61.0, 1.0), (64.7, 0.8), (91.5, 0.6), (130.0, 0.4)))[::-1] * 0.5   # obrácené zvony: nasávají se k úderu
cl = np.concatenate([cl[int(SR * 1.2):], np.zeros(int(SR * 1.2))])
choir = sum(np.sin(2 * np.pi * f * (1 + 0.004 * np.sin(2 * np.pi * (0.3 + k * 0.17) * tt)) * tt) for k, f in enumerate((110.0, 116.5, 164.8, 174.6)))
choir = band(choir + 0.3 * np.sign(choir), 150, 1800) * np.minimum(1, tt / 1.5) * 0.12
save("SFX_Catch_Grab", fade(norm(np.tanh((thump + crack + cl + choir) * 1.3)), fout=0.8))
L = 6.0; tt = t_(L); grow = np.minimum(1, tt / 4.5) ** 1.5
drone = sum(a * np.sin(2 * np.pi * f * tt) for f, a in ((36.0, 1.0), (37.3, 0.9), (54.0, 0.5), (72.6, 0.35))) * (0.3 + 0.7 * grow)
env = np.zeros(len(tt)); i = 0                                           # mokré trhání: krátké šumové záškuby, čím dál hustší
while i < len(tt):
    n = int(SR * rng.uniform(0.02, 0.09)); env[i:i + n] = rng.uniform(0.3, 1.0) * np.hanning(len(env[i:i + n]))
    i += int(n + SR * rng.uniform(0.02, 0.25) * (1.2 - grow[min(i, len(tt) - 1)]))
tear = band(rng.standard_normal(len(tt)), 250, 2600) * env * (0.25 + 0.9 * grow)
throat = rng.standard_normal(len(tt)) * 0.7 + np.sign(np.sin(2 * np.pi * np.cumsum(np.interp(tt, [0, L], [62, 31])) / SR))
throat = band(throat, 220, 720, 2) * (0.2 + 0.6 * grow)                # hrdlo
whisper = band(rng.standard_normal(len(tt)), 2500, 7000) * (0.5 + 0.5 * np.sin(2 * np.pi * 5.3 * tt)) * 0.06 * (1 + grow)
x = np.tanh((drone + tear + throat * 0.5 + whisper) * 1.6)
x[int(SR * (L - 0.12)):] *= np.linspace(1, 0, len(x) - int(SR * (L - 0.12)))  # na konci utne
save("SFX_Catch_Devour", norm(reverb(x, 1.5, 0.3)[:int(SR * (L + 0.8))]))
