# Stránky Kodexu (mechanická kniha: leptané plechy) a ikona achievementu „Prastarý“. UI/Icons/vault_page_l.png, vault_page_r.png, ach_elder.png
import math, random, os
from PIL import Image, ImageDraw, ImageFilter
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "UI", "Icons")
W, H = 512, 640; INK = (62, 40, 22); BLUE = (40, 120, 230)
r = random.Random(7)
def plate():
    im = Image.new("RGB", (W, H), (196, 172, 124)); d = ImageDraw.Draw(im)
    for _ in range(9000):   # patina a škrábance
        x, y = r.randrange(W), r.randrange(H); c = r.randint(-28, 18)
        d.point((x, y), (196 + c, 172 + c, 124 + c))
    for _ in range(60):
        x, y = r.randrange(W), r.randrange(H); d.line((x, y, x + r.randint(-30, 30), y + r.randint(-4, 4)), (170, 148, 104))
    pat = Image.new("L", (W, H), 0); pd = ImageDraw.Draw(pat)
    for _ in range(14):
        x, y, s = r.randrange(W), r.randrange(H), r.randint(10, 40); pd.ellipse((x - s, y - s, x + s, y + s), fill=r.randint(40, 90))
    pat = pat.filter(ImageFilter.GaussianBlur(9)); im = Image.composite(Image.new("RGB", (W, H), (110, 150, 120)), im, pat)
    im = im.filter(ImageFilter.GaussianBlur(0.6)); d = ImageDraw.Draw(im)
    d.rectangle((10, 10, W - 11, H - 11), outline=INK, width=3); d.rectangle((18, 18, W - 19, H - 19), outline=INK, width=1)
    for x, y in ((24, 24), (W - 25, 24), (24, H - 25), (W - 25, H - 25)): d.ellipse((x - 6, y - 6, x + 6, y + 6), fill=(110, 80, 40), outline=INK)
    return im, d
