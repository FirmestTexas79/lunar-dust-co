# Textury sklepa v PS1 stylu (15bit barvy s ditheringem, nejbližší filtrování). Spuštění: python make_cellar_atlas.py ../Art   (potřebuje Pillow)
#   T_CellarWall.png  64x64 dlaždice (špinavý beton, stékající skvrny, praskliny)  - stěny a strop, v Blenderu 1 dlaždice / 1,5 m
#   T_CellarFloor.png 64x64 dlaždice (šachovnice špinavých dlaždic, 2x2)           - podlaha, 1 dlaždice / 1,2 m
#   T_CellarProps.png 128x128 atlas po 32x32: 0 dřevo, 1 tmavé dřevo, 2 rez, 3 matrace, 4 deka, 5 bedna, 6 žárovka, 7 černá,
#                     8 ocel, 9 trubka, 10 cihly, 11 výstražné pruhy, 12 papír s čárkami (dny), 13 mřížová ocel, 14 modrá lampa, 15 zeleň
import random, sys, math, os
from PIL import Image, ImageDraw
OUT = sys.argv[1]
rnd = random.Random(5)
BAYER = [[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]
def ps1(im, strength=6):
    im = im.convert('RGB'); px = im.load()
    for y in range(im.height):
        for x in range(im.width):
            dd = (BAYER[y % 4][x % 4] / 16 - 0.5) * strength
            px[x, y] = tuple(max(0, min(255, int(round((c + dd) / 8)) * 8)) for c in px[x, y])
    return im
def clamp(c): return tuple(max(0, min(255, int(v))) for v in c)
def fill(d, box, base, var):
    for y in range(box[1], box[3]):
        for x in range(box[0], box[2]):
            k = rnd.uniform(-var, var); d.point((x, y), clamp([c + k for c in base]))

def wall():
    im = Image.new('RGB', (64, 64)); d = ImageDraw.Draw(im)
    fill(d, (0, 0, 64, 64), (70, 84, 76), 10)
    for _ in range(5):                                                   # stékající skvrny (tileovatelné: sloupec x se obtáčí)
        x = rnd.randint(0, 63); y0 = rnd.randint(0, 30); L = rnd.randint(14, 40); w = rnd.choice((1, 2, 3))
        for y in range(y0, y0 + L):
            for dx in range(w): d.point(((x + dx) % 64, y % 64), clamp([c * (0.68 - 0.2 * (y - y0) / L) for c in (70, 84, 76)]))
    for _ in range(3):                                                   # praskliny
        x, y = rnd.randint(0, 63), rnd.randint(0, 63)
        for _ in range(rnd.randint(8, 18)):
            d.point((x % 64, y % 64), (24, 28, 26)); x += rnd.choice((-1, 0, 1)); y += 1
    for _ in range(40):                                                  # světlé šupinky barvy
        d.point((rnd.randint(0, 63), rnd.randint(0, 63)), (104, 118, 108))
    for x in range(64): d.point((x, 0), (52, 62, 56)); d.point((x, 32), (56, 66, 60))   # spáry bloků
    return ps1(im)

def floor():
    im = Image.new('RGB', (64, 64)); d = ImageDraw.Draw(im)
    for ty in range(2):
        for tx in range(2):
            base = (150, 148, 132) if (tx + ty) % 2 == 0 else (58, 70, 62)
            fill(d, (tx * 32, ty * 32, tx * 32 + 32, ty * 32 + 32), base, 12)
            d.rectangle((tx * 32, ty * 32, tx * 32 + 31, ty * 32 + 31), outline=(28, 30, 28))
    for _ in range(60):                                                  # špína a skvrny
        x, y = rnd.randint(0, 63), rnd.randint(0, 63); r = rnd.randint(1, 3)
        d.ellipse((x - r, y - r, x + r, y + r), fill=clamp([c * 0.55 for c in im.getpixel((x, y))]))
    for _ in range(3):                                                   # tmavé mokré skvrny
        x, y = rnd.randint(8, 56), rnd.randint(8, 56)
        d.ellipse((x - 6, y - 4, x + 6, y + 4), fill=(38, 30, 30))
    return ps1(im)

def props():
    im = Image.new('RGB', (128, 128)); d = ImageDraw.Draw(im)
    def cell(i): return ((i % 4) * 32, (i // 4) * 32, (i % 4) * 32 + 32, (i // 4) * 32 + 32)
    b = cell(0); fill(d, b, (132, 92, 52), 14)                                   # 0 dřevo: svislé prkna
    for x in range(b[0], b[2], 8): d.line([(x, b[1]), (x, b[3] - 1)], fill=(60, 38, 20))
    for _ in range(14): d.point((rnd.randint(b[0], b[2] - 1), rnd.randint(b[1], b[3] - 1)), (80, 52, 28))
    b = cell(1); fill(d, b, (70, 46, 30), 10)                                    # 1 tmavé dřevo
    for y in range(b[1], b[3], 6): d.line([(b[0], y), (b[2] - 1, y)], fill=(36, 24, 16))
    b = cell(2); fill(d, b, (130, 62, 30), 22)                                   # 2 rez
    for _ in range(50): d.point((rnd.randint(b[0], b[2] - 1), rnd.randint(b[1], b[3] - 1)), (90, 38, 18))
    b = cell(3); fill(d, b, (176, 168, 140), 10)                                 # 3 matrace se skvrnami
    for _ in range(6):
        x, y = rnd.randint(b[0] + 4, b[2] - 5), rnd.randint(b[1] + 4, b[3] - 5)
        d.ellipse((x - 4, y - 3, x + 4, y + 3), fill=(120, 96, 60))
    for x in range(b[0], b[2], 8): d.line([(x, b[1]), (x, b[3] - 1)], fill=(140, 130, 106))
    b = cell(4); fill(d, b, (60, 70, 110), 8)                                    # 4 deka
    for y in range(b[1], b[3], 4): d.line([(b[0], y), (b[2] - 1, y)], fill=(48, 56, 92))
    b = cell(5); fill(d, b, (150, 108, 60), 10)                                  # 5 bedna s pásky
    d.rectangle((b[0] + 1, b[1] + 1, b[2] - 2, b[3] - 2), outline=(74, 48, 24))
    d.line([(b[0] + 1, b[1] + 1), (b[2] - 2, b[3] - 2)], fill=(74, 48, 24)); d.line([(b[0] + 1, b[3] - 2), (b[2] - 2, b[1] + 1)], fill=(74, 48, 24))
    b = cell(6); fill(d, b, (255, 236, 170), 6)                                  # 6 žárovka
    b = cell(7); fill(d, b, (10, 10, 12), 3)                                     # 7 černá
    b = cell(8); fill(d, b, (96, 100, 108), 8)                                   # 8 ocel
    for y in range(b[1], b[3], 8): d.line([(b[0], y), (b[2] - 1, y)], fill=(60, 62, 70))
    b = cell(9); fill(d, b, (70, 96, 82), 8)                                     # 9 trubka
    for x in range(b[0], b[2], 16): d.line([(x, b[1]), (x, b[3] - 1)], fill=(40, 58, 48))
    b = cell(10); fill(d, b, (120, 54, 44), 12)                                  # 10 cihly
    for y in range(b[1], b[3], 8):
        d.line([(b[0], y), (b[2] - 1, y)], fill=(78, 70, 66))
        for x in range(b[0] + ((y // 8) % 2) * 8, b[2], 16): d.line([(x, y), (x, y + 7)], fill=(78, 70, 66))
    b = cell(11); fill(d, b, (230, 190, 20), 6)                                  # 11 výstražné pruhy
    for k in range(-32, 32, 12):
        d.polygon([(b[0] + k, b[3]), (b[0] + k + 6, b[3]), (b[0] + k + 38, b[1]), (b[0] + k + 32, b[1])], fill=(14, 14, 14))
    b = cell(12); fill(d, b, (206, 196, 160), 8)                                 # 12 papír: škrábané čárky (dny)
    for row in range(4):
        x = b[0] + 3
        for g in range(3):
            for k in range(4): d.line([(x + k * 2, b[1] + 3 + row * 7), (x + k * 2, b[1] + 8 + row * 7)], fill=(40, 30, 26))
            d.line([(x - 1, b[1] + 7 + row * 7), (x + 7, b[1] + 4 + row * 7)], fill=(40, 30, 26)); x += 10
    b = cell(13); fill(d, b, (84, 88, 96), 6)                                    # 13 mříž: tmavý ocelový odstín
    b = cell(14); fill(d, b, (120, 200, 255), 8)                                 # 14 modrá lampa
    b = cell(15); fill(d, b, (34, 74, 50), 6)                                    # 15 zeleň
    return ps1(im, 5)

for name, fn in (("T_CellarWall", wall), ("T_CellarFloor", floor), ("T_CellarProps", props)):
    im = fn(); im.save(os.path.join(OUT, name + ".png")); im.resize((im.width * 4, im.height * 4), Image.NEAREST).save(os.path.join(OUT, name + "_x4.png"))
print("cellar atlas ok")
