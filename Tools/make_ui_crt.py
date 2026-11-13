# HUD v2 „CRT terminál + křída“ pro THE LAST SWEEP (Pillow): opotřebované kovové panely se scanlines a nýty,
# popraskané malované dílky ukazatelů (tónují se v HUD) a ikony kreslené křídou.
# Výstup: UI/Icons/panel.png, frame.png (9-slice 96 px, rohy 24 px), bar_seg.png, bar_glass.png, hud_*.png (64 px).
# Spuštění: python3 Tools/make_ui_crt.py
import math, os, random
from PIL import Image, ImageDraw, ImageFilter, ImageChops

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "UI", "Icons")
os.makedirs(OUT, exist_ok=True)
R = random.Random(212)


def noise(w, h, lo, hi, blur=0.0):
    im = Image.new("L", (w, h))
    im.putdata([R.randint(lo, hi) for _ in range(w * h)])
    return im.filter(ImageFilter.GaussianBlur(blur)) if blur else im


def cracks(d, w, h, n, col, width=1, seg=(3, 9)):
    for _ in range(n):
        x, y = R.uniform(0, w), R.uniform(0, h); a = R.uniform(0, math.pi * 2)
        for _ in range(R.randint(*seg)):
            a += R.uniform(-0.9, 0.9); L = R.uniform(2, 7) * w / 96
            x2, y2 = x + math.cos(a) * L, y + math.sin(a) * L
            d.line([(x, y), (x2, y2)], fill=col, width=width); x, y = x2, y2


# --- panel: tmavý ošoupaný kov, uvnitř zelenočerné „sklo“ se scanlines, zkosený okraj s rzí a nýty v rozích
S = 4; N = 96 * S
p = Image.new("RGBA", (N, N), (0, 0, 0, 0)); d = ImageDraw.Draw(p)
d.rounded_rectangle([0, 0, N - 1, N - 1], 10 * S, fill=(46, 40, 32, 255))                   # vnější rám (tmavý bronz)
d.rounded_rectangle([3 * S, 3 * S, N - 3 * S, N - 3 * S], 8 * S, fill=(74, 64, 48, 255))    # světlá hrana
d.rounded_rectangle([6 * S, 6 * S, N - 6 * S, N - 6 * S], 6 * S, fill=(14, 16, 13, 255))    # sklo
p = p.resize((96, 96), Image.LANCZOS)
g = noise(96, 96, 0, 40, 0.6)
px = p.load(); gp = g.load()
for y in range(96):
    for x in range(96):
        r, gg, b, a = px[x, y]
        if a == 0: continue
        n = gp[x, y] - 20
        inner = 7 <= x <= 88 and 7 <= y <= 88
        if inner:
            sl = -6 if y % 3 == 0 else 2                                                     # scanlines
            r, gg, b = r + n // 3 + sl, gg + n // 3 + sl + 2, b + n // 4 + sl
        else:
            r, gg, b = r + n, gg + n, b + n // 2
        px[x, y] = (max(0, min(255, r)), max(0, min(255, gg)), max(0, min(255, b)), a)
d = ImageDraw.Draw(p)
cracks(d, 96, 96, 4, (30, 26, 20, 255), 1, (2, 5))
for cx, cy in ((10, 10), (85, 10), (10, 85), (85, 85)):                                      # nýty
    d.ellipse([cx - 2.5, cy - 2.5, cx + 2.5, cy + 2.5], fill=(120, 104, 78, 255)); d.point((cx - 1, cy - 1), fill=(190, 170, 130, 255))
p.save(os.path.join(OUT, "panel.png"))

# --- frame: světlá poškrábaná linka s rohovými závorkami (HUD ji tónuje)
f = Image.new("RGBA", (96, 96), (0, 0, 0, 0)); d = ImageDraw.Draw(f)
d.rounded_rectangle([1, 1, 94, 94], 8, outline=(235, 225, 200, 200), width=2)
for x0, y0, sx, sy in ((2, 2, 1, 1), (93, 2, -1, 1), (2, 93, 1, -1), (93, 93, -1, -1)):
    d.line([(x0, y0), (x0 + 16 * sx, y0)], fill=(255, 245, 220, 255), width=3); d.line([(x0, y0), (x0, y0 + 16 * sy)], fill=(255, 245, 220, 255), width=3)
er = noise(96, 96, 0, 255).point(lambda v: 0 if v < 40 else 255)                           # oděrky
f.putalpha(ImageChops.multiply(f.getchannel("A"), er))
f.save(os.path.join(OUT, "frame.png"))

