# Blender: úkryty pro noc (ALunarHideSpot). Paleta M_Palette jako ostatní modely v3, metry, předek k +X, origin na zemi.
#   SM_HideLocker      nouzová úkrytová skříň 1,0 x 0,8 x 2,3 m: dutá, tmavé nitro, maják a ceduly, promáčkliny, kabel do země
#   SM_HideLockerDoor  její dvířka s větracími štěrbinami ve výšce očí; origin = pant (přední levá hrana, výška 0), deska jde k +Y
#   SM_HideCrate       převrácený nákladní kontejner 3,0 x 1,8 x 1,6 m otevřeným koncem k +X, žebrování, závěje prachu, utržené křídlo
#   SM_HideRover       převrácený vrak vozítka (kola nahoru) podepřený balvanem; pod ním je škvíra na zalezení (k +X)
# Spuštění: LUNAR_OUT=<složka> python3 make_hideouts_blender.py (pip bpy) nebo blender -b --python make_hideouts_blender.py
import os, math
_src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "make_models_v3_blender.py"), encoding="utf-8").read().split("Y90 =")[0]
exec(compile(_src, "v3_helpers", "exec"))

# ---------- úkrytová skříň ----------
reset()
W, D, H = 1.0, 0.8, 2.3
box((-D / 2 + 0.03, 0, H / 2), (0.06, W, H), "grey")                         # záda
for s in (-1, 1): box((0, s * (W / 2 - 0.03), H / 2), (D, 0.06, H), "grey")  # boky
box((0, 0, 0.05), (D, W, 0.1), "grey"); box((0, 0, H - 0.05), (D, W, 0.1), "grey")
box((-D / 2 + 0.065, 0, H / 2), (0.01, W - 0.12, H - 0.2), "dark")            # tmavé nitro
for s in (-1, 1): box((0.01, s * (W / 2 - 0.065), H / 2), (D - 0.1, 0.01, H - 0.2), "dark")
box((0.01, 0, 0.105), (D - 0.1, W - 0.12, 0.01), "dark")
for (dy, dz, sy, sz) in ((0, H / 2 - 0.04, W, 0.08), (0, -H / 2 + 0.04, W, 0.08), (W / 2 - 0.04, 0, 0.08, H), (-W / 2 + 0.04, 0, 0.08, H)):
    box((D / 2 + 0.005, dy, H / 2 + dz), (0.03, sy, sz), "orange")            # oranžový rám dvířek
box((0, 0, H + 0.04), (D + 0.08, W + 0.08, 0.08), "white")                     # stříška
cyl((0, 0, H + 0.16), 0.09, 0.16, "orange", 12)                               # maják (hra ho rozsvítí)
cyl((0, 0, H + 0.26), 0.05, 0.04, "dark", 12)
for s in (-1, 1): box((0, s * (W / 2 + 0.005), 1.6), (0.5, 0.01, 0.22), "orange")   # boční pruhy
for s in (-1, 1): box((0, s * (W / 2 + 0.008), 1.6), (0.36, 0.01, 0.08), "white")
box((0.05, -W / 2 - 0.02, 0.6), (0.18, 0.03, 0.12), "dark", (rad(8), 0, 0))     # promáčklina (ohnutý plech)
box((-0.2, W / 2 + 0.02, 1.05), (0.22, 0.03, 0.16), "grey", (rad(-11), 0, rad(6)))
for k in range(3): box((-D / 2 - 0.03, 0.25, 0.3 + 0.5 * k), (0.04, 0.08, 0.06), "dark")   # úchyty kabelu na zádech
pipe((-D / 2 - 0.05, 0.25, 1.4), (-D / 2 - 0.05, 0.25, 0.05), 0.025, "dark")
pipe((-D / 2 - 0.05, 0.25, 0.05), (-D / 2 - 0.6, 0.45, 0.0), 0.025, "dark")
for x in (-0.3, 0.3):
    for y in (-0.4, 0.4): box((x, y, 0.02), (0.14, 0.14, 0.04), "dark")       # patky
export("SM_HideLocker")

reset()                                                                        # dvířka: pant v originu, deska k +Y
dw = W - 0.1
box((0.02, dw / 2, H / 2), (0.04, dw, H - 0.16), "white")
for j in range(6): box((0.045, dw / 2, 1.48 + 0.055 * j), (0.012, dw * 0.7, 0.028), "dark")     # štěrbiny ve výšce očí
for j in range(4): box((0.045, dw / 2, 0.3 + 0.06 * j), (0.012, dw * 0.6, 0.025), "dark")       # větrání dole
box((0.05, dw - 0.12, 1.1), (0.03, 0.05, 0.2), "dark")                          # klika
box((0.045, dw / 2, 1.95), (0.01, dw * 0.55, 0.12), "orange")                  # cedule ÚKRYT (text dá hra)
box((0.046, dw / 2, 1.95), (0.01, dw * 0.5, 0.08), "white")
export("SM_HideLockerDoor")

