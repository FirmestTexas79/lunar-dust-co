# Atlas Art/T_Spider.png (128x128) pro nočního pavouka: vlevo (x 0-95) tmavá skvrnitá kůže s rýhami podél těla,
# vpravo (x 96-127) rudohnědá chapadla s prstenci. 15bit barvy s ditheringem jako ostatní PS1 textury.
# Spuštění: python make_spider_atlas.py ../Art/T_Spider.png  (potřebuje Pillow)
import random, sys
from PIL import Image

OUT = sys.argv[1]
rnd = random.Random(7)
A = Image.new('RGB', (128, 128))
px = A.load()

def q15(c, x, y):  # 5 bitů na kanál s ordered ditheringem 2x2
    d = ((0, 4), (6, 2))[y & 1][x & 1]
    return tuple(min(255, (min(255, max(0, int(v))) + d) & 0xF8) for v in c)

# hrubý šum v blocích 4x4 a 2x2 (PS1 textury mají malé rozlišení, skvrny jsou hranaté)
big = [[rnd.uniform(-1, 1) for _ in range(33)] for _ in range(33)]
small = [[rnd.uniform(-1, 1) for _ in range(65)] for _ in range(65)]
for y in range(128):
    for x in range(128):
        n = big[y // 4][x // 4] * 0.6 + small[y // 2][x // 2] * 0.4
        if x < 96:
            ridge = 0.55 if (x % 12) in (0, 1) else 0.0          # rýhy podél těla (u = délka, v = kolem)
            band = 0.25 if (y % 16) in (0, 1) else 0.0            # příčné švy mezi články
            g = 50 + n * 26 - ridge * 22 - band * 16
            px[x, y] = q15((g * 1.0, g * 1.0, g * 1.08), x, y)
        else:
            ring = 0.35 if (y % 8) in (0, 1) else 0.0
            px[x, y] = q15((72 + n * 14 - ring * 22, 34 + n * 8 - ring * 10, 30 + n * 6 - ring * 8), x, y)
A.save(OUT)
print("ATLAS_OK", OUT)
