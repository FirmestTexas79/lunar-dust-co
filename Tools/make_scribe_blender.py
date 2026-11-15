# Blender: PÍSAŘ (SM_Scribe) - levitující bledá postava s plochou pavoučí lebkou a osmi očima, dlouhé visící končetiny;
# PS1 textura T_Scribe.png zapečená jako u posádky (make_crew_blender.py). Znaky v prachu SM_Glyph_0..3 (paleta, hra je tónuje).
# Metry, origin = špičky visících nohou, obličej k +X, výška asi 3,1 m.
import os, math, random
_src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "make_crew_blender.py"), encoding="utf-8").read().split("PREV = os.environ")[0]
exec(compile(_src, "crew_helpers", "exec"))
random.seed(212)

def scribe():
    W = "white"
    # lebka: plochý krunýř, ze kterého do stran a dopředu trčí svěšené laloky (jako pavoučí hlavohruď)
    rbox((0.05, 0, 2.86), (0.62, 0.7, 0.16), W, 0.4, 2)
    for s in (-1, 1):
        seg((0.0, s * 0.2, 2.86), (-0.12, s * 0.9, 2.66), 0.24, 0.06, W, 0.4, 6)          # boční laloky
        seg((0.1, s * 0.15, 2.86), (0.45, s * 0.55, 2.7), 0.16, 0.05, W, 0.45, 6)        # přední laloky
        seg((-0.1, s * 0.1, 2.9), (-0.45, s * 0.45, 2.85), 0.15, 0.05, W, 0.4, 6)        # zadní laloky
        rbox((-0.02, s * 0.18, 2.96), (0.22, 0.16, 0.08), W, 0.45, 2)                   # hrbolky
    rbox((0.28, 0, 2.7), (0.26, 0.5, 0.22), W, 0.35, 2)                                  # „tvář“ pod krunýřem
    rbox((0.0, 0, 2.5), (0.3, 0.62, 0.3), W, 0.4, 2, taper=0.7)                           # ramena
    for i, (y, z, r) in enumerate([(-0.17, 2.72, 0.045), (-0.06, 2.7, 0.05), (0.06, 2.7, 0.05), (0.17, 2.72, 0.045),
                                   (-0.11, 2.62, 0.035), (0.0, 2.6, 0.04), (0.11, 2.62, 0.035), (0.0, 2.8, 0.03)]):
        ico((0.4, y, z), (r, r, r), "dark", 1)                               # osm očí
        ico((0.43, y, z), (r * 0.45, r * 0.45, r * 0.45), "orange", 1)         # rudý odlesk
    for k in range(7):                                                        # visící „kusadla“ a vlákna
        y = -0.21 + k * 0.07; L = 0.25 + random.random() * 0.35
        seg((0.4, y, 2.6), (0.42 + random.random() * 0.05, y, 2.6 - L), 0.018, 0.006, W, 1.0, 4)
    # páteř: tenký článkovaný sloup pod lebkou
    z = 2.6
    for k in range(6):
        seg((0.0, 0, z), (0.02 * (k % 2), 0, z - 0.32), 0.07 - k * 0.006, 0.06 - k * 0.006, W, 1.0, 5); z -= 0.32
    # dva páry paží (loket vytočený ven, předloktí dovnitř, zápěstí vysoko, dlouhé prsty dolů):
    #   horní pár od okrajů lebky, dolní (nový) pár níž z ramen, delší, s mohutným zápěstím
    def arm(s, a, e, w, r, wr, fl):
        seg(a, e, r, r * 0.75, W, 1.0, 5); ico(e, (r * 1.15,) * 3, W, 1); seg(e, w, r * 0.75, wr * 0.8, W, 1.0, 5)
        ico(w, (wr, wr, wr * 1.2), W, 1)                                                   # zápěstí
        for f in range(4):
            tip = (w[0] + 0.05 + 0.03 * f, w[1] - s * 0.05 * (f - 1.5), w[2] - fl - 0.04 * (f % 2))
            seg(w, tip, wr * 0.3, 0.004, W, 1.0, 4)
    for s in (-1, 1):
        arm(s, (0.05, s * 0.3, 2.52), (0.25, s * 0.95, 1.95), (0.32, s * 0.3, 1.6), 0.06, 0.045, 0.32)
        arm(s, (0.02, s * 0.24, 2.3), (0.12, s * 0.8, 1.3), (0.26, s * 0.22, 1.05), 0.055, 0.085, 0.42)
    # nohy: velmi dlouhé, visí, kolena mírně pokrčená
    for s in (-1, 1):
        h = (0.0, s * 0.12, 0.75); kn = (0.08, s * 0.16, 0.4)
        seg((0.0, s * 0.06, z + 0.05), h, 0.05, 0.04, W, 1.0, 5)
        seg(h, kn, 0.04, 0.032, W, 1.0, 5); seg(kn, (-0.04, s * 0.14, 0.0), 0.032, 0.012, W, 1.0, 5)

