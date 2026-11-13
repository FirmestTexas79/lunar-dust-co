# Logo „LUNAR DUST CO.“ pro úvod hry (UI/Icons/logo_ldc.png, 1024x512, průhledné): Měsíc s vymetenými pruhy a koštětem,
# název písmem VT323 a slogan. HUD ho ukáže před bootovací obrazovkou (jantarově jako CRT).
import os, math
from PIL import Image, ImageDraw, ImageFont
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
SS = 2; W, H = 1024 * SS, 512 * SS
im = Image.new("RGBA", (W, H), (0, 0, 0, 0)); d = ImageDraw.Draw(im)
A = (255, 170, 60, 255); A2 = (200, 120, 40, 255); DK = (60, 36, 12, 255)
cx, cy, r = 250 * SS, 256 * SS, 170 * SS
d.ellipse([cx - r, cy - r, cx + r, cy + r], fill=A)
mask = Image.new("L", (W, H), 0); md = ImageDraw.Draw(mask); md.ellipse([cx - r, cy - r, cx + r, cy + r], fill=255)
st = Image.new("RGBA", (W, H), (0, 0, 0, 0)); sd = ImageDraw.Draw(st)
for k in range(7):                                                     # vymetené pruhy přes Měsíc
    y = cy - r + 40 * SS + k * 44 * SS
    sd.polygon([(cx - r, y + 30 * SS), (cx + r, y - 60 * SS), (cx + r, y - 40 * SS), (cx - r, y + 50 * SS)], fill=A2 if k % 2 else (255, 200, 110, 255))
im.paste(st, (0, 0), Image.composite(st, Image.new("RGBA", (W, H)), mask).getchannel("A"))
for (x, y, rr) in ((-60, -70, 28), (70, 40, 18), (-20, 90, 22), (90, -90, 14)):  # krátery
    d.ellipse([cx + x * SS - rr * SS, cy + y * SS - rr * SS, cx + x * SS + rr * SS, cy + y * SS + rr * SS], outline=DK, width=5 * SS)
d.ellipse([cx - r, cy - r, cx + r, cy + r], outline=DK, width=8 * SS)
d.line([(cx + 120 * SS, cy - 220 * SS), (cx - 40 * SS, cy + 150 * SS)], fill=(240, 240, 240, 255), width=14 * SS)   # násada koštěte
d.polygon([(cx - 70 * SS, cy + 120 * SS), (cx - 10 * SS, cy + 150 * SS), (cx - 60 * SS, cy + 230 * SS), (cx - 150 * SS, cy + 190 * SS)], fill=(255, 120, 30, 255), outline=DK)
f = ImageFont.truetype(os.path.join(ROOT, "UI", "Fonts", "VT323-Regular.ttf"), 132 * SS)
f2 = ImageFont.truetype(os.path.join(ROOT, "UI", "Fonts", "VT323-Regular.ttf"), 46 * SS)
d.text((470 * SS, 150 * SS), "LUNAR", font=f, fill=A); d.text((470 * SS, 262 * SS), "DUST CO.", font=f, fill=A)
d.text((476 * SS, 398 * SS), "UKLÍZÍME MĚSÍC OD ROKU 2061", font=f2, fill=A2)
im.resize((1024, 512), Image.LANCZOS).save(os.path.join(ROOT, "UI", "Icons", "logo_ldc.png"))
print("LOGO_OK")
