# Blender: BYTOST z oblohy (SM_Leviathan) - obří vznášející se postava jako vyrytý obrazec pod prachem: protáhlá lebka s jedním
# okem (oko je zvlášť, ve hře svítí), srpovité rohy, žebra, extrémně dlouhé paže s drápy a svazek chapadel; SM_Leviathan_Halo =
# tenká svatozář za hlavou (ve hře žlutě svítí). PS1 textura zapečená jako posádka. Metry, origin = oko, tvář k +X, tělo visí dolů (~60 m).
import os, math, random
_src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "make_crew_blender.py"), encoding="utf-8").read().split("PREV = os.environ")[0]
exec(compile(_src, "crew_helpers", "exec"))
_dig = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "make_dig_blender.py"), encoding="utf-8").read().split("# ---------------- MAGNET")[0]
exec(compile(_dig.split("random.seed(211)")[1], "dig_helpers", "exec"))   # bake_export, jag
random.seed(7)

def chain(pts, r0, r1, col, verts=6):
    n = len(pts) - 1
    for i in range(n):
        seg(pts[i], pts[i + 1], r0 + (r1 - r0) * i / n, r0 + (r1 - r0) * (i + 1) / n, col, 0.85, verts)

def creature():
    rbox((0, 0, 1.0), (2.6, 2.2, 6.5), "dark", 0.35, 3, 0.55)                       # protáhlá lebka (dole užší)
    rbox((0.9, 0, 0.0), (1.2, 1.6, 1.8), "dark", 0.4, 2)                           # očnice
    for s in (-1, 1):                                                               # srpovité rohy
        pts = [(0, s * (0.8 + 2.2 * math.sin(t * 1.5)), 3.5 + 6.5 * t - 2.0 * t * t) for t in [k / 8 for k in range(9)]]
        pts = [(x - 1.2 * (i / 8), y * (1 + i / 6), z) for i, (x, y, z) in enumerate(pts)]
        chain(pts, 0.45, 0.06, "grey")
        for k in range(3): seg((0, s * 1.0, 3.2 - k * 0.8), (-0.6, s * (2.5 + k * 0.7), 4.5 - k * 0.5), 0.15, 0.03, "grey")   # ostny v koruně
    chain([(0, 0, -2.0), (0.2, 0, -5), (0.1, 0, -9), (-0.2, 0, -13), (0, 0, -16)], 0.7, 0.45, "grey")   # krk a páteř
    for k in range(7):                                                              # žebra
        z = -6.5 - k * 1.3; w = 3.4 - k * 0.32
        for s in (-1, 1):
            chain([(0.2, s * 0.4, z), (0.9, s * w * 0.7, z - 0.4), (1.3, s * w, z - 1.1), (1.5, s * w * 0.6, z - 1.8)], 0.22, 0.12, "grey")
    rbox((0, 0, -11), (2.0, 3.6, 9.0), "dark", 0.4, 2, 0.6)                          # hruď za žebry
    rbox((0, 0, -17.5), (1.2, 1.6, 4.0), "dark", 0.4, 2)                             # úzký pas
    for s in (-1, 1):                                                               # paže: rameno, loket, předloktí, dlaň, drápy
        sh, el, wr = (0, s * 3.4, -6.5), (0.5, s * 13, -18), (2.0, s * 15, -38)
        chain([sh, el], 0.7, 0.45, "dark"); chain([el, wr], 0.45, 0.3, "dark")
        for f in range(4):
            a = (f - 1.5) * 0.35
            chain([wr, (2.2 + math.sin(a) * 2, s * (15 + math.sin(a) * 2.5), -44), (3.0 + math.sin(a) * 3, s * (15.5 + math.sin(a) * 3.5), -50)], 0.18, 0.02, "grey")
    for k in range(11):                                                             # chapadla
        x0, y0 = random.uniform(-0.6, 0.6), (k - 5) * 0.28
        ph = random.uniform(0, 6.28); L = random.uniform(32, 44)
        pts = [(x0 + 1.4 * math.sin(i * 0.5 + ph), y0 * (1 + i * 0.25) + 1.2 * math.cos(i * 0.4 + ph), -19 - L * i / 12) for i in range(13)]
        chain(pts, 0.38, 0.03, "dark" if k % 3 else "grey", 5)
    for s in (-1, 1):                                                               # roztrhané blány pod pažemi
        import bmesh; bm = bmesh.new(); rows = []
        arm = [(0, s * 3.4, -6.5), (0.5, s * 13, -18), (2.0, s * 15, -38)]
        def on_arm(t):
            if t < 0.45: u = t / 0.45; a0, a1 = arm[0], arm[1]
            else: u = (t - 0.45) / 0.55; a0, a1 = arm[1], arm[2]
            return Vector(a0).lerp(Vector(a1), u)
        for i in range(9):                                                         # blána mezi paží a bokem, dole roztřepená
            t = i / 8; A = on_arm(t); B = Vector((-0.4, s * 1.2, -7 - 24 * t))
            row = []
            for j in range(5):
                u = j / 4; P = A.lerp(B, u) + Vector((-0.8 - 0.6 * math.sin(u * 3.14), 0, 0))
                if i == 8: P.z += random.uniform(0, 7)
                row.append(bm.verts.new(P))
            rows.append(row)
        for r0, r1 in zip(rows, rows[1:]):
            for j in range(4): bm.faces.new((r0[j], r0[j + 1], r1[j + 1], r1[j]))
        me = bpy.data.meshes.new("m"); bm.to_mesh(me); o = bpy.data.objects.new("m", me); bpy.context.scene.collection.objects.link(o)
        o.modifiers.new("s", 'SOLIDIFY').thickness = 0.1; bpy.context.view_layer.objects.active = o; o.select_set(True); bpy.ops.object.modifier_apply(modifier="s")
        paint(o, "dark")

def halo():
    bpy.ops.mesh.primitive_torus_add(major_radius=18.0, minor_radius=0.22, major_segments=48, minor_segments=5, location=(-1.5, 0, -6), rotation=(0, math.pi / 2, 0))
    paint(bpy.context.object, "white")

PREV = os.environ.get("LUNAR_PREVIEW")
if PREV:
    reset(); creature(); o = bake_export("Leviathan", 256, False)
    P.clear(); halo(); h = bake_export("Leviathan_Halo", 64, False)
    sc = bpy.context.scene
    cam = bpy.data.objects.new("c", bpy.data.cameras.new("c")); sc.collection.objects.link(cam); sc.camera = cam
    cam.location = (110, 25, -25); cam.rotation_euler = (Vector((0, 0, -24)) - cam.location).to_track_quat('-Z', 'Y').to_euler(); cam.data.lens = 35
    l = bpy.data.objects.new("s", bpy.data.lights.new("s", 'SUN')); l.data.energy = 3; l.rotation_euler = (rad(60), 0, rad(30)); sc.collection.objects.link(l)
    sc.world = bpy.data.worlds.new("w"); sc.world.use_nodes = True; sc.world.node_tree.nodes["Background"].inputs[0].default_value = (0.04, 0.05, 0.08, 1)
    sc.render.resolution_x, sc.render.resolution_y = 540, 960; sc.cycles.samples = 16; sc.render.filepath = PREV; bpy.ops.render.render(write_still=True); print("PREVIEW_OK")
else:
    reset(); creature(); bake_export("Leviathan", 512)
    reset(); halo(); bake_export("Leviathan_Halo", 64)