def glyph(i):
    """Klínové znaky: shluk klínků a čárek na zemi (plochý, 0,6 m)."""
    random.seed(1000 + i)
    for k in range(5 + i):
        x = random.uniform(-0.25, 0.25); y = random.uniform(-0.25, 0.25); r = random.choice((0, 45, 90, 135))
        box((x, y, 0.005), (random.uniform(0.08, 0.22), 0.025, 0.01), "blue", (0, 0, rad(r)))
        cone((x + 0.06, y, 0.006), 0.035, 0.0, 0.012, "blue", 3, (0, 0, rad(r)))

reset(); scribe()
inv = {v: k for k, v in CELL.items()}
for o in P:
    cn = inv[tuple(round(x, 2) for x in o.data.uv_layers.active.data[0].uv)]
    o.data.materials.clear(); o.data.materials.append(dirty(cn))
bpy.ops.object.select_all(action='DESELECT')
for o in P: o.select_set(True)
bpy.context.view_layer.objects.active = P[0]; bpy.ops.object.join(); o = bpy.context.object; o.name = "SM_Scribe"
bpy.ops.object.transform_apply(location=False, rotation=True, scale=True)
uv = o.data.uv_layers.new(name="T"); o.data.uv_layers.active = uv
bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT'); bpy.ops.uv.smart_project(angle_limit=rad(60), island_margin=0.03); bpy.ops.object.mode_set(mode='OBJECT')
img = bpy.data.images.new("T_Scribe", 256, 256)
for m in o.data.materials:
    t = m.node_tree.nodes.new("ShaderNodeTexImage"); t.image = img; m.node_tree.nodes.active = t
sc = bpy.context.scene; sc.render.engine = 'CYCLES'; sc.cycles.device = 'CPU'; sc.cycles.samples = 32; sc.render.bake.margin = 2
sc.render.bake.use_pass_direct = sc.render.bake.use_pass_indirect = False; sc.render.bake.use_pass_color = True
bpy.ops.object.bake(type='DIFFUSE')
import numpy as np
col = np.array(img.pixels[:]).reshape(-1, 4).copy(); bpy.ops.object.bake(type='AO')
import sys; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); import paint_bake   # styl Queen's Domain
col = paint_bake.shade(o, img, col, np.array(img.pixels[:]).reshape(-1, 4)[:, :1].copy()); img.pixels[:] = col.ravel()
o.data.uv_layers.remove(o.data.uv_layers[0])
img.filepath_raw = os.path.join(OUT, "T_Scribe.png"); img.file_format = 'PNG'; img.save()
show_tex(o, img)
PREV = os.environ.get("LUNAR_PREVIEW")
if PREV:
    cam = bpy.data.objects.new("c", bpy.data.cameras.new("c")); sc.collection.objects.link(cam); sc.camera = cam
    cam.location = (4.2, 1.6, 2.0); cam.rotation_euler = (Vector((0, 0, 1.7)) - cam.location).to_track_quat('-Z', 'Y').to_euler(); cam.data.lens = 35
    l = bpy.data.objects.new("s", bpy.data.lights.new("s", 'SUN')); l.data.energy = 2.5; l.rotation_euler = (rad(50), 0, rad(30)); sc.collection.objects.link(l)
    sc.world = bpy.data.worlds.new("w"); sc.world.use_nodes = True; sc.world.node_tree.nodes["Background"].inputs[0].default_value = (0.02, 0.02, 0.025, 1)
    sq = os.environ.get("LUNAR_ICON")   # ikona achievementu: čtverec 256, detail lebky a horních paží
    if sq: cam.location = (2.2, 0.5, 2.45); cam.rotation_euler = (Vector((0, 0, 2.25)) - cam.location).to_track_quat('-Z', 'Y').to_euler()
    sc.render.resolution_x, sc.render.resolution_y = (256, 256) if sq else (540, 720); sc.render.filepath = PREV; bpy.ops.render.render(write_still=True); print("PREVIEW_OK")
else:
    bpy.ops.object.select_all(action='DESELECT'); o.select_set(True)
    bpy.ops.export_scene.fbx(filepath=os.path.join(OUT, "SM_Scribe.fbx"), use_selection=True, mesh_smooth_type='FACE'); print("MODEL_OK SM_Scribe", len(o.data.polygons))
    for i in range(4):
        reset(); glyph(i); export("SM_Glyph_%d" % i)
