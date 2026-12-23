# Aperçu des fantômes : MXB_DUMP_FANTOMES=f.txt build-tests/test_alpha3 ; python3 fantomes_apercu.py f.txt fond.png sortie.png
import sys, os, numpy as np
from PIL import Image, ImageDraw, ImageFont
src, fond, out = sys.argv[1:4]
W, H = 1920, 1080
ICONS = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'data', 'mxb_engine_damage_data', 'icons') + os.sep
SPR = {5: 'smoke.tga', 20: 'rider-ghost.tga'}
base = Image.open(fond).convert('RGBA').resize((W, H))
def col(v):
    v = int(v, 16); return ((v & 255), (v >> 8) & 255, (v >> 16) & 255, (v >> 24) & 255)
F = '/usr/share/fonts/truetype/dejavu/DejaVuSansMono-Bold.ttf'
for line in open(src, encoding='latin-1'):
    p = line.rstrip('\n').split(' ')
    if p[0] == 'Q':
        pts = [(float(p[1 + 2 * k]) * W, float(p[2 + 2 * k]) * H) for k in range(4)]
        spr = int(p[9]); c = col(p[10])
        if spr in SPR:
            im = Image.open(ICONS + SPR[spr]).convert('RGBA')
            a = np.array(im).astype(np.float32)
            a[:, :, :3] *= np.array(c[:3], np.float32) / 255.0; a[:, :, 3] *= c[3] / 255.0
            im = Image.fromarray(a.clip(0, 255).astype(np.uint8))
            # coins : haut-gauche, bas-gauche, bas-droit, haut-droit -> transformation affine
            (x0, y0), (x1, y1), (x2, y2) = pts[0], pts[1], pts[2]
            w, h = im.size
            M = np.array([[x2 - x1, x0 - x1, x1], [y2 - y1, y0 - y1, y1]])  # u (0..1 vers la droite), v (1 = haut)
            minx, maxx = int(min(q[0] for q in pts)) - 1, int(max(q[0] for q in pts)) + 2
            miny, maxy = int(min(q[1] for q in pts)) - 1, int(max(q[1] for q in pts)) + 2
            A = np.array([[x2 - x1, x0 - x1], [y2 - y1, y0 - y1]]); Ai = np.linalg.inv(A)
            # écran -> (u, v) ; image : x = u*w, y = (1-v)*h
            T = np.array([[Ai[0, 0] * w, Ai[0, 1] * w, -(Ai[0, 0] * x1 + Ai[0, 1] * y1) * w],
                          [-Ai[1, 0] * h, -Ai[1, 1] * h, h + (Ai[1, 0] * x1 + Ai[1, 1] * y1) * h]])
            Tm = T.copy(); Tm[0, 2] += T[0, 0] * minx + T[0, 1] * miny; Tm[1, 2] += T[1, 0] * minx + T[1, 1] * miny
            part = im.transform((maxx - minx, maxy - miny), Image.AFFINE, tuple(Tm.flatten()), resample=Image.BILINEAR)
            base.alpha_composite(part, (minx, miny))
        else:
            ov = Image.new('RGBA', (W, H)); ImageDraw.Draw(ov).polygon(pts, fill=c); base = Image.alpha_composite(base, ov)
    elif p[0] == 'S':
        x, y, sz, just, font, c = float(p[1]), float(p[2]), float(p[3]), int(p[4]), int(p[5]), col(p[6]); t = ' '.join(p[7:])
        f = ImageFont.truetype(F, max(6, int(sz * H * 0.82)))
        w = f.getlength(t); xx = x * W - (w / 2 if just == 1 else w if just == 2 else 0)
        ov = Image.new('RGBA', (W, H)); ImageDraw.Draw(ov).text((xx, y * H), t, font=f, fill=c); base = Image.alpha_composite(base, ov)
base.convert('RGB').save(out)
