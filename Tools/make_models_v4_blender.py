# Blender: the depot as a rocket that grows (SM_Depot_1..3). Level 2 and 3 add boosters, a service tower, fuel tanks, containers.
# Same palette and helpers as make_models_v3_blender.py. Origin = centre of the pad on the ground, +X forward, 1 unit = 1 m.
# Run: blender -b --python make_models_v4_blender.py   (LUNAR_OUT = output folder for the FBX files, default ../Art)
import os
_src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "make_models_v3_blender.py"), encoding="utf-8").read().split("Y90 =")[0]
exec(compile(_src, "v3_helpers", "exec"))
Y90 = (0, rad(90), 0)

def rocket(x, y, r, h, z0=0.0, stripe=True):
    """Body (white), orange nose cone, blue window, orange band, three dark fins. Bottom at z0."""
    cyl((x, y, z0 + h / 2), r, h, "white", 12)
    cone((x, y, z0 + h + r * 0.9), r, 0.0, r * 1.8, "orange", 12)
    if stripe: cyl((x, y, z0 + h * 0.62), r * 1.02, h * 0.07, "orange", 12)
    box((x + r * 0.98, y, z0 + h * 0.8), (0.08, r * 0.5, r * 0.5), "blue")
    for k in range(3):
        a = rad(120 * k + 60)
        box((x + math.cos(a) * r * 1.05, y + math.sin(a) * r * 1.05, z0 + r * 1.1), (r * 0.9, 0.08, r * 2.2), "dark", (0, 0, a))
    cone((x, y, z0 - r * 0.25), r * 0.55, r * 0.8, r * 0.5, "dark", 10)

def pad(r, h=0.25):
    cyl((0, 0, h / 2), r, h, "dark", 24)
    cyl((0, 0, h + 0.01), r * 0.8, 0.03, "grey", 24)
    for k in range(8):
        a = rad(45 * k); box((math.cos(a) * r * 0.9, math.sin(a) * r * 0.9, h + 0.03), (0.4, 0.12, 0.06), "orange", (0, 0, a))

def crate(x, y, z, col="orange", s=(1.2, 0.9, 0.9), yaw=0):
    box((x, y, z + s[2] / 2), s, col, (0, 0, rad(yaw)))
    box((x, y, z + s[2] + 0.02), (s[0] * 0.9, s[1] * 0.9, 0.04), "dark", (0, 0, rad(yaw)))

def tower(x, y, h, side=0.9):
    for sx in (-1, 1):
        for sy in (-1, 1): box((x + sx * side / 2, y + sy * side / 2, h / 2), (0.1, 0.1, h), "dark")
    for k in range(1, int(h / 1.4) + 1):
        z = k * 1.4
        for s in (-1, 1):
            box((x + s * side / 2, y, z), (0.06, side, 0.06), "grey"); box((x, y + s * side / 2, z), (side, 0.06, 0.06), "grey")
    box((x, y, h + 0.1), (side + 0.3, side + 0.3, 0.2), "orange")

def tank(x, y, r, h, col="white"):
    cyl((x, y, h / 2 + 0.3), r, h, col, 12); ico((x, y, h + 0.3), (r, r, r * 0.6), col, 1)
    for a in (0, 120, 240): box((x + math.cos(rad(a)) * r * 0.8, y + math.sin(rad(a)) * r * 0.8, 0.15), (0.12, 0.12, 0.3), "dark")
    box((x, y, h * 0.5 + 0.3), (r * 2.05, 0.05, 0.12), "orange", (0, 0, 0))

# ---- level 1: small rocket on a pad, one crate and a ramp
reset(); pad(2.6); rocket(0, 0, 0.9, 5.0, 0.25)
crate(2.0, 1.2, 0.25); crate(2.0, 1.2, 1.17, "grey", (0.9, 0.7, 0.7), 20)
box((1.6, -1.4, 0.45), (1.6, 0.8, 0.4), "grey", (0, 0, rad(-10)))
export("SM_Depot_1")

# ---- level 2: bigger rocket, two boosters, service tower, fuel tanks, more crates
reset(); pad(4.2); rocket(0, 0, 1.25, 8.0, 0.25)
for s in (-1, 1): rocket(0, s * 1.7, 0.5, 4.0, 0.25, False)
tower(-2.4, 0, 8.0); box((-1.7, 0, 6.4), (1.6, 0.14, 0.14), "grey")
tank(0.5, -3.3, 0.7, 2.2); tank(1.8, -3.3, 0.7, 2.2)
for i in range(3): crate(3.0, 0.5 + i * 1.1, 0.25, "orange" if i % 2 else "grey", yaw=10 * i)
crate(3.0, 1.0, 1.17, "grey", (0.9, 0.7, 0.7)); box((2.4, 2.6, 0.45), (2.4, 0.8, 0.4), "grey")
export("SM_Depot_2")

# ---- level 3: large rocket with four boosters, gantry, fuel farm, hangar, many containers
reset(); pad(6.0); rocket(0, 0, 1.6, 11.0, 0.25)
for k in range(4):
    a = rad(45 + 90 * k); rocket(math.cos(a) * 2.2, math.sin(a) * 2.2, 0.55, 5.0, 0.25, False)
tower(-3.2, 0, 11.0, 1.2); box((-2.3, 0, 8.6), (1.9, 0.16, 0.16), "grey"); box((-2.3, 0, 5.0), (1.9, 0.16, 0.16), "grey")
for i in range(3): tank(-1.5 + i * 2.0, -5.4, 0.8, 2.6)
pipe((-1.5, -4.4, 0.8), (3.2, -4.4, 0.8), 0.1, "grey", 8)
box((5.4, 2.8, 1.6), (4.4, 3.0, 3.0), "grey"); box((5.4, 2.8, 3.15), (4.6, 3.2, 0.3), "dark"); box((7.62, 2.8, 1.1), (0.1, 2.0, 2.2), "dark"); box((7.62, 2.8, 2.7), (0.1, 3.2, 0.3), "blue")
for i in range(4): crate(4.0 + i * 1.3, -2.6, 0.25, "orange" if i % 2 else "grey", yaw=8 * i)
for i in range(3): crate(4.2 + i * 1.3, -2.6, 1.17, "white" if i % 2 else "orange", (1.0, 0.8, 0.8), 6 * i)
for k in range(4):
    a = rad(90 * k); cyl((math.cos(a) * 6.6, math.sin(a) * 6.6, 1.0), 0.07, 2.0, "dark", 6); ico((math.cos(a) * 6.6, math.sin(a) * 6.6, 2.1), (0.2, 0.2, 0.2), "orange", 1)
export("SM_Depot_3")