def glyph(d, x, y, s=12):
    for _ in range(r.randint(2, 4)):
        k = r.randint(0, 3)
        if k == 0: d.line((x + r.randint(0, s), y, x + r.randint(0, s), y + s), INK, 2)
        elif k == 1: d.line((x, y + r.randint(0, s), x + s, y + r.randint(0, s)), INK, 2)
        elif k == 2: d.arc((x, y, x + s, y + s), r.randint(0, 360), r.randint(0, 360) + 120, INK, 2)
        else: d.ellipse((x + s // 2 - 2, y + s // 2 - 2, x + s // 2 + 2, y + s // 2 + 2), fill=INK)
def text(d, x0, y0, w, lines, s=12):
    for l in range(lines):
        x = x0
        while x < x0 + w - s * (1 if l < lines - 1 else 4):
            glyph(d, x, y0 + l * (s + 8), s); x += s + 4
            if r.random() < 0.15: x += s
def cog(d, cx, cy, rad, teeth, w=3):
    d.ellipse((cx - rad, cy - rad, cx + rad, cy + rad), outline=INK, width=w)
    for k in range(teeth):
        a = 2 * math.pi * k / teeth; a2 = a + math.pi / teeth * 0.8
        p = [(cx + math.cos(t) * rr, cy + math.sin(t) * rr) for t, rr in ((a, rad), (a, rad + 9), (a2, rad + 9), (a2, rad))]
        d.line(p, INK, w)
    d.ellipse((cx - rad * 0.3, cy - rad * 0.3, cx + rad * 0.3, cy + rad * 0.3), outline=INK, width=2)
# levá: výstředné obruče (dveře kostky) + text
im, d = plate()
text(d, 40, 40, W - 80, 4)
cx, cy = 256, 290
for i, (ro, e, ph) in enumerate(((150, 0, 0), (122, 9, 0.4), (96, 9, 2.3), (72, 9, 4.1), (48, 9, 5.6))):
    ox, oy = math.cos(ph) * e, math.sin(ph) * e
    d.ellipse((cx + ox - ro, cy + oy - ro, cx + ox + ro, cy + oy + ro), outline=INK, width=3 if i == 0 else 2)
    for k in range(24 if i == 0 else 0): a = 2 * math.pi * k / 24; d.line((cx + math.cos(a) * 150, cy + math.sin(a) * 150, cx + math.cos(a) * 162, cy + math.sin(a) * 162), INK, 2)
for k in range(3):
    a = math.radians(-90 + 120 * k); x, y = cx + math.cos(a) * 26, cy + math.sin(a) * 26
    d.ellipse((x - 9, y - 9, x + 9, y + 9), fill=BLUE, outline=INK, width=2)
for k in range(5):   # šipky otáčení
    a = k * 1.25; d.arc((cx - 180, cy - 180, cx + 180, cy + 180), math.degrees(a), math.degrees(a) + 30, INK, 2)
text(d, 40, 480, W - 80, 6)
im.save(os.path.join(OUT, "vault_page_l.png"))
# pravá: MECHANICKÝ BŮH - trojúhelník, srdce z ozubených kol, tři lůžka, potrubí
im, d = plate()
text(d, 40, 40, W - 80, 2)
cx, cy = 256, 320
tri = [(cx, cy - 210), (cx - 190, cy + 120), (cx + 190, cy + 120)]
for k in range(8): d.arc((cx - 60 - 22 * k, cy - 60 - 22 * k, cx + 60 + 22 * k, cy + 60 + 22 * k), 200, 340, (150, 110, 70), 1)
d.polygon(tri, outline=INK); d.line(tri + [tri[0]], INK, 3)
cog(d, cx, cy - 10, 60, 16); cog(d, cx - 70, cy + 55, 26, 10, 2); cog(d, cx + 72, cy + 52, 30, 11, 2); cog(d, cx, cy - 105, 22, 9, 2)
for p in tri:
    d.line((cx, cy - 10, p[0], p[1]), INK, 2); d.ellipse((p[0] - 16, p[1] - 16, p[0] + 16, p[1] + 16), fill=(196, 172, 124), outline=INK, width=3)
    d.ellipse((p[0] - 8, p[1] - 8, p[0] + 8, p[1] + 8), fill=BLUE)
d.line((cx, cy - 300 + 60, cx, cy + 200), INK, 1); d.line((cx - 230, cy - 10, cx + 230, cy - 10), INK, 1)
for k in range(6):   # údy z pístů
    a = math.radians(-150 + 60 * k); x1, y1 = cx + math.cos(a) * 90, cy - 10 + math.sin(a) * 90; x2, y2 = cx + math.cos(a) * 200, cy - 10 + math.sin(a) * 200
    d.line((x1, y1, x2, y2), INK, 4); d.rectangle((x2 - 6, y2 - 6, x2 + 6, y2 + 6), outline=INK, width=2)
text(d, 40, 500, W - 80, 5)
im.save(os.path.join(OUT, "vault_page_r.png"))
# ikona achievementu
im = Image.new("RGBA", (256, 256), (20, 21, 26, 255)); d = ImageDraw.Draw(im)
for k, rr in enumerate((110, 88, 66)): d.ellipse((128 - rr + k * 6, 128 - rr - k * 4, 128 + rr + k * 6, 128 + rr - k * 4), outline=(150, 152, 160), width=6)
d.ellipse((78, 98, 178, 158), fill=(200, 190, 120)); d.ellipse((108, 103, 148, 153), fill=(90, 190, 60)); d.rectangle((124, 106, 132, 150), fill=(10, 10, 10))
d.line((40, 128, 78, 128), (255, 120, 20), 6); d.line((178, 128, 216, 128), (255, 120, 20), 6)
im.save(os.path.join(OUT, "ach_elder.png"))
print("PAGES_OK")
