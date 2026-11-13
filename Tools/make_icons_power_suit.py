# Ikony ENERGIE a SKAFANDR (Pillow, styl make_ui_icons.py: plochý, tmavý obrys, paleta projektu) + fosforové _m verze.
# Spuštění: python Tools/make_icons_power_suit.py
import os, math
from PIL import Image, ImageDraw, ImageOps, ImageEnhance
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "UI", "Icons")
SS = 4; N = 128; W = 6 * SS // 2
ORANGE = (242, 132, 30); WHITE = (236, 239, 244); STEEL = (122, 132, 148); STEEL_D = (78, 86, 100); DARK = (28, 31, 38); LINE = (20, 22, 28)
CYAN = (102, 199, 244); GREEN = (107, 227, 154); GOLD = (245, 192, 74); RED = (229, 83, 61); BLUE = (61, 142, 219); TEAL = (60, 230, 200); YEL = (250, 220, 70)
def P(v): return [c * SS for c in v]
def mk(name, fn):
    im = Image.new("RGBA", (N * SS, N * SS), (0, 0, 0, 0)); d = ImageDraw.Draw(im)
    fn(d); im = im.resize((N, N), Image.LANCZOS); im.save(os.path.join(OUT, name + ".png"))
    a = im.getchannel("A"); g = ImageEnhance.Contrast(ImageOps.grayscale(im.convert("RGB"))).enhance(1.4).point(lambda v: min(255, int(60 + v * 0.85)))
    Image.merge("RGBA", (g, g, g, a)).save(os.path.join(OUT, name + "_m.png"))
def rr(d, b, r, f): d.rounded_rectangle(P(b), radius=r * SS, fill=f, outline=LINE, width=W)
def el(d, b, f): d.ellipse(P(b), fill=f, outline=LINE, width=W)
def pl(d, pts, f): d.polygon([(x * SS, y * SS) for x, y in pts], fill=f, outline=LINE, width=W)
def ln(d, pts, f, w): d.line([(x * SS, y * SS) for x, y in pts], fill=f, width=int(w * SS), joint="curve")
def bolt(d, x, y, s, f): pl(d, [(x + 4 * s, y), (x - 6 * s, y + 16 * s), (x + 1 * s, y + 16 * s), (x - 4 * s, y + 30 * s), (x + 8 * s, y + 11 * s), (x + 1 * s, y + 11 * s)], f)
def helmet(d, x, y, s, visor):
    el(d, (x - 30 * s, y - 30 * s, x + 30 * s, y + 30 * s), WHITE)
    rr(d, (x - 20 * s, y - 14 * s, x + 24 * s, y + 12 * s), 10 * s, visor)
    d.line(P((x - 10 * s, y - 8 * s, x + 4 * s, y - 8 * s)), fill=(255, 255, 255), width=3 * SS)
# --- skafandr
mk("suit", lambda d: (rr(d, (34, 58, 94, 116), 12, WHITE), helmet(d, 64, 36, 0.9, GOLD), rr(d, (50, 70, 78, 86), 4, DARK), rr(d, (18, 62, 34, 100), 6, WHITE), rr(d, (94, 62, 110, 100), 6, WHITE)))
def tank(d):
    for k, x in enumerate((30, 56, 82)):
        rr(d, (x, 30, x + 20, 108), 9, WHITE if k != 1 else WHITE); d.rectangle(P((x + 2, 60, x + 18, 70)), fill=BLUE)
        rr(d, (x + 6, 20, x + 14, 32), 2, STEEL)
    ln(d, [(40, 20), (66, 12), (92, 20)], DARK, 4)
mk("suit_tank", tank)
def sbat(d):
    rr(d, (26, 34, 102, 104), 10, DARK); rr(d, (52, 24, 76, 36), 3, STEEL)
    for k in range(3): rr(d, (36, 84 - k * 20, 92, 98 - k * 20), 3, GREEN)
    bolt(d, 66, 42, 1.6, ORANGE)
mk("suit_bat", sbat)
def boots(d):
    for x in (18, 66):
        pl(d, [(x + 6, 30), (x + 30, 30), (x + 30, 78), (x + 44, 86), (x + 44, 104), (x + 2, 104), (x + 6, 70)], DARK)
        d.rectangle(P((x + 2, 98, x + 44, 106)), fill=ORANGE); rr(d, (x + 4, 40, x + 30, 52), 3, STEEL)
