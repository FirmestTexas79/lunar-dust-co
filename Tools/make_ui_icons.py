# Ikony a dlaždice pro HUD Lunar Dust Co. (Pillow, bez Blenderu): plochý styl s tmavým obrysem, paleta projektu.
# Výstup: UI/Icons/*.png (128 px ikony, 96 px dlaždice pro 9-slice panely). HUD je načítá za běhu (FImageUtils).
# Spuštění: python Tools/make_ui_icons.py
import math, os
from PIL import Image, ImageDraw, ImageFilter

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "UI", "Icons")
os.makedirs(OUT, exist_ok=True)
SS = 4                      # supersampling (kreslí se v 512 px, ukládá v 128)
N = 128

# paleta (stejná jako v LunarHUD.cpp)
ORANGE = (242, 132, 30); ORANGE_D = (196, 92, 18); WHITE = (236, 239, 244); STEEL = (122, 132, 148); STEEL_D = (78, 86, 100)
DARK = (28, 31, 38); LINE = (20, 22, 28); CYAN = (102, 199, 244); SAND = (232, 211, 160); SAND_D = (196, 170, 118)
GREEN = (107, 227, 154); GOLD = (245, 192, 74); GOLD_D = (200, 140, 40); RED = (229, 83, 61); BLUE = (61, 142, 219); YELLOW = (250, 220, 70)
OL = 6 * SS // 2            # tloušťka obrysu (v supersamplovaných px)


def canvas():
    im = Image.new("RGBA", (N * SS, N * SS), (0, 0, 0, 0))
    return im, ImageDraw.Draw(im)


def s(v):
    return [c * SS for c in v] if isinstance(v, (list, tuple)) else v * SS


def P(pts):
    return [(x * SS, y * SS) for x, y in pts]


def rrect(d, box, r, fill, ol=True):
    d.rounded_rectangle(s(box), radius=r * SS, fill=fill, outline=LINE if ol else None, width=OL if ol else 0)


def poly(d, pts, fill, ol=True):
    d.polygon(P(pts), fill=fill, outline=LINE if ol else None, width=OL if ol else 0)


def ell(d, box, fill, ol=True):
    d.ellipse(s(box), fill=fill, outline=LINE if ol else None, width=OL if ol else 0)


def line(d, pts, col, w):
    d.line(P(pts), fill=col, width=int(w * SS), joint="curve")


def rotated(fn, angle):
    """Nakreslí fn na vlastní vrstvu a otočí ji kolem středu (úhel ve stupních, proti směru hodin)."""
    im, d = canvas()
    fn(d)
    return im.rotate(angle, resample=Image.BICUBIC, center=(N * SS / 2, N * SS / 2))


def save(im, name):
    im.resize((N, N), Image.LANCZOS).save(os.path.join(OUT, name + ".png"))


def compose(*layers):
    im, _ = canvas()
    for L in layers:
        im = Image.alpha_composite(im, L)
    return im


def single(fn):
    im, d = canvas()
    fn(d)
    return im


# ---------------- nástroje ----------------
def toothbrush(d):
    rrect(d, (6, 56, 88, 72), 8, WHITE)
    rrect(d, (46, 59, 64, 69), 4, ORANGE, False)
    rrect(d, (82, 52, 122, 76), 8, WHITE)
    rrect(d, (85, 26, 119, 54), 4, ORANGE)
    for i in range(4):
        line(d, [(92 + i * 7, 29), (92 + i * 7, 51)], ORANGE_D, 2.5)
save(rotated(toothbrush, 30), "tool_0")


def scrub(d):
    rrect(d, (40, 30, 88, 50), 10, WHITE)
    rrect(d, (48, 40, 80, 50), 4, (0, 0, 0, 0), False)
    rrect(d, (18, 46, 110, 72), 10, ORANGE)
    for i in range(9):
        rrect(d, (24 + i * 9.6, 70, 30 + i * 9.6, 92), 2, STEEL)
save(rotated(scrub, 18), "tool_1")


def handbroom(d):
    rrect(d, (6, 56, 62, 68), 6, WHITE)
    rrect(d, (14, 58, 24, 66), 3, STEEL_D, False)
    poly(d, [(58, 46), (80, 40), (80, 86), (58, 80)], ORANGE)
    poly(d, [(80, 38), (120, 24), (120, 102), (80, 88)], DARK)
    for i in range(6):
        line(d, [(84, 44 + i * 8), (116, 32 + i * 13)], STEEL, 2)
save(rotated(handbroom, 28), "tool_2")


