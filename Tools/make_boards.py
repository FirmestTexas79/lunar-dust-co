# Textury do základny a garáže (PS1: malé rozlišení, nejbližší filtrování):
#   T_Chalk_Locked / T_Chalk_Ready (512x256)  tabule nad BATSIGNAL: nápis a kresba křídou (raketa, šipka k tlačítku);
#                                            číslo hotových zón na ni píše hra (TextRender vlevo uprostřed, místo je tu volné)
#   T_Poster_HM, T_Poster_Game, T_Poster_Spider (256x384)  plakáty v garáži
# Spuštění: python make_boards.py <složka výstupu> <ručně psaný font .ttf> <header.png> <render pavouka.png>
import math, random, sys
from PIL import Image, ImageDraw, ImageFont, ImageFilter, ImageEnhance

OUT, FONT, HEADER, SPIDER = sys.argv[1:5]
rnd = random.Random(3)
CHALK = (232, 234, 226)

def board():
    im = Image.new("RGB", (512, 256), (33, 52, 43))
    px = im.load()
    for y in range(256):
        for x in range(512):
            n = rnd.uniform(-1, 1) * 5 + 10 * math.sin(x * 0.013 + y * 0.004) * math.sin(y * 0.02)  # šmouhy po hadru
            c = px[x, y]; px[x, y] = (int(c[0] + n), int(c[1] + n), int(c[2] + n))
    return im

def chalkify(layer):
    """Vrstva s bílou kresbou -> křída: zrnitost (vynechané pixely), lehké rozmazání, prášek kolem."""
    a = layer.split()[3].filter(ImageFilter.GaussianBlur(0.6))
    p = a.load()
    for y in range(a.height):
        for x in range(a.width):
            v = p[x, y]
            if v: p[x, y] = int(v * (0.45 + 0.55 * rnd.random()) if rnd.random() > 0.12 else v * 0.15)
    out = Image.new("RGBA", layer.size, CHALK + (0,)); out.putalpha(a)
    return out

def chalk_board(lines, path):
    im = board()
    L = Image.new("RGBA", im.size, (0, 0, 0, 0)); d = ImageDraw.Draw(L)
    f_title, f_text = ImageFont.truetype(FONT, 34), ImageFont.truetype(FONT, 22)
    d.text((22, 12), "HOTOVÉ ZÓNY", font=f_title, fill=CHALK + (255,))
    d.line((22, 54, 230, 50), fill=CHALK + (255,), width=3)                       # podtržení
    y = 178
    for t in lines:
        d.text((22, y), t, font=f_text, fill=CHALK + (255,)); y += 30
    # raketa vpravo nahoře, letí šikmo vzhůru, za ní čárkovaná dráha a obláčky
    def rot(pts, cx, cy, a):
        ca, sa = math.cos(a), math.sin(a)
        return [(cx + x * ca - y * sa, cy + x * sa + y * ca) for x, y in pts]
    cx, cy, a = 420, 70, math.radians(-40)
    body = [(-14, 34), (-14, -18), (0, -44), (14, -18), (14, 34)]
    d.line(rot(body, cx, cy, a) + [rot(body, cx, cy, a)[0]], fill=CHALK + (255,), width=3)
    for s in (-1, 1):
        d.line(rot([(14 * s, 16), (28 * s, 40), (14 * s, 34)], cx, cy, a), fill=CHALK + (255,), width=3)  # křidélka
    d.ellipse([p - 7 for p in rot([(0, -6)], cx, cy, a)[0]] + [p + 7 for p in rot([(0, -6)], cx, cy, a)[0]], outline=CHALK + (255,), width=2)  # okénko
    for k in range(3):                                                              # plameny
        d.line(rot([(-8 + 8 * k, 38), (-6 + 6 * k, 58 + 6 * (k % 2))], cx, cy, a), fill=CHALK + (255,), width=2)
    for t in range(9):                                                              # dráha od tlačítka k raketě
        u0, u1 = t / 9, (t + 0.55) / 9
        P = lambda u: (256 + (cx - 30 - 256) * u + 40 * math.sin(u * math.pi), 200 - (200 - cy - 50) * u)
        d.line([P(u0), P(u1)], fill=CHALK + (255,), width=2)
    for (ox, oy, r) in ((300, 150, 9), (318, 132, 7), (338, 118, 6)):
        d.ellipse((ox - r, oy - r, ox + r, oy + r), outline=CHALK + (255,), width=2)
    # šipka dolů k tlačítku (tlačítko je pod středem tabule)
    d.line((256, 168, 256, 246), fill=CHALK + (255,), width=4)
    d.line((240, 228, 256, 248, 272, 228), fill=CHALK + (255,), width=4)
    im.paste(chalkify(L), (0, 0), chalkify(L))
    im.save(path); print("BOARD_OK", path)

def poster_frame(im, title, sub):
    d = ImageDraw.Draw(im)
    f1, f2 = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf", 26), ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf", 13)
    d.rectangle((0, 0, 255, 383), outline=(255, 120, 20), width=4)
    if title: d.text((128, 26), title, font=f1, fill=(255, 140, 30), anchor="mm")
    if sub: d.text((128, 362), sub, font=f2, fill=(220, 220, 220), anchor="mm")
    return im.quantize(64).convert("RGB")                                          # PS1: málo barev

chalk_board(["Pod sklem. Nejdřív ukliď", "celý Měsíc, pak zmáčkni."], OUT + "/T_Chalk_Locked.png")
chalk_board(["HOTOVO! Zmáčkni tlačítko", "a uleť z Měsíce."], OUT + "/T_Chalk_Ready.png")

hm = Image.new("RGB", (256, 384), (18, 18, 24)); d = ImageDraw.Draw(hm)
fh = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf", 24)
d.text((128, 40), "HONORABLE", font=fh, fill=(255, 140, 30), anchor="mm"); d.text((128, 70), "MENTIONS", font=fh, fill=(255, 140, 30), anchor="mm")
for k in range(6): d.line((40, 120 + 38 * k, 216, 120 + 38 * k), fill=(90, 90, 100), width=2)   # řádky na jména
poster_frame(hm, None, "THE LAST SWEEP  ·  děkujeme").save(OUT + "/T_Poster_HM.png")

g = Image.open(HEADER).convert("RGB"); w, h = g.size
gp = Image.new("RGB", (256, 384), (8, 8, 12))                                       # titulní obrázek celý na šířku plakátu
gp.paste(g.resize((256, 256 * h // w), Image.BILINEAR), (0, 120))
dg = ImageDraw.Draw(gp); fg = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf", 16)
dg.text((128, 60), "UŽ BRZY", font=fg, fill=(255, 140, 30), anchor="mm"); dg.text((128, 86), "v kinech na Měsíci", font=fg, fill=(200, 200, 200), anchor="mm")
poster_frame(gp, None, "NA MĚSÍCI OD 2026").save(OUT + "/T_Poster_Game.png")

s = Image.open(SPIDER).convert("RGB"); w, h = s.size
s = s.crop(((w - h * 256 // 384) // 2, 0, (w + h * 256 // 384) // 2, h)).resize((256, 384), Image.BILINEAR)
s = ImageEnhance.Contrast(s).enhance(1.3)
poster_frame(s, "POZOR!", "V noci nevycházej bez zbraně").save(OUT + "/T_Poster_Spider.png")
print("POSTERS_OK")
