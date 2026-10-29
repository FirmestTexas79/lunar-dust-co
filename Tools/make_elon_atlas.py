# Atlas Art/T_Elon.png (128x128) pro PS1 loutku do cutscény: obličej z portrétu (ořez, kontrast, 40x64 px, 15bit barvy s ditheringem),
# zbytek namalovaný (vlasy, oblek, ruce). Spuštění: python make_elon_atlas.py <portrét.jpg> ../Art/T_Elon.png  (potřebuje Pillow)
import random, sys
from PIL import Image, ImageEnhance, ImageFilter, ImageDraw
SRC = sys.argv[1]
rnd = random.Random(3)
A = Image.new('RGB', (128, 128), (0, 0, 0))
BAYER = [[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]
def ps1(im, strength=6):  # 5 bitů na kanál s uspořádaným ditheringem (jako PS1)
    im = im.convert('RGB'); px = im.load()
    for y in range(im.height):
        for x in range(im.width):
            d = (BAYER[y % 4][x % 4] / 16 - 0.5) * strength
            px[x, y] = tuple(max(0, min(255, int(round((c + d) / 8)) * 8)) for c in px[x, y])
    return im
def noise_fill(box, base, var, d):
    x0, y0, x1, y1 = box
    for y in range(y0, y1):
        for x in range(x0, x1):
            k = rnd.uniform(-var, var)
            d.point((x, y), tuple(max(0, min(255, int(c + k))) for c in base))
def shade(box, top, bot):  # zapečené světlo: shora světlejší
    x0, y0, x1, y1 = box
    for y in range(y0, y1):
        f = top + (bot - top) * (y - y0) / max(1, y1 - y0 - 1)
        for x in range(x0, x1):
            e = 1.0 - 0.18 * abs((x - x0) / max(1, x1 - x0 - 1) - 0.5) * 2
            c = A.getpixel((x, y)); A.putpixel((x, y), tuple(int(v * f * e) for v in c))
d = ImageDraw.Draw(A)

# --- obličej: ořez fotky (vlasy až brada), 48x64, víc kontrastu a do růžova jako PS1 textury
raw = Image.open(SRC).convert('RGB')
HAIR = (86, 62, 52); SKIN = (205, 150, 128)
# pozadí fotky (šedé, nesytené) mimo obličej přebarvit: nahoře na vlasy, po stranách na stín kůže
px = raw.load()
for y in range(raw.height):
    for x in range(raw.width):
        r, g, b = px[x, y]
        inside = ((x - 262) / 205.0) ** 2 + ((y - 400) / 300.0) ** 2 < 1.0
        if not inside and max(r, g, b) - min(r, g, b) < 22 and 60 < r < 160:
            px[x, y] = HAIR if y < 330 else tuple(int(c * 0.7) for c in SKIN)
src = raw.crop((70, 40, 460, 664))
src = ImageEnhance.Contrast(src).enhance(1.3)
src = ImageEnhance.Color(src).enhance(1.2)
face = src.resize((40, 64), Image.BOX).filter(ImageFilter.UnsharpMask(radius=1, percent=60, threshold=2))
A.paste(ps1(face), (0, 0))
# --- bok hlavy (32x64): vlasy nahoře, kůže, ucho, kotlety
noise_fill((40, 0, 72, 64), SKIN, 6, d)
noise_fill((40, 0, 72, 22), HAIR, 14, d)
for x in range(40, 72):  # vlasy přechází zubatě
    for y in range(22, 22 + rnd.randint(0, 5)): d.point((x, y), HAIR)
noise_fill((42, 22, 48, 36), HAIR, 10, d)                                    # kotleta u obličeje
d.ellipse((54, 26, 64, 44), fill=tuple(int(c * 0.82) for c in SKIN))        # ucho
d.ellipse((57, 30, 62, 40), fill=tuple(int(c * 0.62) for c in SKIN))
shade((40, 0, 72, 64), 1.0, 0.75)
# --- zadní strana hlavy (48x64): vlasy, dole krk
noise_fill((72, 0, 128, 64), HAIR, 16, d)
noise_fill((72, 52, 112, 64), SKIN, 6, d)
for x in range(72, 112):
    for y in range(48 + rnd.randint(0, 4), 52): d.point((x, y), HAIR)
shade((72, 0, 112, 64), 0.95, 0.7)

# --- oblek: přední trup 48x48 (tmavé sako, bílá košile s rozepnutým límcem, knoflíky)
JACKET = (26, 27, 33); SHIRT = (214, 214, 206); PANTS = (30, 31, 38)
noise_fill((0, 64, 48, 112), JACKET, 5, d)
d.polygon([(16, 64), (32, 64), (26, 88), (22, 88)], fill=SHIRT)              # košile ve výstřihu
d.polygon([(19, 64), (24, 72), (29, 64)], fill=SKIN)                          # rozepnutý límec, krk
d.polygon([(14, 64), (19, 64), (22, 74), (17, 70)], fill=(240, 240, 232))     # cípy límce
d.polygon([(34, 64), (29, 64), (26, 74), (31, 70)], fill=(240, 240, 232))
d.line([(14, 64), (22, 90)], fill=(48, 49, 58), width=2)                      # klopy
d.line([(34, 64), (26, 90)], fill=(48, 49, 58), width=2)
d.line([(24, 88), (24, 112)], fill=(14, 14, 18))                              # zapínání
for y in (94, 102): d.rectangle((26, y, 27, y + 1), fill=(70, 70, 78))        # knoflíky
d.rectangle((6, 98, 15, 99), fill=(14, 14, 18)); d.rectangle((33, 98, 42, 99), fill=(14, 14, 18))  # kapsy
d.rectangle((35, 74, 41, 75), fill=(14, 14, 18))                              # náprsní kapsa
shade((0, 64, 48, 112), 1.25, 0.8)
# záda a boky
noise_fill((48, 64, 80, 112), JACKET, 5, d); d.line([(64, 64), (64, 112)], fill=(16, 16, 20)); shade((48, 64, 80, 112), 1.15, 0.75)
# rukáv (16x48): sako, dole bílá manžeta
noise_fill((80, 64, 96, 112), JACKET, 5, d); d.rectangle((80, 108, 95, 111), fill=SHIRT); shade((80, 64, 96, 112), 1.2, 0.8)
# kalhoty (16x48) s pukem
noise_fill((96, 64, 112, 112), PANTS, 5, d); d.line([(104, 64), (104, 112)], fill=(44, 45, 54)); shade((96, 64, 112, 112), 1.1, 0.7)
# ruce, boty, ústa, krk
noise_fill((112, 64, 128, 80), SKIN, 6, d); shade((112, 64, 128, 80), 1.0, 0.8)
noise_fill((112, 80, 128, 96), (12, 12, 14), 3, d); d.line([(112, 82), (127, 82)], fill=(60, 60, 64))
noise_fill((112, 96, 128, 112), (40, 6, 8), 4, d)
noise_fill((0, 112, 128, 128), SKIN, 5, d); shade((0, 112, 128, 128), 0.9, 0.7)
A = ps1(A, 4)
A.paste(ps1(face), (0, 0))  # obličej bez dalšího šumu
A.save(sys.argv[2])
A.resize((512, 512), Image.NEAREST).save(sys.argv[2].replace('.png', '_x4.png'))
print('atlas ok', HAIR, SKIN)