def broom(d):
    rrect(d, (4, 59, 86, 69), 5, WHITE)
    rrect(d, (80, 54, 92, 74), 3, DARK)
    poly(d, [(90, 50), (124, 30), (124, 98), (90, 78)], ORANGE)
    for i in range(5):
        line(d, [(94, 56 + i * 4), (122, 40 + i * 13)], ORANGE_D, 2.5)
save(rotated(broom, 40), "tool_3")


def pushbroom(d):
    line(d, [(18, 16), (64, 70)], LINE, 13)
    line(d, [(18, 16), (64, 70)], WHITE, 8)
    rrect(d, (14, 70, 114, 86), 5, STEEL)
    rrect(d, (16, 84, 112, 100), 3, ORANGE)
    for i in range(10):
        line(d, [(22 + i * 9.6, 88), (22 + i * 9.6, 98)], ORANGE_D, 2)
save(single(pushbroom), "tool_4")


def vacuum(d):
    line(d, [(40, 58), (30, 34), (60, 20), (96, 28), (108, 70)], LINE, 13)
    line(d, [(40, 58), (30, 34), (60, 20), (96, 28), (108, 70)], STEEL, 7)
    rrect(d, (96, 66, 124, 82), 4, DARK)
    rrect(d, (10, 52, 78, 100), 14, ORANGE)
    rrect(d, (18, 60, 70, 72), 5, WHITE, False)
    ell(d, (16, 92, 34, 110), DARK)
    ell(d, (56, 92, 74, 110), DARK)
save(single(vacuum), "tool_5")

# ---------------- stavby ----------------
def belt(d):
    rrect(d, (10, 34, 118, 94), 8, DARK)
    rrect(d, (10, 26, 118, 40), 5, ORANGE)
    rrect(d, (10, 88, 118, 102), 5, ORANGE)
    for x in (26, 62):
        poly(d, [(x, 50), (x + 26, 64), (x, 78)], WHITE, False)
    for x in (22, 106):
        line(d, [(x, 42), (x, 86)], STEEL, 3)
save(single(belt), "build_belt")


def press(d):
    rrect(d, (78, 14, 94, 52), 3, STEEL)
    rrect(d, (14, 40, 96, 108), 8, BLUE)
    rrect(d, (26, 54, 58, 80), 4, CYAN)
    rrect(d, (66, 74, 86, 108), 3, DARK)
    rrect(d, (90, 84, 124, 106), 4, (214, 92, 52))
    line(d, [(90, 95), (124, 95)], (170, 64, 34), 2)
    line(d, [(107, 84), (107, 95)], (170, 64, 34), 2)
save(single(press), "build_press")


def container(d):
    rrect(d, (30, 86, 98, 118), 8, STEEL)
    rrect(d, (26, 80, 102, 90), 3, ORANGE)
    rrect(d, (34, 18, 94, 82), 6, (180, 225, 250))
    rrect(d, (38, 50, 90, 80), 4, SAND, False)
    for x in (36, 92):
        line(d, [(x, 20), (x, 80)], STEEL_D, 3)
    rrect(d, (30, 10, 98, 22), 4, STEEL)
    ell(d, (58, 0, 70, 12), GREEN)
    line(d, [(46, 26), (46, 44)], WHITE, 3)
save(single(container), "build_container")


def robot(d):
    rrect(d, (14, 76, 114, 106), 14, DARK)
    for x in (30, 52, 74, 96):
        ell(d, (x - 7, 84, x + 7, 98), STEEL_D, False)
    rrect(d, (22, 46, 106, 82), 10, ORANGE)
    rrect(d, (40, 24, 86, 50), 8, WHITE)
    rrect(d, (48, 30, 78, 42), 4, DARK, False)
    ell(d, (58, 31, 68, 41), GREEN, False)
    line(d, [(84, 26), (96, 10)], LINE, 4)
    ell(d, (92, 4, 102, 14), RED)
save(single(robot), "build_robot")


def sweeper(d):
    rrect(d, (8, 58, 120, 92), 8, ORANGE)
    rrect(d, (54, 22, 100, 62), 6, WHITE)
    rrect(d, (78, 28, 96, 50), 3, CYAN, False)
    rrect(d, (10, 36, 56, 64), 6, WHITE)
    rrect(d, (10, 42, 56, 48), 0, ORANGE, False)
    ell(d, (18, 80, 44, 106), DARK)
    ell(d, (82, 80, 108, 106), DARK)
    ell(d, (26, 88, 36, 98), STEEL, False)
    ell(d, (90, 88, 100, 98), STEEL, False)
    rrect(d, (104, 92, 126, 104), 4, ORANGE_D)
    rrect(d, (70, 14, 84, 24), 3, ORANGE)
save(single(sweeper), "veh_sweeper")

