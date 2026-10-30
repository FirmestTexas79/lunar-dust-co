# Atlas Art/T_Lenka.png (128x128) pro PS1 postavu ve tajném sklepě: obličej z fotky (ořez, kontrast, 40x64 px, 15bit barvy s ditheringem),
# zbytek namalovaný (stříbrné vlasy, modré flitrové šaty, ruce s černými rukavicemi). Rozložení musí sedět s make_lenka_blender.py.
# Spuštění: python make_lenka_atlas.py <portrét.jpg> ../Art/T_Lenka.png  (potřebuje Pillow)
import random, sys
from PIL import Image, ImageEnhance, ImageFilter, ImageDraw
SRC, OUT = sys.argv[1], sys.argv[2]
rnd = random.Random(11)
A = Image.new('RGB', (128, 128), (0, 0, 0))
d = ImageDraw.Draw(A)
BAYER = [[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]
def ps1(im, strength=6):  # 5 bitů na kanál s uspořádaným ditheringem (jako PS1)
    im = im.convert('RGB'); px = im.load()
    for y in range(im.height):
        for x in range(im.width):
            dd = (BAYER[y % 4][x % 4] / 16 - 0.5) * strength
            px[x, y] = tuple(max(0, min(255, int(round((c + dd) / 8)) * 8)) for c in px[x, y])
    return im
def clamp(c): return tuple(max(0, min(255, int(v))) for v in c)
def noise_fill(box, base, var):
    x0, y0, x1, y1 = box
    for y in range(y0, y1):
        for x in range(x0, x1):
            k = rnd.uniform(-var, var)
            d.point((x, y), clamp([c + k for c in base]))
def shade(box, top, bot, side=0.18):  # zapečené světlo: shora světlejší, k okrajům tmavší
    x0, y0, x1, y1 = box
    for y in range(y0, y1):
        f = top + (bot - top) * (y - y0) / max(1, y1 - y0 - 1)
        for x in range(x0, x1):
            e = 1.0 - side * abs((x - x0) / max(1, x1 - x0 - 1) - 0.5) * 2
            c = A.getpixel((x, y)); A.putpixel((x, y), clamp([v * f * e for v in c]))

# --- obličej: ořez fotky (vlasy až brada s límcem), 40x64 ---
raw = Image.open(SRC).convert('RGB')
src = raw.crop((455, 175, 790, 705))
src = ImageEnhance.Contrast(src).enhance(1.3)
src = ImageEnhance.Color(src).enhance(1.15)
face = src.resize((40, 64), Image.BOX).filter(ImageFilter.UnsharpMask(radius=1, percent=70, threshold=2))
FACE = ps1(face)
# barvy vlasů z fotky pro ostatní plochy
HAIR_D, HAIR_M, HAIR_L = (92, 100, 118), (150, 160, 178), (206, 214, 226)  # tmavé kořínky, střed, světlé prameny (stříbrná blond do modra)
SKIN = (222, 176, 160)

def hair(box, vertical=True, roots=0):
    x0, y0, x1, y1 = box
    streak = [rnd.random() for _ in range(x1 - x0)]
    for x in range(x0, x1):
        for y in range(y0, y1):
            t = streak[x - x0] * 0.6 + 0.4 * rnd.random()
            if not vertical: t = rnd.random()
            col = HAIR_D if t < 0.28 else HAIR_M if t < 0.68 else HAIR_L
            if roots and y - y0 < roots: col = tuple(int(c * 0.7) for c in col)
            d.point((x, y), clamp([c + rnd.uniform(-8, 8) for c in col]))
    for _ in range((x1 - x0) * (y1 - y0) // 40):  # vlnky: šikmé tmavší čárky
        x = rnd.randint(x0, x1 - 1); y = rnd.randint(y0, y1 - 3)
        d.point((x, y), HAIR_D); d.point((min(x1 - 1, x + 1), y + 1), HAIR_D)

# --- hlava: bok (32x51), záda (40x48), temeno (16x16), dlouhé vlasy (16x48) ---
noise_fill((40, 0, 72, 51), SKIN, 5)
hair((40, 0, 72, 24), True, 4)                                                       # vlasy nad uchem
for x in range(40, 72):
    for y in range(24, 24 + rnd.randint(0, 5)): d.point((x, y), HAIR_M)
hair((40, 22, 50, 51))                                                                # pramen u obličeje
d.ellipse((56, 27, 63, 34), fill=tuple(int(c * 0.8) for c in SKIN))                  # ucho
d.rectangle((58, 34, 60, 37), fill=(30, 100, 220)); d.point((59, 36), fill=(180, 220, 255))  # modrý náušnice (čtyřlístek)
shade((40, 0, 72, 51), 1.0, 0.8)
hair((72, 0, 112, 48), True, 6); shade((72, 0, 112, 48), 1.0, 0.72)
hair((112, 0, 128, 16), False, 0)
hair((112, 16, 128, 64), True); shade((112, 16, 128, 64), 1.0, 0.8, 0.1)

# --- šaty: modré flitry (šupinky 3x2 px v posunutých řadách, světlo zleva shora, tmavé skvrny, bílé jiskry) ---
PAL = [(8, 20, 70), (16, 52, 140), (26, 92, 190), (44, 150, 226), (110, 200, 240), (228, 244, 255)]
def sequins(box, blot=0.35):
    x0, y0, x1, y1 = box
    W, H = x1 - x0, y1 - y0
    for y in range(y0, y1):
        for x in range(x0, x1):
            row = (y - y0) // 2
            cx = (x - x0 + (row % 2) * 2) // 4                      # šupinka = 4x2 px, každá druhá řada posunutá
            seed = (cx * 73856093) ^ (row * 19349663)
            r = random.Random(seed).random()
            light = 1.0 - 0.55 * ((x - x0) / W * 0.6 + (y - y0) / H * 0.4)      # světlo z levého horního rohu
            v = r * 0.55 + light * 0.45
            blotch = 0.5 + 0.5 * __import__('math').sin((x - x0) * 0.21 + (y - y0) * 0.13 + 2.0 * __import__('math').sin((y - y0) * 0.09))
            if blotch < blot: v -= 0.28                                         # tmavší mapa jako na fotce
            i = max(0, min(4, int(v * 5.0)))
            col = PAL[i]
            if (x - x0 + (row % 2) * 2) % 4 == 0 and (y - y0) % 2 == 0: col = tuple(int(c * 0.6) for c in col)   # mezera mezi šupinkami
            d.point((x, y), col)
    for _ in range(W * H // 26):                                              # jiskry
        x = rnd.randint(x0, x1 - 1); y = rnd.randint(y0, y1 - 1)
        d.point((x, y), PAL[5])
        if rnd.random() < 0.3: d.point((min(x1 - 1, x + 1), y), PAL[4])
sequins((0, 64, 40, 112))                                                     # trup zepředu
d.rectangle((12, 64, 27, 66), fill=PAL[1])                                    # stojáček u krku
sequins((40, 64, 80, 112), 0.4)                                               # trup vzadu a boky
sequins((80, 64, 128, 112), 0.3)                                              # sukně
for x in range(80, 128): d.point((x, 111), PAL[0]); d.point((x, 110), PAL[1] if x % 3 else PAL[0])   # lem
shade((0, 64, 128, 112), 1.12, 0.78, 0.12)

# --- spodní pás 16 px: ruka, noha, bota, límec, ústa, kůže ---
noise_fill((0, 112, 16, 128), SKIN, 5)
for y in range(121, 128): d.line([(0, y), (15, y)], fill=(18, 18, 24))        # černá průhledná rukavice na předloktí a dlani
for y in range(122, 128, 2): d.line([(0, y), (15, y)], fill=(34, 34, 44))
shade((0, 112, 16, 128), 1.0, 0.85)
noise_fill((16, 112, 32, 128), SKIN, 5); shade((16, 112, 32, 128), 1.0, 0.8)
noise_fill((32, 112, 48, 128), (14, 14, 20), 3); d.line([(32, 118), (47, 118)], fill=(120, 126, 150))  # bota
sequins((48, 112, 64, 128), 0.5)                                              # límec
noise_fill((64, 112, 80, 128), (46, 6, 12), 4)                                # tmavá ústa
noise_fill((80, 112, 96, 128), SKIN, 4); shade((80, 112, 96, 128), 1.0, 0.8)  # krk, kůže
A = ps1(A, 4)
A.paste(FACE, (0, 0))   # obličej bez dalšího šumu
A.save(OUT)
A.resize((512, 512), Image.NEAREST).save(OUT.replace('.png', '_x4.png'))
print('atlas ok')
