# Blender: skříňka za VYLEPŠENÍM, která jde otevřít (stejný vzhled jako SM_Locker z make_deco_blender.py).
#   SM_LockerOpen  trojitá skříňka (2,4 x 0,6 x 2,0 m, kouká k +X), prostřední oddíl je dutý: tmavé nitro a polička ve výšce 0,95 m
#                  (na ní hra postaví duhové tlačítko „lolxd“); oranžové rámy všech tří dvířek zůstávají na korpusu
#   SM_LockerDoor  prostřední dvířka: origin = pant (přední hrana, výška 0), deska jde od pantu k +Y
# Spuštění: LUNAR_OUT=<složka> python3 make_locker_blender.py (pip bpy) nebo blender -b --python make_locker_blender.py
import os
_src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "make_models_v3_blender.py"), encoding="utf-8").read().split("Y90 =")[0]
exec(compile(_src, "v3_helpers", "exec"))

def door_face(x0, y, closed=True):
    """Dvířka (bílá deska, klika, větrání, štítek) se středem v y; x0 = přední plocha desky."""
    box((x0 - 0.0175, y, 1.0), (0.035, 0.72, 1.88), "white")
    box((x0 + 0.01, y + 0.22, 1.15), (0.02, 0.05, 0.18), "dark")          # klika
    for j in range(4): box((x0 + 0.004, y, 0.28 + 0.06 * j), (0.01, 0.36, 0.025), "dark") # větrání dole
    box((x0 + 0.004, y, 1.55), (0.01, 0.2, 0.06), "dark")                  # štítek

# ---------- korpus ----------
reset()
for s in (-1, 1):
    box((0, s * 0.795, 1.0), (0.6, 0.81, 2.0), "grey")                    # boční oddíly (plné)
box((-0.28, 0, 1.0), (0.04, 0.78, 2.0), "grey")                           # záda prostředního oddílu
box((0, 0, 0.04), (0.6, 0.78, 0.08), "grey")                              # dno
box((0, 0, 1.96), (0.6, 0.78, 0.08), "grey")                              # strop
box((-0.255, 0, 1.0), (0.01, 0.76, 1.84), "dark")                         # tmavé nitro
for s in (-1, 1): box((0.01, s * 0.385, 1.0), (0.52, 0.01, 1.84), "dark")
box((0.01, 0, 0.085), (0.52, 0.76, 0.01), "dark")
box((0.01, 0, 1.915), (0.52, 0.76, 0.01), "dark")
box((0.01, 0, 0.95), (0.52, 0.76, 0.04), "grey")                          # polička na tlačítko
box((0.27, 0, 0.935), (0.02, 0.76, 0.02), "orange")                        # oranžová hrana poličky
for k in range(3):
    y = -0.78 + 0.78 * k
    if k != 1: door_face(0.33, y)                                          # krajní dvířka jsou pevná
    for (dy, dz, sy, sz) in ((0, 0.93, 0.74, 0.04), (0, -0.93, 0.74, 0.04), (0.35, 0, 0.04, 1.9), (-0.35, 0, 0.04, 1.9)):
        box((0.335, y + dy, 1.0 + dz), (0.02, sy, sz), "orange")           # oranžový rám
box((0, 0, 2.03), (0.64, 2.44, 0.06), "orange")
export("SM_LockerOpen")

# ---------- prostřední dvířka (pant v originu) ----------
reset()
door_face(-0.025, 0.37)
export("SM_LockerDoor")
