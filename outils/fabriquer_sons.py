# Fabrique les sons et la texture de fumée du mod (créations originales, libres de droits).
import sys, numpy as np, wave
from scipy.signal import butter, lfilter
from PIL import Image
R = 44100
rng = np.random.default_rng(1234)
def t(d): return np.arange(int(R * d)) / R
def filtre(x, f, kind):
    b, a = butter(2, f / (R / 2), kind); return lfilter(b, a, x)
def bande(x, lo, hi):
    b, a = butter(2, [lo / (R / 2), hi / (R / 2)], 'band'); return lfilter(b, a, x)
def ecrire(nom, x):
    x = x / (np.max(np.abs(x)) + 1e-9) * 0.9
    fade = int(0.02 * R); x[-fade:] *= np.linspace(1, 0, fade)
    with wave.open(nom, 'wb') as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(R)
        w.writeframes((x * 32767).astype(np.int16).tobytes())

def moteur_casse():
    d = 1.8; tt = t(d); x = np.zeros_like(tt)
    # détonation : bruit très court + choc grave
    bang = rng.normal(size=tt.size) * np.exp(-tt / 0.045)
    x += filtre(bang, 3500, 'low') * 1.0
    x += np.sin(2 * np.pi * 55 * tt) * np.exp(-tt / 0.18) * 0.9
    # ferraille : petits chocs métalliques qui s'espacent
    for k in range(22):
        t0 = 0.08 + (k / 22) ** 1.6 * 1.4 + rng.uniform(-0.02, 0.02)
        i0 = int(t0 * R); n = int(0.09 * R)
        if i0 + n >= x.size: break
        tc = np.arange(n) / R
        f = rng.uniform(900, 2600)
        clank = (np.sin(2 * np.pi * f * tc) + 0.5 * np.sin(2 * np.pi * f * 1.73 * tc)) * np.exp(-tc / 0.018)
        x[i0:i0 + n] += clank * 0.35 * (1 - k / 26)
    # moteur qui s'étouffe : grondement qui ralentit
    f = 70 * np.exp(-tt / 0.6) + 18
    ph = 2 * np.cumsum(np.pi * f / R)
    x += np.sign(np.sin(ph)) * np.exp(-tt / 0.5) * 0.15
    return filtre(x, 30, 'high')

def crevaison():
    d = 1.3; tt = t(d)
    pop = rng.normal(size=tt.size) * np.exp(-tt / 0.008)
    hiss = rng.normal(size=tt.size)
    hiss = filtre(hiss, 2500, 'high') * (1 - np.exp(-tt / 0.01)) * np.exp(-tt / 0.45)
    hiss *= 1 + 0.25 * np.sin(2 * np.pi * 23 * tt)   # le pneu qui « flotte »
    return filtre(pop, 5000, 'low') * 0.9 + hiss * 0.7

def freins_chauds():
    d = 1.0; tt = t(d)
    env = np.minimum(1, tt / 0.08) * np.exp(-tt / 0.45)
    grince = bande(rng.normal(size=tt.size), 2600, 3300) * 3
    grince += np.sin(2 * np.pi * 2900 * tt + 2 * np.sin(2 * np.pi * 7 * tt)) * 0.25
    gresille = filtre(rng.normal(size=tt.size), 4000, 'high') * 0.25
    return (grince + gresille) * env

def alerte():
    # deux bips aigus, comme un voyant de tableau de bord (1.3)
    tt = t(0.5); x = np.zeros_like(tt)
    for t0 in (0.0, 0.22):
        i0 = int(t0 * R); n = int(0.16 * R); tc = np.arange(n) / R
        env = np.minimum(1, tc / 0.005) * np.minimum(1, (0.16 - tc) / 0.02)
        x[i0:i0 + n] += (np.sin(2 * np.pi * 1760 * tc) + 0.3 * np.sin(2 * np.pi * 3520 * tc)) * env
    return x

def embrayage():
    # embrayage qui patine et sent le brûlé : frottement grave et rugueux (1.3)
    d = 1.1; tt = t(d)
    env = np.minimum(1, tt / 0.1) * np.exp(-tt / 0.55)
    frott = bande(rng.normal(size=tt.size), 180, 900) * 2.5
    frott *= 1 + 0.6 * np.sign(np.sin(2 * np.pi * 31 * tt))
    return frott * env

def fumee(nom, taille=128):
    y, x = np.mgrid[0:taille, 0:taille] / (taille - 1) * 2 - 1
    r = np.sqrt(x ** 2 + y ** 2)
    # nuage doux et irrégulier
    bruit = np.zeros((taille, taille))
    for s, a in [(4, 0.5), (8, 0.3), (16, 0.2)]:
        g = rng.random((s, s))
        bruit += a * np.array(Image.fromarray((g * 255).astype(np.uint8)).resize((taille, taille), Image.BICUBIC)) / 255
    alpha = np.clip(1 - r, 0, 1) ** 1.6 * (0.55 + 0.45 * bruit)
    img = np.zeros((taille, taille, 4), np.uint8)
    img[..., :3] = 255; img[..., 3] = (np.clip(alpha, 0, 1) * 255).astype(np.uint8)
    Image.fromarray(img, 'RGBA').save(nom)

def echappement():
    # pot cabossé ou fendu : pétarades au lâcher de gaz et petit cliquetis de tôle (3.2)
    d = 0.9; tt = t(d); x = np.zeros_like(tt)
    for k in range(5):
        t0 = 0.02 + k * rng.uniform(0.09, 0.16)
        i0 = int(t0 * R); n = int(0.07 * R)
        if i0 + n >= x.size: break
        tc = np.arange(n) / R
        pop = rng.normal(size=n) * np.exp(-tc / 0.012)
        x[i0:i0 + n] += bande(pop, 120, 2200) * rng.uniform(0.6, 1.0) + np.sin(2 * np.pi * 85 * tc) * np.exp(-tc / 0.03) * 0.5
        m = int(0.03 * R)
        if i0 + n + m < x.size:
            tm = np.arange(m) / R
            x[i0 + n:i0 + n + m] += np.sin(2 * np.pi * rng.uniform(1800, 2600) * tm) * np.exp(-tm / 0.006) * 0.12
    return filtre(x, 40, 'high')

def pot_perce():
    # pot crevé : bruit rauque et saturé à l'accélération (3.3.1)
    d = 1.1; tt = t(d)
    f0 = 95 + 25 * tt / d
    x = np.sign(np.sin(2 * np.pi * np.cumsum(f0) / R)) * 0.35
    x += bande(rng.normal(size=tt.size), 200, 3500) * 0.9
    x *= 0.6 + 0.4 * np.abs(np.sin(2 * np.pi * 11 * tt))
    env = np.minimum(1.0, tt / 0.05) * np.minimum(1.0, (d - tt) / 0.25)
    return filtre(x * env, 60, 'high')

dossier = sys.argv[1]
import os
os.makedirs(dossier + '/sounds', exist_ok=True); os.makedirs(dossier + '/icons', exist_ok=True)
ecrire(dossier + '/sounds/moteur_casse.wav', moteur_casse())
ecrire(dossier + '/sounds/crevaison.wav', crevaison())
ecrire(dossier + '/sounds/freins_chauds.wav', freins_chauds())
ecrire(dossier + '/sounds/alerte.wav', alerte())
ecrire(dossier + '/sounds/embrayage.wav', embrayage())
fumee(dossier + '/icons/smoke.tga')
ecrire(dossier + '/sounds/echappement.wav', echappement())
ecrire(dossier + '/sounds/pot_perce.wav', pot_perce())
print('ok')
