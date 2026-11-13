# Ikony k MAGNETU a konci POHŘEB (Pillow): tool_6 (+ fosforová tool_6_m), ach_burial. Styl jako make_ui_icons.py.
# Spuštění: python Tools/make_icons_dig.py
import os
from PIL import Image, ImageDraw, ImageOps, ImageEnhance
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "UI", "Icons")
SS = 4
ORANGE = (242, 132, 30); ORANGE_D = (196, 92, 18); WHITE = (236, 239, 244); STEEL = (122, 132, 148); LINE = (20, 22, 28)
COPPER = (196, 112, 58); COPPER_D = (140, 72, 34); RED = (229, 83, 61); CYAN = (102, 199, 244); DARK = (28, 31, 38)

def icon(n, draw, name):
    im = Image.new("RGBA", (n * SS, n * SS), (0, 0, 0, 0)); d = ImageDraw.Draw(im)
    draw(d, lambda v: [c * SS for c in v], n / 128.0)
    im = im.resize((n, n), Image.LANCZOS); im.save(os.path.join(OUT, name + ".png")); return im

def magnet(d, s, k):
    k *= SS
    # podkova: tlustý oblouk, cívky, póly s modrou jiskrou, tyč s rukojetí
    d.arc([20 * k, 14 * k, 92 * k, 86 * k], 180, 360, fill=LINE, width=int(30 * k))
    d.arc([24 * k, 18 * k, 88 * k, 82 * k], 180, 360, fill=RED, width=int(22 * k))
    for x in (20, 70):
        d.rectangle([x * k, 50 * k, (x + 22) * k, 78 * k], fill=LINE)
        d.rectangle([(x + 3) * k, 52 * k, (x + 19) * k, 76 * k], fill=COPPER)
        for y in range(54, 76, 5): d.line([(x + 3) * k, y * k, (x + 19) * k, y * k], fill=COPPER_D, width=int(2 * k))
        d.rectangle([x * k, 78 * k, (x + 22) * k, 90 * k], fill=LINE); d.rectangle([(x + 3) * k, 80 * k, (x + 19) * k, 88 * k], fill=STEEL)
    for p in ((31, 98), (81, 98)): d.line([(p[0] - 8) * k, p[1] * k, p[0] * k, (p[1] + 8) * k, (p[0] + 8) * k, p[1] * k], fill=CYAN, width=int(3 * k))
    d.line([56 * k, 14 * k, 100 * k, -20 * k], fill=LINE, width=int(14 * k)); d.line([56 * k, 14 * k, 100 * k, -20 * k], fill=STEEL, width=int(8 * k))
    d.rounded_rectangle([92 * k, 2 * k, 124 * k, 22 * k], int(5 * k), fill=ORANGE, outline=LINE, width=int(5 * k))
    d.rectangle([100 * k, 7 * k, 116 * k, 17 * k], fill=(40, 60, 30)); d.line([102 * k, 14 * k, 108 * k, 9 * k, 114 * k, 12 * k], fill=(120, 240, 120), width=int(2 * k))

def urn(d, s, k):
    k = SS   # souřadnice v 256 px
    d.rectangle([0, 0, 256 * k, 256 * k], fill=(18, 20, 26))
    d.ellipse([40 * k, 196 * k, 216 * k, 236 * k], fill=(60, 62, 70))            # Kráter ticha
    d.polygon([(96 * k, 70 * k), (160 * k, 70 * k), (176 * k, 120 * k), (164 * k, 200 * k), (92 * k, 200 * k), (80 * k, 120 * k)], fill=(150, 152, 160), outline=LINE, width=int(6 * k))
    d.rectangle([88 * k, 56 * k, 168 * k, 72 * k], fill=(110, 112, 120), outline=LINE, width=int(5 * k))
    d.line([84 * k, 140 * k, 172 * k, 140 * k], fill=ORANGE, width=int(6 * k))
    for i, (x, y) in enumerate(((128, 40), (150, 26), (110, 22), (170, 10), (92, 6))):   # popel stoupá k Zemi
        d.ellipse([(x - 4) * k, (y - 4) * k, (x + 4) * k, (y + 4) * k], fill=(220, 226, 240))

icon(128, magnet, "tool_6")
icon(256, urn, "ach_burial")
im = Image.open(os.path.join(OUT, "tool_6.png")).convert("RGBA"); a = im.getchannel("A")
g = ImageEnhance.Contrast(ImageOps.grayscale(im.convert("RGB"))).enhance(1.4).point(lambda v: min(255, int(60 + v * 0.85)))
Image.merge("RGBA", (g, g, g, a)).save(os.path.join(OUT, "tool_6_m.png"))
print("DIG_ICONS_OK")