# ---------- převrácený kontejner ----------
reset()
L, CW, CH = 3.0, 1.8, 1.6
box((0, 0, 0.06), (L, CW, 0.12), "grey")                                       # podlaha (původně bok)
box((0, 0, CH - 0.05), (L, CW, 0.1), "grey")
for s in (-1, 1): box((0, s * (CW / 2 - 0.04), CH / 2), (L, 0.08, CH), "grey")
box((-L / 2 + 0.05, 0, CH / 2), (0.1, CW, CH), "grey")                         # zadní čelo
box((0, 0, 0.125), (L - 0.2, CW - 0.2, 0.01), "dark")                           # tmavé nitro
box((-L / 2 + 0.105, 0, CH / 2), (0.01, CW - 0.2, CH - 0.2), "dark")
for s in (-1, 1): box((0, s * (CW / 2 - 0.085), CH / 2), (L - 0.2, 0.01, CH - 0.2), "dark")
box((0, 0, CH - 0.105), (L - 0.2, CW - 0.2, 0.01), "dark")
for k in range(9):                                                              # vlnitý plech: žebra zvenku
    x = -L / 2 + 0.2 + k * (L - 0.4) / 8
    for s in (-1, 1): box((x, s * (CW / 2 + 0.01), CH / 2), (0.06, 0.03, CH - 0.1), "grey")
    box((x, 0, CH + 0.01), (0.06, CW - 0.1, 0.03), "grey")
for (y, z) in ((CW / 2, 0), (-CW / 2, 0), (CW / 2, CH), (-CW / 2, CH)):
    box((L / 2 - 0.05, y, z), (0.12, 0.14, 0.14), "orange"); box((-L / 2 + 0.05, y, z), (0.12, 0.14, 0.14), "orange")   # rohové kování
for s in (-1, 1): box((0, s * (CW / 2 + 0.03), CH * 0.62), (1.6, 0.01, 0.28), "orange")           # pruh firmy
for s in (-1, 1): box((0, s * (CW / 2 + 0.035), CH * 0.62), (1.2, 0.01, 0.12), "white")
box((L / 2 + 0.35, CW / 2 + 0.3, 0.05), (0.06, 1.6, 0.1), "grey", (0, 0, rad(-50)))   # utržené křídlo dveří v prachu
box((L / 2 + 0.35, CW / 2 + 0.3, 0.12), (0.03, 1.4, 0.05), "orange", (0, 0, rad(-50)))
for (x, y, s) in ((-0.6, 0.0, 0.5), (0.3, 0.6, 0.35), (L / 2 + 0.2, -0.7, 0.45)):              # závěje prachu
    ico((x, y + (0.0 if x < L / 2 else 0), 0.0), (s * 1.6, s * 1.2, s * 0.6), "sand")
box((L / 2 - 0.02, -0.55, CH * 0.5), (0.03, 0.5, 0.06), "dark", (rad(12), 0, 0))     # díra v rohu
export("SM_HideCrate")

# ---------- převrácený vrak vozítka ----------
reset()
box((0, 0, 0.95), (2.6, 1.6, 0.35), "grey", (rad(-8), 0, 0))                    # podvozek (spodkem nahoru), opřený
box((0, 0, 0.72), (2.4, 1.4, 0.12), "dark", (rad(-8), 0, 0))                    # spodek kabiny (strop škvíry)
for x in (-0.95, 0.95):
    for s in (-1, 1):
        y = s * 0.88; z = 1.2 + (0.13 * s)
        cyl((x, y, z), 0.42, 0.28, "dark", 14, (rad(90), 0, 0))                 # kola nahoru
        cyl((x, y, z), 0.24, 0.3, "grey", 10, (rad(90), 0, 0))
    box((x, 0, 1.12), (0.12, 1.6, 0.1), "grey", (rad(-8), 0, 0))               # nápravy
box((0, 0, 1.16), (2.2, 0.18, 0.12), "grey", (rad(-8), 0, 0))                   # páteř
box((-1.45, 0, 0.75), (0.3, 1.5, 0.5), "orange", (rad(-8), 0, 0))               # nárazník
box((1.4, 0, 0.7), (0.25, 1.2, 0.35), "white", (rad(-8), 0, 0))
pipe((1.3, 0.5, 1.1), (1.9, 0.9, 1.6), 0.04, "grey")                            # utržená anténa
ico((0.4, -0.95, 0.3), (0.55, 0.45, 0.42), "grey")                              # balvan, o který se opírá
ico((-0.7, 0.95, 0.2), (0.45, 0.4, 0.3), "grey")
for (x, y, s) in ((-1.2, -0.5, 0.4), (0.9, 0.7, 0.3)): ico((x, y, 0.0), (s * 1.5, s, s * 0.5), "sand")
for x in (-1.0, 0.0, 1.0): box((x, 0.79, 0.45), (0.06, 0.04, 0.5), "grey")      # trhliny v plechu
export("SM_HideRover")