# --- dílek ukazatele: světlá popraskaná malovaná plocha s roztřepenými konci (HUD tónuje barvou)
W, H = 256, 40
b = Image.new("L", (W, H), 0); d = ImageDraw.Draw(b)
d.rounded_rectangle([3, 4, W - 4, H - 5], 6, fill=255)
for x in range(W):                                                                           # roztřepené hrany
    for y in (R.randint(2, 6), H - R.randint(3, 7)):
        d.point((x, y), fill=0 if R.random() < 0.5 else 255)
tex = noise(W, H, 175, 235, 0.8)
rgb = Image.merge("RGB", (tex, tex, tex)); d2 = ImageDraw.Draw(rgb)
cracks(d2, W, H, 9, (95, 95, 95), 1, (4, 10))
for _ in range(3): x = R.uniform(10, W - 10); d2.line([(x, 4), (x + R.uniform(-6, 6), H - 4)], fill=(105, 105, 105), width=1)
seg = rgb.convert("RGBA"); seg.putalpha(b.filter(ImageFilter.GaussianBlur(0.6)))
seg.save(os.path.join(OUT, "bar_seg.png"))

# --- sklo ukazatele (tmavý podklad dílku): popraskané černé sklo
gl = Image.new("RGBA", (W, H), (0, 0, 0, 0)); d = ImageDraw.Draw(gl)
d.rounded_rectangle([1, 2, W - 2, H - 3], 7, fill=(20, 18, 16, 235), outline=(90, 80, 62, 255), width=2)
cracks(d, W, H, 8, (48, 44, 38, 255), 1, (3, 7))
gl.save(os.path.join(OUT, "bar_glass.png"))


# --- ikony křídou (64 px): bílé tahy s rozdrolenými okraji
def chalk(name, draw):
    Sx = 4; im = Image.new("L", (64 * Sx, 64 * Sx), 0); d = ImageDraw.Draw(im)
    draw(d, Sx)
    im = im.resize((64, 64), Image.LANCZOS)
    er = noise(64, 64, 0, 255, 0.5).point(lambda v: 0 if v < 70 else 255)
    a = ImageChops.multiply(im, er).filter(ImageFilter.GaussianBlur(0.35))
    out = Image.new("RGBA", (64, 64), (245, 240, 228, 0)); out.putalpha(a)
    out.save(os.path.join(OUT, name + ".png"))

def L(d, S, pts, w=5): d.line([(x * S, y * S) for x, y in pts], fill=255, width=w * S, joint="curve")

chalk("hud_hp", lambda d, S: [d.rectangle([24 * S, 10 * S, 40 * S, 54 * S], fill=255), d.rectangle([10 * S, 24 * S, 54 * S, 40 * S], fill=255)])
chalk("hud_o2", lambda d, S: [d.rounded_rectangle([20 * S, 16 * S, 44 * S, 58 * S], 9 * S, outline=255, width=5 * S), d.rectangle([27 * S, 6 * S, 37 * S, 16 * S], fill=255),
                              d.rectangle([22 * S, 4 * S, 42 * S, 8 * S], fill=255), L(d, S, [(28, 30), (36, 30)], 3), L(d, S, [(32, 26), (32, 34)], 3), L(d, S, [(26, 46), (38, 46)], 4)])
chalk("hud_st", lambda d, S: [d.ellipse([12 * S, 20 * S, 28 * S, 44 * S], fill=255), d.ellipse([14 * S, 46 * S, 26 * S, 56 * S], fill=255),
                              d.ellipse([36 * S, 8 * S, 52 * S, 32 * S], fill=255), d.ellipse([38 * S, 34 * S, 50 * S, 44 * S], fill=255)])
chalk("hud_mind", lambda d, S: [d.arc([6 * S, 16 * S, 58 * S, 64 * S], 200, 340, fill=255, width=5 * S), d.arc([6 * S, 0, 58 * S, 48 * S], 20, 160, fill=255, width=5 * S),
                                d.ellipse([24 * S, 22 * S, 40 * S, 38 * S], fill=255), L(d, S, [(2, 32), (6, 32)], 3), L(d, S, [(58, 32), (62, 32)], 3)])
chalk("hud_bat", lambda d, S: [d.rounded_rectangle([6 * S, 18 * S, 52 * S, 46 * S], 4 * S, outline=255, width=5 * S), d.rectangle([52 * S, 26 * S, 58 * S, 38 * S], fill=255),
                               L(d, S, [(30, 22), (24, 33), (34, 31), (28, 42)], 4)])
