# Blender: přestaví nohy pavouka v hotovém .blend na hranaté články ve stylu Puppet Combo (kvádry se zkosenými hranami,
# zúžené, s "svalem" v první třetině, kloubní kostka na konci, ploché stínování). Tělo, chapadla ani póza nohou se nemění:
# přepíše se jen geometrie sdílených tvarů Spider_SegA/B/C (počátek v kloubu, článek podél +X, stejné délky 1,3 / 1,5 / 0,75 m).
# Spuštění: blender -b --python spider_boxy_legs.py -- <vstup.blend> <výstup.blend> [náhled_prefix]
import bpy, bmesh, math, os, sys
from mathutils import Vector

argv = sys.argv[sys.argv.index("--") + 1:]
SRC, DST = argv[0], argv[1]
SHOT = argv[2] if len(argv) > 2 else ""
SKIN = (0.0, 0.0, 0.75, 1.0)
bpy.ops.wm.open_mainfile(filepath=SRC)
scn = bpy.context.scene

def ring_pts(w, h):
    """Obdélník w x h (poloviny) se zkosenými rohy: 8 bodů v rovině (y = do boku, z = nahoru)."""
    c = 0.3 * min(w, h)
    return [(w, h - c), (w - c, h), (-w + c, h), (-w, h - c), (-w, -h + c), (-w + c, -h), (w - c, -h), (w, -h + c)]

def build(me, length, rings, knuckle=None, tip=False):
    """rings = [(x podíl délky, poloviční šířka, poloviční výška)]; knuckle = (poloviny kostky v kloubu na konci)."""
    bm = bmesh.new(); uv = bm.loops.layers.uv.new("UVMap")
    x0, y0, x1, y1 = SKIN
    R = []
    for (fx, w, h) in rings:
        R.append([bm.verts.new((fx * length, y, z)) for (y, z) in ring_pts(w, h)])
    n = len(R) + (1 if tip else 0)
    for i in range(len(R) - 1):
        for k in range(8):
            f = bm.faces.new((R[i][k], R[i + 1][k], R[i + 1][(k + 1) % 8], R[i][(k + 1) % 8]))
            for l, (kk, ii) in zip(f.loops, ((k, i), (k, i + 1), (k + 1, i + 1), (k + 1, i))):
                l[uv].uv = (x0 + (x1 - x0) * kk / 8, y0 + (y1 - y0) * ii / (n - 1))
    bm.faces.new(list(reversed(R[0])))                      # zadní víčko
    if tip:                                                   # hrot: všechny hrany se sbíhají do bodu
        t = bm.verts.new((length, 0, -0.01))
        for k in range(8): bm.faces.new((R[-1][k], t, R[-1][(k + 1) % 8]))
    else:
        bm.faces.new(R[-1])
    if knuckle:                                               # kloubní kostka (koleno / kotník) se zkosenými hranami
        kw, kh, kd = knuckle
        r0 = [bm.verts.new((length - kd, y, z)) for (y, z) in ring_pts(kw, kh)]
        r1 = [bm.verts.new((length + kd, y, z)) for (y, z) in ring_pts(kw * 0.8, kh * 0.8)]
        for k in range(8): bm.faces.new((r0[k], r1[k], r1[(k + 1) % 8], r0[(k + 1) % 8]))
        bm.faces.new(list(reversed(r0))); bm.faces.new(r1)
    for f in bm.faces:
        f.smooth = False
        for l in f.loops:
            if l[uv].uv.length == 0: l[uv].uv = (x0 + (x1 - x0) * 0.5, y0 + (y1 - y0) * 0.5)
    bm.normal_update(); bm.to_mesh(me); bm.free()

M = bpy.data.meshes
build(M["Spider_SegA"], 1.3, [(0.0, 0.06, 0.08), (0.06, 0.1, 0.13), (0.32, 0.11, 0.16), (0.78, 0.075, 0.11), (1.0, 0.07, 0.095)], knuckle=(0.095, 0.115, 0.075))
build(M["Spider_SegB"], 1.5, [(0.0, 0.06, 0.075), (0.07, 0.08, 0.11), (0.3, 0.075, 0.105), (0.85, 0.048, 0.065), (1.0, 0.044, 0.056)], knuckle=(0.065, 0.075, 0.05))
build(M["Spider_SegC"], 0.75, [(0.0, 0.04, 0.05), (0.2, 0.05, 0.068), (0.65, 0.03, 0.045), (0.9, 0.012, 0.02)], tip=True)
# tmavé jamky kolem očí byly moc vepředu a zakrývaly oči: posunout jejich vrcholy o 3 cm dozadu (jen materiál M_SpiderSocket)
eo = bpy.data.objects["Spider_Eyes"]
si = [i for i, m in enumerate(eo.data.materials) if m and m.name.startswith("M_SpiderSocket")]
vs = {v for p in eo.data.polygons if p.material_index in si for v in p.vertices}
for v in vs: eo.data.vertices[v].co.x -= 0.03
bpy.ops.wm.save_as_mainfile(filepath=os.path.abspath(DST))
print("BLEND_OK", DST, {m: len(M[m].polygons) for m in ("Spider_SegA", "Spider_SegB", "Spider_SegC")})

if SHOT:   # stejné náhledy jako make_spider_blender.py (noc, Cycles na CPU, 640x360)
    w = bpy.data.worlds.new("Night"); scn.world = w; w.use_nodes = True
    w.node_tree.nodes["Background"].inputs["Color"].default_value = (0.004, 0.004, 0.006, 1)
    bpy.ops.mesh.primitive_plane_add(size=60, location=(0, 0, 0)); gr = bpy.context.object
    gm = bpy.data.materials.new("Ground"); gm.use_nodes = True
    gm.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (0.32, 0.32, 0.33, 1); gr.data.materials.append(gm)
    for nm, en, rx, rz in (("Sun", 2.2, 55, -35), ("Fill", 0.35, 70, 150)):
        L = bpy.data.lights.new(nm, 'SUN'); L.energy = en; o = bpy.data.objects.new(nm, L); scn.collection.objects.link(o)
        o.rotation_euler = (math.radians(rx), 0, math.radians(rz))
    scn.render.engine = 'CYCLES'; scn.cycles.samples = 24; scn.cycles.device = 'CPU'
    scn.render.resolution_x, scn.render.resolution_y = 640, 360
    scn.view_settings.view_transform = 'Standard'
    cam = bpy.data.objects.new("Cam", bpy.data.cameras.new("Cam")); scn.collection.objects.link(cam); scn.camera = cam
    cam.data.lens = 32
    for tag, loc, look in (("front", (4.2, -2.6, 1.2), (0.2, 0, 0.9)), ("side", (0.4, -6.2, 1.6), (0, 0, 0.9)), ("leg", (2.4, -3.0, 1.3), (0.6, -1.2, 1.0))):
        cam.location = loc
        cam.rotation_euler = (Vector(look) - Vector(loc)).to_track_quat('-Z', 'Y').to_euler()
        scn.render.filepath = SHOT + "_" + tag + ".png"
        bpy.ops.render.render(write_still=True)
        print("SHOT_OK", scn.render.filepath)