# ---------------- vylepšení ----------------
def up_arrow(d, x, y, sz=1.0):
    poly(d, [(x, y - 22 * sz), (x + 18 * sz, y), (x + 7 * sz, y), (x + 7 * sz, y + 18 * sz), (x - 7 * sz, y + 18 * sz), (x - 7 * sz, y), (x - 18 * sz, y)], GREEN)


def hopper(d):
    poly(d, [(14, 46), (94, 46), (84, 112), (24, 112)], WHITE)
    poly(d, [(24, 70), (84, 70), (80, 106), (28, 106)], SAND, False)
    ell(d, (26, 56, 82, 82), SAND)
    rrect(d, (10, 40, 98, 52), 4, ORANGE)
    up_arrow(d, 104, 34)
save(single(hopper), "up_hopper")


def gear(d, cx, cy, r, col):
    pts = []
    for i in range(16):
        a = i * math.pi / 8
        rr = r if i % 2 == 0 else r * 0.78
        pts += [(cx + rr * math.cos(a - 0.17), cy + rr * math.sin(a - 0.17)), (cx + rr * math.cos(a + 0.17), cy + rr * math.sin(a + 0.17))]
    poly(d, pts, col)
    ell(d, (cx - r * 0.38, cy - r * 0.38, cx + r * 0.38, cy + r * 0.38), DARK)


def motor(d):
    gear(d, 56, 66, 46, STEEL)
    poly(d, [(66, 30), (42, 72), (58, 72), (48, 104), (80, 58), (62, 58), (74, 30)], YELLOW)
    up_arrow(d, 108, 30, 0.8)
save(single(motor), "up_motor")


def suction(d):
    rrect(d, (8, 80, 72, 104), 6, DARK)
    line(d, [(40, 82), (40, 52), (70, 30), (112, 30)], LINE, 16)
    line(d, [(40, 82), (40, 52), (70, 30), (112, 30)], STEEL, 10)
    for i, r in enumerate((14, 24, 34)):
        d.arc(s((40 - r, 92 - r * 0.6, 40 + r, 92 + r * 0.6)), 200, 340, fill=CYAN, width=4 * SS)
    for x, y in ((20, 112), (40, 116), (60, 112)):
        ell(d, (x - 4, y - 4, x + 4, y + 4), SAND, False)
    up_arrow(d, 106, 74, 0.8)
save(single(suction), "up_suction")


def capacity(d):
    for i, y in enumerate((80, 56, 32)):
        rrect(d, (14 + i * 6, y, 82 - i * 6, y + 26), 6, (ORANGE, WHITE, STEEL)[i])
    poly(d, [(98, 40), (108, 40), (108, 58), (126, 58), (126, 68), (108, 68), (108, 86), (98, 86), (98, 68), (80, 68), (80, 58), (98, 58)], GREEN)
save(single(capacity), "up_capacity")


def wrench(d):
    line(d, [(30, 98), (82, 46)], LINE, 22)
    line(d, [(30, 98), (82, 46)], STEEL, 15)
    ell(d, (66, 14, 114, 62), STEEL)
    ell(d, (80, 18, 104, 42), (0, 0, 0, 0), False)
    poly(d, [(82, 12), (104, 12), (98, 34), (88, 34)], (0, 0, 0, 0), False)
    ell(d, (20, 88, 40, 108), ORANGE)
save(single(wrench), "up_tool")

# ---------------- HUD a menu ----------------
def coin(d):
    ell(d, (10, 10, 118, 118), GOLD)
    ell(d, (24, 24, 104, 104), GOLD_D, False)
    ell(d, (28, 28, 100, 100), GOLD, False)
    line(d, [(50, 40), (50, 88)], GOLD_D, 9)
    line(d, [(82, 40), (54, 64), (82, 88)], GOLD_D, 9)
save(single(coin), "coin")


def dust(d):
    d.pieslice(s((10, 50, 118, 150)), 180, 360, fill=SAND, outline=LINE, width=OL)
    d.pieslice(s((30, 66, 86, 110)), 200, 300, fill=(246, 230, 190))
    for x, y, r in ((30, 30, 6), (60, 18, 5), (90, 32, 7), (104, 16, 4)):
        ell(d, (x - r, y - r, x + r, y + r), SAND)
save(single(dust), "dust")


def hexa(cx, cy, r):
    return [(cx + r * math.cos(math.radians(60 * i + 30)), cy + r * math.sin(math.radians(60 * i + 30))) for i in range(6)]