chalk("hud_med", lambda d, S: [d.rounded_rectangle([8 * S, 16 * S, 56 * S, 52 * S], 5 * S, outline=255, width=5 * S), d.rectangle([22 * S, 10 * S, 42 * S, 16 * S], fill=255),
                               d.rectangle([29 * S, 24 * S, 35 * S, 44 * S], fill=255), d.rectangle([22 * S, 31 * S, 42 * S, 37 * S], fill=255)])
chalk("hud_pill", lambda d, S: [d.rounded_rectangle([8 * S, 22 * S, 56 * S, 42 * S], 10 * S, outline=255, width=5 * S), d.rectangle([30 * S, 22 * S, 34 * S, 42 * S], fill=255)])
chalk("hud_cam", lambda d, S: [d.rounded_rectangle([6 * S, 18 * S, 58 * S, 52 * S], 5 * S, outline=255, width=5 * S), d.ellipse([22 * S, 24 * S, 42 * S, 44 * S], outline=255, width=4 * S),
                               d.rectangle([12 * S, 12 * S, 24 * S, 18 * S], fill=255)])
chalk("hud_ammo", lambda d, S: [d.rounded_rectangle([x * S, 18 * S, (x + 10) * S, 56 * S], 4 * S, fill=255) for x in (12, 27, 42)] + [d.pieslice([x * S, 8 * S, (x + 10) * S, 28 * S], 180, 360, fill=255) for x in (12, 27, 42)])
# --- fosforové verze barevných ikon (<jméno>_m.png): šedé, HUD je tóne jantarem jako starý monitor
from PIL import ImageOps, ImageEnhance
for f in sorted(os.listdir(OUT)):
    if not f.endswith(".png") or f.endswith("_m.png") or not f.startswith(("tool_", "build", "up_", "veh_", "wpn_", "garage", "tools", "dust", "zone", "check", "lock", "base", "sell", "chitin")): continue
    im = Image.open(os.path.join(OUT, f)).convert("RGBA"); a = im.getchannel("A")
    g = ImageEnhance.Contrast(ImageOps.grayscale(im.convert("RGB"))).enhance(1.4).point(lambda v: min(255, int(60 + v * 0.85)))
    Image.merge("RGBA", (g, g, g, a)).save(os.path.join(OUT, f[:-4] + "_m.png"))
print("UI_OK")

# --- hledí helmy: prach (u okrajů a dole, střed čistý) a mlha (dech, střed vlhký)
VW_, VH_ = 960, 540
dust = Image.new("RGBA", (VW_, VH_), (0, 0, 0, 0)); dd = ImageDraw.Draw(dust)
for _ in range(9000):
    x, y = R.uniform(0, VW_), R.uniform(0, VH_)
    ex = max(abs(x / VW_ - 0.5) * 2, abs(y / VH_ - 0.45) * 1.6)          # 0 střed, 1 okraj
    if R.random() > ex ** 1.6 + 0.04: continue
    r = R.choice((1, 1, 1, 2, 2, 3)); c = R.randint(150, 205)
    dd.ellipse([x - r, y - r, x + r, y + r], fill=(c, c - 8, c - 22, R.randint(90, 200)))
for _ in range(60):                                                         # šmouhy
    x, y = R.uniform(0, VW_), R.uniform(VH_ * 0.55, VH_); L = R.uniform(30, 120); a = R.uniform(-0.4, 0.4)
    dd.line([(x, y), (x + L * math.cos(a), y + L * math.sin(a))], fill=(170, 160, 140, 28), width=R.randint(12, 26))
dust = dust.filter(ImageFilter.GaussianBlur(0.8)); dust.save(os.path.join(OUT, "visor_dust.png"))
fog = Image.new("L", (VW_, VH_), 0); fp = fog.load(); nz = noise(VW_ // 8, VH_ // 8, 0, 255, 1.5).resize((VW_, VH_), Image.BICUBIC).load()
for y in range(VH_):
    for x in range(VW_):
        dx, dy = (x / VW_ - 0.5) * 1.6, (y / VH_ - 0.62) * 1.9
        d0 = math.sqrt(dx * dx + dy * dy)
        fp[x, y] = int(max(0, min(255, (1.0 - abs(d0 - 0.55) * 1.6) * 210 * (0.6 + nz[x, y] / 640))))
fo = Image.new("RGBA", (VW_, VH_), (225, 232, 240, 0)); fo.putalpha(fog.filter(ImageFilter.GaussianBlur(6))); fo.save(os.path.join(OUT, "visor_fog.png"))
print("VISOR_OK")
