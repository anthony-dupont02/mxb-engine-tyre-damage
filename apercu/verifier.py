# Vérifie chaque écran : texte hors de son cadre, textes qui se chevauchent sur une même ligne.
import glob, sys
LARG = 0.30   # largeur d'un caractère / taille de police (Roboto Mono ~0.6 em * 9/16, marge comprise)
def lire(f):
    Q, S = [], []
    for l in open(f, encoding='utf-8'):
        p = l.rstrip('\n').split(' ', 7)
        if p[0] == 'Q': Q.append(tuple(float(v) for v in p[1:5]) + (int(p[5]), p[6]))
        elif p[0] == 'S':
            x, y, s = float(p[1]), float(p[2]), float(p[3]); j = int(p[4]); t = p[7] if len(p) > 7 else ''
            w = len(t) * LARG * s
            x0 = x - (w / 2 if j == 1 else w if j == 2 else 0)
            S.append((x0, x0 + w, y, y + s, t, s))
    # Icônes (jauge, croix, clé) : elles comptent comme des textes pour les chevauchements
    for q in Q:
        if q[4] in (1, 3, 4): S.append((q[0], q[2], q[1], q[3], '<icone %d>' % q[4], q[3] - q[1]))
    return Q, S
def cadres(Q):
    # grands fonds noirs semi-opaques : menu, widget, panneaux
    return [q for q in Q if q[4] == 0 and q[5][2:] == '000000' and int(q[5][:2], 16) >= 0x70 and (q[2]-q[0]) > 0.08]
pb = 0
for f in sorted(glob.glob('*.txt')):
    Q, S = lire(f)
    C = cadres(Q)
    for (x0, x1, y0, y1, t, s) in S:
        if not t.strip(): continue
        dedans = [c for c in C if c[0] - 1e-4 <= (x0 + x1) / 2 <= c[2] + 1e-4 and c[1] - 1e-4 <= y0 <= c[3]]
        if not dedans: continue
        c = min(dedans, key=lambda c: (c[2]-c[0]) * (c[3]-c[1]))
        if x0 < c[0] - 0.001 or x1 > c[2] + 0.001 or y1 > c[3] + 0.003:
            print('%-16s DÉBORDE  %-45r  [%.3f..%.3f] cadre [%.3f..%.3f] bas %.3f/%.3f' % (f, t, x0, x1, c[0], c[2], y1, c[3])); pb += 1
    for i in range(len(S)):
        for j in range(i + 1, len(S)):
            a, b = S[i], S[j]
            if not a[4].strip() or not b[4].strip(): continue
            if abs(a[2] - b[2]) < 0.4 * min(a[5], b[5]) and a[0] < b[1] - 0.002 and b[0] < a[1] - 0.002:
                print('%-16s CHEVAUCHE %r / %r' % (f, a[4], b[4])); pb += 1
print('problèmes :', pb)