def zone(d):
    poly(d, hexa(64, 64, 56), (58, 54, 30))
    d.polygon(P(hexa(64, 64, 50)), outline=YELLOW, width=5 * SS)
    line(d, [(38, 66), (56, 84), (92, 44)], LINE, 16)
    line(d, [(38, 66), (56, 84), (92, 44)], GREEN, 10)
save(single(zone), "zone")


def base(d):
    rrect(d, (8, 54, 120, 112), 8, WHITE)
    d.pieslice(s((30, 18, 98, 90)), 180, 360, fill=WHITE, outline=LINE, width=OL)
    rrect(d, (8, 70, 120, 78), 0, ORANGE, False)
    rrect(d, (52, 80, 76, 112), 3, CYAN)
    for x in (18, 92):
        rrect(d, (x, 86, x + 18, 98), 2, CYAN, False)
save(single(base), "base")


def garage(d):
    rrect(d, (8, 34, 120, 116), 6, WHITE)
    rrect(d, (4, 26, 124, 40), 4, ORANGE)
    rrect(d, (26, 52, 102, 116), 3, STEEL)
    for i in range(5):
        line(d, [(28, 62 + i * 11), (100, 62 + i * 11)], STEEL_D, 3)
    ell(d, (58, 12, 70, 24), ORANGE)
save(single(garage), "garage")


def lock(d):
    d.arc(s((34, 12, 94, 72)), 180, 360, fill=LINE, width=16 * SS)
    d.arc(s((34, 12, 94, 72)), 180, 360, fill=STEEL, width=9 * SS)
    line(d, [(38, 42), (38, 56)], STEEL, 9)
    line(d, [(90, 42), (90, 56)], STEEL, 9)
    rrect(d, (22, 54, 106, 118), 10, GOLD)
    ell(d, (56, 72, 72, 88), DARK, False)
    rrect(d, (61, 84, 67, 102), 2, DARK, False)
save(single(lock), "lock")


def check(d):
    ell(d, (10, 10, 118, 118), GREEN)
    line(d, [(36, 66), (56, 86), (94, 44)], LINE, 14)
    line(d, [(36, 66), (56, 86), (94, 44)], WHITE, 8)
save(single(check), "check")


def hammer(d):
    line(d, [(34, 104), (78, 52)], LINE, 18)
    line(d, [(34, 104), (78, 52)], ORANGE, 11)
    poly(d, [(56, 34), (88, 8), (118, 38), (86, 64)], STEEL)
    poly(d, [(86, 64), (118, 38), (124, 46), (92, 72)], STEEL_D)
save(single(hammer), "build")


def toolbox(d):
    d.arc(s((40, 10, 88, 50)), 180, 360, fill=LINE, width=14 * SS)
    d.arc(s((40, 10, 88, 50)), 180, 360, fill=STEEL, width=8 * SS)
    rrect(d, (10, 32, 118, 110), 10, ORANGE)
    rrect(d, (10, 56, 118, 64), 0, ORANGE_D, False)
    rrect(d, (54, 52, 74, 70), 4, STEEL)
save(single(toolbox), "tools")


def sell(d):
    poly(d, [(20, 20), (108, 20), (96, 72), (32, 72)], STEEL)
    poly(d, [(36, 30), (92, 30), (86, 58), (42, 58)], SAND, False)
    rrect(d, (54, 72, 74, 92), 3, STEEL_D)
    ell(d, (40, 84, 88, 124), GOLD)
    line(d, [(58, 94), (58, 114)], GOLD_D, 6)
    line(d, [(72, 94), (60, 104), (72, 114)], GOLD_D, 6)
save(single(sell), "sell")


# ---------------- dlaždice panelů (9-slice, 96 px, rohy 24 px) ----------------
def tile(name, r, outline_w=0, blur=0, pad=0):
    S2 = 96 * SS
    im = Image.new("RGBA", (S2, S2), (255, 255, 255, 0))
    d = ImageDraw.Draw(im)
    box = (pad * SS, pad * SS, S2 - 1 - pad * SS, S2 - 1 - pad * SS)
    if outline_w:
        d.rounded_rectangle(box, radius=r * SS, outline=(255, 255, 255, 255), width=outline_w * SS)
    else:
        d.rounded_rectangle(box, radius=r * SS, fill=(255, 255, 255, 255) if not blur else (0, 0, 0, 255))
    if blur:
        im = im.filter(ImageFilter.GaussianBlur(blur * SS))
    im.resize((96, 96), Image.LANCZOS).save(os.path.join(OUT, name + ".png"))

tile("panel", 22)                 # výplň (barví se v HUD)
tile("frame", 22, outline_w=6)    # obrys
tile("shadow", 30, blur=7, pad=12) # měkký stín pod okny
print("ICONS_OK", len(os.listdir(OUT)))
