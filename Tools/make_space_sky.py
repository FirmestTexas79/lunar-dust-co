# Equirectangular space sky for the Lunar Dust Co. skydome: u = (az+pi)/2pi with az = atan2(Y, X) (Unreal), v = (pi/2 - elev)/pi.
import numpy as np
from PIL import Image
from scipy import ndimage
rng = np.random.default_rng(7)
W, H = 8192, 4096
uu = (np.arange(W) + 0.5) / W * 2 * np.pi - np.pi
vv = np.pi / 2 - (np.arange(H) + 0.5) / H * np.pi
AZ, EL = np.meshgrid(uu, vv)
D = np.stack([np.cos(EL) * np.cos(AZ), np.cos(EL) * np.sin(AZ), np.sin(EL)], -1)
img = np.zeros((H, W, 3), np.float32)

# Milky Way: band around a tilted great circle, cloudy with dust lanes
pole = np.array([np.cos(np.radians(35)) * np.cos(np.radians(-150)), np.cos(np.radians(35)) * np.sin(np.radians(-150)), np.sin(np.radians(35))])
b = np.arcsin(np.clip(D @ pole, -1, 1))
def noise(scale, seed):
    r = np.random.default_rng(seed).random((H // scale + 2, W // scale + 2)).astype(np.float32)
    return ndimage.zoom(r, scale, order=3)[:H, :W]
cloud = sum(noise(s, i) * w for i, (s, w) in enumerate([(256, .5), (64, .3), (16, .2)]))
lanes = sum(noise(s, 10 + i) * w for i, (s, w) in enumerate([(128, .6), (32, .4)]))
band = np.exp(-(b / 0.16) ** 2) * (0.45 + 0.9 * (cloud - 0.3))
band *= np.clip(1.0 - 0.45 * np.exp(-(b / 0.05) ** 2) * ndimage.gaussian_filter((lanes > 0.5).astype(np.float32), 6), 0.55, 1)
core = np.exp(-(b / 0.08) ** 2)
img += band[..., None] * np.array([0.16, 0.17, 0.30]) + (core * cloud)[..., None] * np.array([0.10, 0.08, 0.10])
img = np.clip(img, 0, None)

# stars: uniform on the sphere plus extra ones in the band; splatted as small ellipses (wider near the poles)
def stars(n, extra_band=False):
    z = rng.uniform(-1, 1, n); az = rng.uniform(-np.pi, np.pi, n)
    el = np.arcsin(z)
    if extra_band:
        keep = rng.random(n) < np.exp(-(np.arcsin(np.clip(np.stack([np.cos(el)*np.cos(az), np.cos(el)*np.sin(az), z], -1) @ pole, -1, 1)) / 0.12) ** 2)
        el, az = el[keep], az[keep]
    return el, az
for el, az in [stars(42000), stars(120000, True)]:
    mag = rng.pareto(2.2, len(el)) * 0.25 + 0.04
    col = np.array([[0.75, 0.82, 1.0], [1.0, 1.0, 1.0], [1.0, 0.92, 0.78], [1.0, 0.8, 0.65]])[rng.integers(0, 4, len(el))]
    px = (az + np.pi) / (2 * np.pi) * W; py = (np.pi / 2 - el) / np.pi * H
    for x, y, m, c, e in zip(px, py, mag, col, el):
        s = 0.55 + min(m, 3) * 0.35
        sx = s / max(np.cos(e), 0.05)
        rx, ry = int(np.ceil(sx * 2.5)), int(np.ceil(s * 2.5))
        x0, y0 = int(x), int(y)
        ys = np.arange(max(0, y0 - ry), min(H, y0 + ry + 1))
        xs = np.arange(x0 - rx, x0 + rx + 1)
        if len(ys) == 0: continue
        g = np.exp(-(((xs[None, :] + .5 - x) / sx) ** 2 + ((ys[:, None] + .5 - y) / s) ** 2) / 2)
        img[ys[:, None], xs[None, :] % W] += g[..., None] * (c * min(m, 6))

# Earth (NASA LRO Earthrise photo): low in the east (+X), gnomonic projection of the disc
src = np.asarray(Image.open('Art/earthrise_nasa_lro.png  (NASA LRO Earthrise photo, public domain)').convert('RGB')).astype(np.float32) / 255
cx, cy, R, cut = 1000.5, 535.0, 484.0, 932  # disc in the photo; rows below `cut` are the photo's moon horizon
th = np.radians(10.0); a0 = 0.0; e0 = np.radians(8.3)
c = np.array([np.cos(e0) * np.cos(a0), np.cos(e0) * np.sin(a0), np.sin(e0)])
r = np.array([-np.sin(a0), np.cos(a0), 0.0])
up = np.cross(r, c) * -1 if np.cross(r, c)[2] < 0 else np.cross(r, c)
dc = D @ c
win = dc > np.cos(th * 1.3)
X = (D @ r)[win] / dc[win]; Y = (D @ up)[win] / dc[win]
ix = cx + X / np.tan(th) * R; iy = cy - Y / np.tan(th) * R
rr = np.hypot(ix - cx, iy - cy)
samp = np.stack([ndimage.map_coordinates(src[..., k], [iy, ix], order=1, mode='nearest') for k in range(3)], -1)
alpha = np.clip(R - rr + 0.5, 0, 1) * (iy < cut)
glow = np.exp(-np.clip(rr - R, 0, None) / 18.0) * (rr > R - 1) * 0.35
sub = img[win]
sub = sub * (1 - alpha[:, None]) + samp * 1.15 * alpha[:, None] + glow[:, None] * np.array([0.35, 0.55, 1.0])
img[win] = sub

out = (np.clip(img, 0, 1) ** (1 / 1.0) * 255).astype(np.uint8)
Image.fromarray(out).save('Art/T_SpaceSky.png', optimize=True)
Image.fromarray(out).resize((2048, 1024), Image.LANCZOS).save('Art/preview.png')
print('ok')
