# Blender: přechodová komora před předním vchodem (SM_Airlock, paleta M_Palette). Metry, +X = ven ze základny (hloubka 3,2 m),
# Y = šířka (vnitřek 2,6 m), origin = střed prahu na líci přední zdi. Vnitřní dveře jsou stávající dveře základny, vnější dveře posouvá hra.
# Kolizi (stěny, strop) staví hra z kvádrů, model je jen vzhled.
import os, math
_src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "make_models_v3_blender.py"), encoding="utf-8").read().split("Y90 =")[0]
exec(compile(_src, "v3_helpers", "exec"))
Y90 = (0, rad(90), 0); X90 = (rad(90), 0, 0)
reset()
D, W, H, T = 3.2, 2.6, 3.0, 0.2
for s in (-1, 1):
    box((D / 2, s * (W / 2 + T / 2), H / 2), (D, T, H), "grey")                                   # boční stěny
    for k in range(5): box((0.3 + k * 0.65, s * (W / 2 + T + 0.03), H / 2), (0.12, 0.06, H + 0.1), "dark")   # vnější žebra
    box((D / 2, s * (W / 2 + T + 0.06), 1.2), (D * 0.8, 0.02, 0.18), "orange")                      # pruh
    cyl((1.6, s * (W / 2 + T + 0.3), 1.1), 0.24, 2.0, "white", 14)                                   # tlakové lahve
    cyl((1.6, s * (W / 2 + T + 0.3), 2.15), 0.12, 0.12, "dark", 10)
    pipe((1.6, s * (W / 2 + T + 0.3), 2.2), (1.6, s * (W / 2 + T), 2.6), 0.04, "dark")
    for z in (0.5, 1.7): box((1.6, s * (W / 2 + T + 0.3), z), (0.55, 0.06, 0.08), "dark")            # objímky lahví
    box((D * 0.55, s * (W / 2 - 0.02), 1.5), (0.6, 0.04, 0.12), "dark")                               # štěrbina okénka (vnitřek)
    for k in range(6): box((0.35 + k * 0.5, s * (W / 2 - 0.03), 0.06), (0.4, 0.05, 0.12), "dark")     # podlahové mřížky u stěn
box((D / 2, 0, H + T / 2), (D, W + 2 * T, T), "grey")                                                # strop
for k in range(4): box((0.4 + k * 0.8, 0, H + T + 0.05), (0.1, W + 0.5, 0.1), "dark")              # žebra stropu
cyl((1.2, 0.6, H + T + 0.25), 0.35, 0.4, "grey", 14); cyl((1.2, 0.6, H + T + 0.48), 0.4, 0.06, "dark", 14)   # ventilátor tlakování
box((D / 2, 0, 0.03), (D, W, 0.06), "dark")                                                         # podlaha
for k in range(8): box((0.2 + k * 0.4, 0, 0.065), (0.06, W * 0.95, 0.01), "grey")                  # rošt
for s in (-1, 1):                                                                                    # rám vnějších dveří
    box((D - 0.1, s * (W / 2 - 0.05), H / 2), (0.25, 0.22, H), "dark")
    for k in range(7): box((D + 0.03, s * (W / 2 - 0.05), 0.3 + k * 0.4), (0.02, 0.2, 0.18), "orange", (rad(40 * s), 0, 0))   # výstražné pruhy
box((D - 0.1, 0, H - 0.2), (0.25, W, 0.4), "dark")
box((D + 0.04, 0, H - 0.2), (0.02, W * 0.6, 0.16), "orange")                                         # cedule
for s in (-1, 1): box((D + 0.03, s * 0.9, H - 0.55), (0.06, 0.16, 0.16), "dark")                     # pouzdra světel stavu
box((0.12, 0, H - 0.25), (0.25, W, 0.5), "dark")                                                     # nadpraží u základny
box((0.25, -W / 2 + 0.12, 1.25), (0.06, 0.18, 0.3), "grey"); box((0.29, -W / 2 + 0.12, 1.3), (0.02, 0.12, 0.08), "dark")   # ovladač
export("SM_Airlock")
