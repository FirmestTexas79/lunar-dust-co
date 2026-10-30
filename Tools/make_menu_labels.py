# Popisky hlavního menu ve stylu nadpisu THE LAST SWEEP: oranžový přechod, světlá horní hrana, tmavý obrys a vysunutý stín,
# lehce pixelové (vykreslené menší a zvětšené nejbližším sousedem). Pro každou volbu menu_<id>.png a menu_<id>_hover.png.
# Spuštění: python make_menu_labels.py <složka výstupu> <font .ttf, např. Pixelify Sans Bold (OFL)>
import sys
from PIL import Image, ImageDraw, ImageFont, ImageFilter, ImageChops

OUT, FONT = sys.argv[1:3]
LABELS = {"play": "HRÁT", "settings": "NASTAVENÍ", "credits": "TITULKY", "quit": "VYPNOUT"}
PX = 2                                                        # velikost "pixelu"

def grad(w, h, stops):
    im = Image.new("RGB", (w, h)); d = ImageDraw.Draw(im)
    for y in range(h):
        t = y / max(1, h - 1)
        for i in range(len(stops) - 1):
            (a, ca), (b, cb) = stops[i], stops[i + 1]
            if a <= t <= b:
                k = (t - a) / (b - a); d.line((0, y, w, y), fill=tuple(int(ca[j] + (cb[j] - ca[j]) * k) for j in range(3))); break
    return im

def label(text, hover):
    f = ImageFont.truetype(FONT, 40)
    l, t, r, b = f.getbbox(text)
    W, H = r - l + 24, b - t + 24
    m = Image.new("L", (W, H)); ImageDraw.Draw(m).text((12 - l, 12 - t), text, font=f, fill=255)
    m = m.point(lambda v: 255 if v > 110 else 0)
    outline = m.filter(ImageFilter.MaxFilter(5))
    shadow = ImageChops.offset(outline, 3, 4)
    fill = grad(W, H, [(0, (255, 236, 150)), (0.35, (255, 178, 60)), (1, (226, 84, 18))] if not hover else
                [(0, (255, 255, 235)), (0.35, (255, 226, 140)), (1, (255, 150, 50))])
    im = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    im.paste((24, 10, 4, 255), (0, 0), shadow)                # vysunutý stín
    im.paste((52, 20, 8, 255) if not hover else (255, 120, 30, 255), (0, 0), outline)   # obrys (při najetí svítí oranžově)
    im.paste(fill, (0, 0), m)
    hl = ImageChops.subtract(m, ImageChops.offset(m, 0, 2))   # světlá horní hrana písmen
    im.paste((255, 250, 220, 255), (0, 0), hl)
    small = im.resize((W // PX, H // PX), Image.NEAREST)
    return small.resize((W // PX * PX * 2, H // PX * PX * 2), Image.NEAREST)  # pixelově a 2x větší (ostré i ve 4K)

for k, t in LABELS.items():
    label(t, False).save(f"{OUT}/menu_{k}.png"); label(t, True).save(f"{OUT}/menu_{k}_hover.png")
print("MENU_LABELS_OK")
