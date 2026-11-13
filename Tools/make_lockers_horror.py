# Blender: skříně v hororovém PS1 stylu - stejná geometrie a originy jako dřív (make_hideouts_blender.py: SM_HideLocker, SM_HideLockerDoor;
# make_deco_blender.py: SM_Locker), ale zapečené špinavé textury (rez, šmouhy, odřená barva, AO) a pár detailů navíc:
# rezavé stružky, škrábance po nehtech zevnitř dvířek, číslo nastříkané šablonou, rudá šmouha, utržená cedulka.
import os, math, random
_dir = os.path.dirname(os.path.abspath(__file__))
_src = open(os.path.join(_dir, "make_crew_blender.py"), encoding="utf-8").read().split("PREV = os.environ")[0]
exec(compile(_src, "crew_helpers", "exec"))
_dig = open(os.path.join(_dir, "make_dig_blender.py"), encoding="utf-8").read().split("# ---------------- MAGNET")[0]
exec(compile(_dig.split("random.seed(211)")[1], "dig_helpers", "exec"))
NEW = {"rust": ((0.11, 0.07), (0.3, 0.14, 0.06)), "blood": ((0.13, 0.07), (0.22, 0.02, 0.02))}
for k, (uv, c) in NEW.items(): CELL[k] = uv; COLS[k] = c
COLS["white"] = (0.5, 0.5, 0.46); COLS["orange"] = (0.62, 0.26, 0.05); COLS["grey"] = (0.22, 0.23, 0.24)
R = random.Random(13)
Y90 = (0, rad(90), 0); X90 = (rad(90), 0, 0)

def grime(face_x, y0, y1, z0, z1, n=8, door=False):
    for _ in range(n): box((face_x, R.uniform(y0, y1), R.uniform(z0 + 0.3, z1)), (0.006, R.uniform(0.015, 0.04), R.uniform(0.2, 0.6)), "rust")   # rezavé stružky
    for _ in range(4): box((face_x + 0.001, R.uniform(y0, y1), R.uniform(z0, z1)), (0.004, R.uniform(0.04, 0.12), 0.006), "dark", (rad(R.uniform(-30, 30)), 0, 0))   # škrábance

EXTRA = {
    "SM_HideLocker": lambda: (grime(0.405, -0.45, 0.45, 0.1, 2.2, 6), [box((-0.43, R.uniform(-0.4, 0.4), R.uniform(0.3, 1.8)), (0.006, 0.03, 0.4), "rust") for _ in range(5)],
                              box((0.0, -0.512, 1.25), (0.3, 0.004, 0.3), "dark"), box((0.0, -0.514, 1.25), (0.22, 0.004, 0.06), "white")),   # nastříkané číslo
    "SM_HideLockerDoor": lambda: (grime(0.042, 0.05, 0.85, 0.1, 2.1, 7, True),
                                  [box((-0.002, 0.3 + k * 0.05, 1.2 - k * 0.04), (0.004, 0.012, 0.35), "white", (rad(8), 0, 0)) for k in range(4)],   # rýhy po nehtech zevnitř
                                  [box((0.047, 0.62 + k * 0.03, 1.05 - k * 0.05), (0.004, 0.025, 0.12), "blood", (rad(15), 0, 0)) for k in range(4)]),  # šmouha u kliky
    "SM_Locker": lambda: (grime(0.31, -1.15, 1.15, 0.1, 1.9, 12), box((0.31, 0.75, 1.55), (0.004, 0.2, 0.12), "white", (rad(9), 0, 0)),
                          [box((0.312, -0.6 + k * 0.04, 0.8 - k * 0.06), (0.004, 0.03, 0.14), "blood", (rad(20), 0, 0)) for k in range(3)]),
    "SM_LockerOpen": lambda: (grime(0.345, -1.15, 1.15, 0.1, 1.9, 10), [box((0.346, 0.6 + k * 0.04, 0.9 - k * 0.06), (0.004, 0.03, 0.14), "blood", (rad(20), 0, 0)) for k in range(3)]),
    "SM_LockerDoor": lambda: (grime(-0.005, 0.05, 0.7, 0.1, 1.9, 5), box((-0.006, 0.37, 1.3), (0.004, 0.2, 0.1), "white", (rad(-7), 0, 0))),
}
def export(name):   # místo exportu z palety: detaily navíc a zapečení textury
    if name not in EXTRA: P.clear(); return
    EXTRA[name](); bake_export(name[3:], 256)

def run(file, start, end):
    src = open(os.path.join(_dir, file), encoding="utf-8").read()
    i = src.index(start); j = src.index(end, i) + len(end)
    exec(compile(src[i:j], file, "exec"), globals())
run("make_hideouts_blender.py", "# ---------- úkrytová skříň ----------", 'export("SM_HideLockerDoor")')
deco = open(os.path.join(_dir, "make_deco_blender.py"), encoding="utf-8").read()
k = deco.index('export("SM_Locker")'); s0 = deco.rindex("reset()", 0, k)
exec(compile("def torus(loc, R, r, col, rot=(0, 0, 0), seg=28, mseg=8):\n    bpy.ops.mesh.primitive_torus_add(major_radius=R, minor_radius=r, major_segments=seg, minor_segments=mseg, location=loc, rotation=rot)\n    return paint(bpy.context.object, col)\n" + deco[s0:k + len('export("SM_Locker")')], "deco", "exec"), globals())
run("make_locker_blender.py", "def door_face", 'export("SM_LockerDoor")')