mk("suit_boots", boots)
mk("suit_visor", lambda d: (helmet(d, 64, 64, 1.5, GOLD), ln(d, [(30, 100), (98, 100)], CYAN, 0)))
def damp(d):
    el(d, (22, 22, 106, 106), DARK)
    for r, c in ((30, STEEL_D), (20, STEEL), (10, WHITE)): el(d, (64 - r, 64 - r, 64 + r, 64 + r), c)
    for k in range(3): d.arc(P((10 - k * 0, 10, 118, 118)), 200 + k * 20, 215 + k * 20, fill=CYAN, width=4 * SS)
mk("suit_damp", damp)
def armor(d):
    pl(d, [(24, 30), (64, 18), (104, 30), (98, 80), (64, 112), (30, 80)], STEEL)
    pl(d, [(40, 40), (64, 32), (88, 40), (84, 74), (64, 94), (44, 74)], STEEL_D)
    d.rectangle(P((60, 40, 68, 86)), fill=ORANGE)
mk("suit_armor", armor)
# --- energetika
def power(d):
    el(d, (16, 16, 112, 112), DARK); bolt(d, 68, 22, 2.8, YEL)
mk("power", power)
def prtg(d):
    rr(d, (40, 26, 88, 108), 10, STEEL)
    for k in range(5): d.rectangle(P((26, 34 + k * 14, 102, 40 + k * 14)), fill=WHITE, outline=LINE, width=W // 2)
    el(d, (52, 54, 76, 78), YEL); pl(d, [(64, 66), (58, 56), (70, 56)], DARK)
mk("pw_rtg", prtg)
def pbat(d):
    rr(d, (24, 22, 104, 110), 8, DARK)
    for k in range(4): rr(d, (32, 30 + k * 20, 96, 46 + k * 20), 3, GREEN if k > 0 else STEEL_D)
mk("pw_bat", pbat)
def pref(d):
    pl(d, [(40, 14), (88, 14), (74, 40), (54, 40)], WHITE)
    rr(d, (22, 40, 106, 110), 8, STEEL); rr(d, (38, 60, 90, 90), 6, ORANGE); rr(d, (46, 68, 82, 82), 4, YEL)
    el(d, (92, 18, 112, 38), CYAN); d.text((97 * SS, 21 * SS), "", fill=DARK)
mk("pw_ref", pref)
def preac(d):
    rr(d, (36, 16, 92, 112), 20, WHITE)
    for y in (34, 64, 94): d.rectangle(P((32, y - 4, 96, y + 4)), fill=ORANGE, outline=LINE, width=W // 2)
    rr(d, (54, 40, 74, 88), 8, TEAL)
mk("pw_reactor", preac)
def psol(d):
    pl(d, [(20, 40), (108, 28), (100, 84), (12, 96)], BLUE)
    for k in range(1, 4): ln(d, [(20 + 22 * k, 40 - 3 * k), (12 + 22 * k, 96 - 3 * k)], STEEL, 2)
    ln(d, [(16, 68), (104, 56)], STEEL, 2); ln(d, [(58, 92), (58, 116)], STEEL_D, 6)
    el(d, (90, 6, 116, 32), YEL)
mk("pw_solar", psol)
def po2(d):
    for k, x in enumerate((26, 54, 82)):
        rr(d, (x, 28, x + 22, 110), 10, WHITE); d.rectangle(P((x + 2, 56, x + 20, 66)), fill=BLUE)
    el(d, (78, 10, 118, 50), DARK); ln(d, [(98, 30), (108, 20)], RED, 4)
mk("pw_o2", po2)
def psplit(d):
    rr(d, (14, 50, 46, 82), 6, STEEL)
    ln(d, [(46, 66), (70, 66)], DARK, 8); ln(d, [(70, 66), (98, 34)], GOLD, 8); ln(d, [(70, 66), (98, 98)], CYAN, 8)
    el(d, (90, 20, 116, 46), GOLD); el(d, (90, 86, 116, 112), CYAN)
mk("pw_split", psplit)
print("ICONS_OK")
