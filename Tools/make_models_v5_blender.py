# Blender: curved conveyor cells SM_BeltCurveL / SM_BeltCurveR. Enter heading +X from the -X edge, leave through +Y (L) or -Y (R), 1 x 1 m.
# Same palette and helpers as make_models_v3_blender.py. Run: blender -b --python make_models_v5_blender.py   (LUNAR_OUT = output folder)
import os
_src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "make_models_v3_blender.py"), encoding="utf-8").read().split("Y90 =")[0]
exec(compile(_src, "v3_helpers", "exec"))

def arc_pt(r, a, s):
    return (-0.5 + r * math.cos(a), s * (0.5 + r * math.sin(a)))

def band(r, w, h, z, col, s, segs=6):
    """Arc of radius r (around the corner (-0.5, s*0.5)) built from straight boxes."""
    for i in range(segs):
        a0, a1 = rad(-90 + 90 * i / segs), rad(-90 + 90 * (i + 1) / segs)
        p0, p1 = arc_pt(r, a0, s), arc_pt(r, a1, s)
        mx, my = (p0[0] + p1[0]) / 2, (p0[1] + p1[1]) / 2
        L = math.hypot(p1[0] - p0[0], p1[1] - p0[1]) * 1.08
        yaw = math.atan2(p1[1] - p0[1], p1[0] - p0[0])
        box((mx, my, z), (L, w, h), col, (0, 0, yaw))

def curve(name, s):
    reset()
    band(0.9, 0.09, 0.26, 0.2, "orange", s); band(0.1, 0.09, 0.26, 0.2, "orange", s)
    band(0.9, 0.11, 0.03, 0.34, "dark", s); band(0.1, 0.11, 0.03, 0.34, "dark", s)
    band(0.5, 0.72, 0.06, 0.3, "dark", s)
    for a in (-80, -10):
        x, y = arc_pt(0.5, rad(a), s)
        cyl((x, y, 0.32), 0.05, 0.72, "grey", 8, (rad(90), 0, rad(a + 90) * (1 if s > 0 else -1)))
    for a in (-60, -30):
        x, y = arc_pt(0.5, rad(a), s)
        cyl((x, y, 0.335), 0.13, 0.012, "white", 3, (0, 0, s * rad(a + 90) + math.pi / 2))  # šipka po směru pohybu (hrot válce o 3 stranách je ve výchozím stavu v -Y)
    for (x, y) in ((-0.38, -0.3 * s), (0.3, 0.38 * s), (-0.2, 0.2 * s)):
        box((x, y, 0.06), (0.07, 0.07, 0.12), "dark")
    export(name)

curve("SM_BeltCurveL", 1)
curve("SM_BeltCurveR", -1)
