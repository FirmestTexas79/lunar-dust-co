# Textury detailu pro styl Queen's Domain (násobí barvu materiálů M_LunarSolid a M_Palette, Tools/add_detail_grunge.py):
#   T_DetailWall  stěny: kovové panely se spárami a malovanou hranou (tma pod, světlo nad), nýty, stékající rez, škrábance, skvrny
#   T_DetailFloor podlahy: slzičkový plech v dlaždicích se spárami, mastné skvrny a ošlapané světlejší cesty
# Šedá 128 = beze změny (×1). 512 px na 2 m. Spuštění: python3 make_detail_textures.py <složka>
import sys, os, numpy as np
from PIL import Image, ImageDraw, ImageFilter
OUT = sys.argv[1] if len(sys.argv) > 1 else "."
S = 512; rng = np.random.default_rng(5)

def fbm(oct=5, base=4):
    acc = np.zeros((S, S)); amp = 1.0; tot = 0
    for o in range(oct):
        n = base * 2 ** o
        g = np.tile(rng.random((n, n)), (3, 3))                    # 3x3 dlaždice, výřez uprostřed = bezešvé
        im = Image.fromarray((g * 255).astype(np.uint8)).resize((3 * S, 3 * S), Image.BICUBIC).crop((S, S, 2 * S, 2 * S))
        acc += np.asarray(im, float) / 255 * amp; tot += amp; amp *= 0.55
    a = acc / tot; return (a - a.min()) / (a.max() - a.min())

def tileable(a): return a   # fbm je bezešvé samo

def save(rgb, name):
    Image.fromarray(np.clip(rgb * 128, 0, 255).astype(np.uint8)).save(os.path.join(OUT, name)); print("TEX_OK", name)

# ---------- stěna ----------
v = 0.95 + (tileable(fbm(5, 3)) - 0.5) * 0.35                     # velké skvrny
v += (tileable(fbm(3, 24)) - 0.5) * 0.12                          # jemné zrno
img = Image.fromarray(np.zeros((S, S), np.uint8)); d = ImageDraw.Draw(img)
sh = np.zeros((S, S))
P = S // 2
for k in range(0, S + 1, P):                                      # spáry panelů 2x2
    sh[max(k - 3, 0):k + 3, :] -= 0.55; sh[:, max(k - 3, 0):k + 3] -= 0.55
    sh[k + 3:k + 6, :] += 0.25; sh[:, k + 3:k + 6] += 0.18          # malovaná světlá hrana pod spárou
for k in (0, P):                                                  # vodorovná výztuha uprostřed panelu
    sh[k + P // 2 - 2:k + P // 2 + 2, :] -= 0.25; sh[k + P // 2 + 2:k + P // 2 + 4, :] += 0.12
sh = np.roll(sh, 0, 0)
v += sh
Y, X = np.mgrid[0:S, 0:S]
for py in range(0, S, P):                                         # nýty podél spár
    for px in range(14, S, 32):
        for (cy, cx) in ((py + 12, px), (px, py + 12)):
            r2 = (Y - cy) ** 2 + (X - cx) ** 2
            v[r2 < 30] -= 0.35; v[r2 < 10] += 0.75; v[(r2 < 4)] += 0.2
rust = np.zeros((S, S))
for _ in range(38):                                               # stékající rez od nýtů a spár
    x = rng.integers(0, S); y0 = rng.choice([12, P + 12, rng.integers(0, S)]); L = rng.integers(40, 220); w = rng.integers(2, 6)
    for dy in range(L):
        yy = (y0 + dy) % S; t = 1 - dy / L
        rust[yy, max(0, x - w // 2):x + w // 2 + 1] = np.maximum(rust[yy, max(0, x - w // 2):x + w // 2 + 1], t * rng.uniform(0.5, 1.0))
rust = np.asarray(Image.fromarray((rust * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(1.2)), float) / 255
for _ in range(90):                                               # škrábance (světlé)
    x, y = rng.integers(0, S, 2); a = rng.uniform(-0.6, 0.6); L = rng.integers(8, 40)
    for t in range(L):
        xx, yy = int(x + t * np.cos(a)) % S, int(y + t * np.sin(a)) % S; v[yy, xx] += 0.35
v = np.clip(v, 0.25, 1.6)
rgb = np.stack([v * (1 - rust * 0.25) + rust * 0.18, v * (1 - rust * 0.45) + rust * 0.05, v * (1 - rust * 0.6)], -1)
save(rgb, "T_DetailWall.png")

# ---------- podlaha ----------
v = 0.92 + (tileable(fbm(5, 3)) - 0.5) * 0.3 + (tileable(fbm(3, 32)) - 0.5) * 0.1
T = S // 4                                                        # dlaždice 50 cm
for k in range(0, S + 1, T):
    v[max(k - 2, 0):k + 2, :] -= 0.5; v[:, max(k - 2, 0):k + 2] -= 0.5
    v[k + 2:k + 4, :] += 0.18; v[:, k + 2:k + 4] += 0.18
G = 16                                                            # slzičky: šikmé vyvýšené čárky, střídavě natočené
for gy in range(0, S, G):
    for gx in range(0, S, G):
        flip = ((gx // G) + (gy // G)) % 2
        cx, cy = gx + G // 2, gy + G // 2
        for t in range(-4, 5):
            xx = cx + t; yy = cy + (t if flip else -t) // 2
            if 0 <= xx < S and 0 <= yy < S:
                v[yy, xx] += 0.3
                if yy + 1 < S: v[yy + 1, xx] -= 0.25                 # malovaný stín pod slzičkou
oil = tileable(fbm(4, 5)); v *= 1 - np.clip((oil - 0.62) * 2.2, 0, 0.45)   # mastné skvrny
v = np.clip(v, 0.25, 1.5)
rgb = np.stack([v * 1.0, v * 0.98, v * 0.95], -1)
save(rgb, "T_DetailFloor.png")

# ---------- regolit (Měsíc: plán a krátery), 512 px na 4 m ----------
v = 0.95 + (tileable(fbm(5, 4)) - 0.5) * 0.4 + (tileable(fbm(3, 48)) - 0.5) * 0.18
Y, X = np.mgrid[0:S, 0:S]
def wrapd(a, c): d = np.abs(a - c); return np.minimum(d, S - d)
for _ in range(14):                                               # malé krátery: tmavé dno, světlý okraj na straně ke světlu
    cx, cy = rng.integers(0, S, 2); r = rng.integers(8, 34)
    dx, dy = wrapd(X, cx), wrapd(Y, cy); d = np.sqrt(dx ** 2 + dy ** 2)
    sx = np.sign(((X - cx + S // 2) % S) - S // 2); sy = np.sign(((Y - cy + S // 2) % S) - S // 2)
    v[d < r] -= 0.28 * (1 - d[d < r] / r)
    rim = (d >= r) & (d < r * 1.35)
    v[rim] += 0.22 * np.clip((-sx[rim] - sy[rim]) * 0.5 + 0.5, 0, 1) - 0.1 * np.clip((sx[rim] + sy[rim]) * 0.5, 0, 1)
for _ in range(260):                                              # kamínky: světlá čepička, tmavý stín pod ní
    cx, cy = rng.integers(0, S, 2); r = rng.uniform(1.5, 4.5)
    d = np.sqrt(wrapd(X, cx) ** 2 + wrapd(Y, cy) ** 2)
    m = d < r; v[m] += 0.35
    ds = np.sqrt(wrapd(X, cx + 2) ** 2 + wrapd(Y, cy + 2) ** 2); v[(ds < r) & ~m] -= 0.35
v = np.clip(1 + (v - 1) * 1.8, 0.2, 1.7)   # silnější kontrast: z dálky a přes dithering musí být kamínky vidět
save(np.stack([v * 1.0, v * 0.98, v * 0.95], -1), "T_DetailRegolith.png")

# ---------- dlažba plošiny: šestiúhelníkové pláty se spárou, malovanou hranou, šroubem uprostřed, odřené (512 px na 3 m) ----------
v = 0.95 + (fbm(5, 4) - 0.5) * 0.3 + (fbm(3, 40) - 0.5) * 0.12
Rh = 1.0
w3 = np.sqrt(3)
def hexc(x, y):   # nejbližší střed šestiúhelníkové mřížky (v jednotkách poloměru)
    q = (w3 / 3 * x - y / 3) / Rh; r = (2 / 3 * y) / Rh
    xx, zz = q, r; yy = -xx - zz
    rx, ry, rz = np.round(xx), np.round(yy), np.round(zz)
    dx, dy, dz = np.abs(rx - xx), np.abs(ry - yy), np.abs(rz - zz)
    a = (dx > dy) & (dx > dz); b = ~a & (dy > dz)
    rx = np.where(a, -ry - rz, rx); rz = np.where(~a & ~b, -rx - ry, rz)
    return Rh * w3 * (rx + rz / 2), Rh * 1.5 * rz
Ys, Xs = np.mgrid[0:S, 0:S].astype(float)
U, W = Xs / S * 4 * w3, Ys / S * 6                                  # 4 pláty na šířku, 4 řady na výšku: přesně navazuje
cx, cy = hexc(U, W)
dxv, dyv = U - cx, W - cy
hn = np.maximum(np.abs(dxv) * (w3 / 2) + np.abs(dyv) * 0.5, np.abs(dyv)) / (w3 / 2)   # vzor hvězd a trojúhelníků (jako dlaždice v QD)
edge = hn > 0.9
v[edge] -= 0.45
v[(hn > 0.82) & ~edge & (dyv < 0)] += 0.18                         # světlá hrana nahoře (malované světlo)
v[(hn > 0.82) & ~edge & (dyv > 0)] -= 0.12                         # tmavá dole
bolt = (dxv ** 2 + dyv ** 2) < 0.004; v[bolt] -= 0.3; v[(dxv ** 2 + (dyv + 0.012) ** 2) < 0.0015] += 0.4
wear = fbm(4, 6); v *= 1 - np.clip((wear - 0.6) * 1.8, 0, 0.35)    # ošlapané a zaprášené
v = np.clip(v, 0.25, 1.5)
save(np.stack([v * 1.02, v * 0.99, v * 0.94], -1), "T_DetailPave.png")
