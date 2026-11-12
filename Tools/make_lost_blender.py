# Blender: ZTRÁTY A NÁLEZY - 8 předmětů předchozí posádky (SM_Lost_1..8, paleta M_Palette) a jejich ikony do panelu (UI/Icons/lost_1..8.png).
#   1 ohnutý velitelský odznak se stopami zubů   2 klíč od kapsle 7 s visačkou     3 lidský zub se štítkem „ochutnal“
#   4 ohnutá lžička se svítící plísní             5 kapesní mikrofon                 6 modrý vlas v orosoném sáčku
#   7 snubní prsten plný prachu                   8 polaroid posádky s vysokou postavou bez tváře
# Metry, origin dole uprostřed, předměty leží „lícem“ k +X (ikona se renderuje zepředu shora).
# Spuštění: LUNAR_OUT=<fbx> LUNAR_ICONS=<png> python3 make_lost_blender.py
import os, math
_src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "make_models_v3_blender.py"), encoding="utf-8").read().split("Y90 =")[0]
exec(compile(_src, "v3_helpers", "exec"))
ICONS = os.environ.get("LUNAR_ICONS", os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "UI", "Icons"))
Y90 = (0, rad(90), 0); X90 = (rad(90), 0, 0)
# barvy jen pro render ikon (export dostane jednu paletu); klíč = jméno buňky palety, „gold“, „mold“ a „hair“ se do palety mapují
REND = {"grey": (0.32, 0.33, 0.36), "dark": (0.03, 0.03, 0.035), "white": (0.85, 0.83, 0.78), "orange": (1.0, 0.38, 0.04), "blue": (0.1, 0.45, 0.95),
        "sand": (0.45, 0.42, 0.36), "gold": (0.9, 0.62, 0.15), "mold": (0.3, 1.0, 0.35), "hair": (0.15, 0.4, 1.0), "glass": (0.75, 0.85, 0.95)}
PAL = {"gold": "orange", "mold": "white", "hair": "blue", "glass": "white"}
EMIT = {"mold": 4.0}
_base_paint = paint
def paint(o, col):
    _base_paint(o, PAL.get(col, col))
    m = bpy.data.materials.get("R_" + col) or bpy.data.materials.new("R_" + col)
    m.use_nodes = True
    b = m.node_tree.nodes.get("Principled BSDF")
    c = REND[col]
    b.inputs["Base Color"].default_value = (c[0], c[1], c[2], 1)
    b.inputs["Roughness"].default_value = 0.35 if col in ("gold", "grey", "glass") else 0.7
    if col in ("gold", "grey"): b.inputs["Metallic"].default_value = 0.8
    if col == "glass": b.inputs["Alpha"].default_value = 0.35; m.blend_method = 'BLEND' if hasattr(m, "blend_method") else None
    if col in EMIT:
        b.inputs["Emission Color"].default_value = (c[0], c[1], c[2], 1); b.inputs["Emission Strength"].default_value = EMIT[col]
    o.data.materials.clear(); o.data.materials.append(m)
    return o

def torus(loc, R, r, col, rot=(0, 0, 0), seg=24):
    bpy.ops.mesh.primitive_torus_add(major_radius=R, minor_radius=r, major_segments=seg, minor_segments=8, location=loc, rotation=rot)
    return paint(bpy.context.object, col)

def icon(name):
    sc = bpy.context.scene
    try: sc.render.engine = 'CYCLES'; sc.cycles.samples = 24; sc.cycles.device = 'CPU'
    except Exception: sc.render.engine = 'BLENDER_EEVEE'
    sc.render.resolution_x = sc.render.resolution_y = 256; sc.render.film_transparent = True
    sc.render.image_settings.file_format = 'PNG'; sc.render.image_settings.color_mode = 'RGBA'
    bpy.context.view_layer.update()
    pts = [o.matrix_world @ v.co for o in P for v in o.data.vertices]
    lo = Vector((min(p.x for p in pts), min(p.y for p in pts), min(p.z for p in pts))); hi = Vector((max(p.x for p in pts), max(p.y for p in pts), max(p.z for p in pts)))
    c = (lo + hi) / 2; size = max((hi - lo).length, 0.01)
    cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam")); sc.collection.objects.link(cam); sc.camera = cam
    cam.data.type = 'ORTHO'; cam.data.ortho_scale = size * 1.05
    d = Vector((1.0, -0.55, 0.85)).normalized(); cam.location = c + d * size * 3
    cam.rotation_euler = (c - cam.location).to_track_quat('-Z', 'Y').to_euler()
    for e, s, rot in ((3.0, 2.0, (rad(50), 0, rad(30))), (1.2, 4.0, (rad(70), 0, rad(200)))):
        l = bpy.data.objects.new("sun", bpy.data.lights.new("sun", 'SUN')); l.data.energy = e; l.data.angle = rad(s); l.rotation_euler = rot; sc.collection.objects.link(l)
    w = bpy.data.worlds.new("w"); sc.world = w; w.use_nodes = True; w.node_tree.nodes["Background"].inputs[1].default_value = 0.35
    sc.render.filepath = os.path.join(ICONS, name + ".png"); bpy.ops.render.render(write_still=True)
    print("ICON_OK", name)

def finish(n):
    icon("lost_%d" % n)
    for o in list(bpy.context.scene.objects):
        if o.type in ('CAMERA', 'LIGHT'): bpy.data.objects.remove(o)
    for o in P: o.data.materials.clear()
    export("SM_Lost_%d" % n)

os.makedirs(ICONS, exist_ok=True)
# 1 odznak: osmiboký štít, ohnutý v půlce, uprostřed hvězda, okraj okousaný
reset()
for s in (-1, 1):
    bpy.ops.mesh.primitive_cylinder_add(vertices=8, radius=0.03, depth=0.004, location=(0, s * 0.012, 0.03), rotation=(rad(90) + s * rad(14), 0, 0)); o = bpy.context.object
    o.scale = (1.0, 0.55, 1.0); paint(o, "gold")
cyl((0.003, 0, 0.03), 0.011, 0.003, "grey", 5, Y90)
for k in range(5): box((0.002, -0.026 + k * 0.004, 0.056 - (k % 2) * 0.003), (0.006, 0.003, 0.005), "dark")     # stopy zubů
box((0.0, 0.0, 0.004), (0.012, 0.03, 0.006), "grey")                                                              # spona
finish(1)
# 2 klíč s visačkou 7
reset()
torus((0, 0, 0.018), 0.014, 0.004, "grey", Y90, 20)
box((0, 0.045, 0.018), (0.005, 0.05, 0.006), "grey")
for k in range(3): box((0, 0.055 + k * 0.01, 0.01), (0.005, 0.004, 0.01 - k * 0.002), "grey")
torus((0, -0.022, 0.018), 0.006, 0.0015, "grey", Y90, 12)
box((0, -0.05, 0.016), (0.003, 0.034, 0.024), "orange", (0, 0, rad(-8)))                                          # visačka
box((0.002, -0.051, 0.025), (0.002, 0.014, 0.003), "dark"); box((0.002, -0.048, 0.015), (0.002, 0.003, 0.019), "dark", (rad(-24), 0, 0))   # „7“
finish(2)
# 3 zub se štítkem
reset()
ico((0, 0, 0.022), (0.01, 0.009, 0.008), "white", 2)
for (y, t) in ((-0.004, 8), (0.004, -8)): cone((0, y, 0.01), 0.004, 0.001, 0.014, "white", 8, (0, 0, 0)).rotation_euler = (rad(180 + t), 0, 0)
pipe((0, 0.008, 0.026), (0, 0.03, 0.03), 0.0006, "dark", 5)
box((0, 0.042, 0.03), (0.002, 0.026, 0.016), "white", (0, 0, rad(10)))
for k in range(3): box((0.0015, 0.034 + k * 0.007, 0.032 - k * 0.002), (0.001, 0.005, 0.0012), "dark")              # „ochutnal“
finish(3)
# 4 lžička s plísní
reset()
box((0, 0.04, 0.008), (0.004, 0.09, 0.003), "grey", (rad(-9), 0, 0))
ico((0, -0.012, 0.006), (0.012, 0.018, 0.005), "grey", 2)
ico((0, -0.012, 0.009), (0.009, 0.014, 0.003), "mold", 2)
for k in range(5): ico((0.003 * (k % 2), -0.02 + k * 0.004, 0.012), (0.002, 0.002, 0.0025), "mold", 1)
finish(4)
# 5 mikrofon
reset()
cyl((0, 0, 0.04), 0.008, 0.08, "dark", 14)
cyl((0, 0, 0.082), 0.0095, 0.006, "blue", 14)
ico((0, 0, 0.097), (0.016, 0.016, 0.016), "grey", 2)
for k in range(4): box((0, 0, 0.088 + k * 0.006), (0.034, 0.002, 0.001), "dark", (0, 0, rad(45 * k)))
box((0.008, 0, 0.03), (0.002, 0.005, 0.012), "orange")
finish(5)
# 6 modrý vlas v orosoném sáčku
reset()
box((0, 0, 0.003), (0.003, 0.07, 0.09), "glass", (rad(90), 0, 0))
box((0, 0, 0.006), (0.0035, 0.072, 0.008), "blue", (rad(90), 0, 0)).location = (0, -0.041, 0.003)
pts = [(0.0, -0.025 + 0.007 * k, 0.006 + 0.012 * math.sin(k * 0.9) * 0.4 + 0.002 * k) for k in range(8)]
for a, b in zip(pts, pts[1:]): pipe(a, b, 0.0007, "hair", 5)
for k in range(10): ico((0.0, -0.03 + 0.007 * k, 0.01 + 0.006 * ((k * 7) % 5)), (0.0016, 0.0016, 0.0016), "white", 1)
finish(6)
# 7 snubní prsten plný prachu
reset()
torus((0, 0, 0.004), 0.011, 0.0028, "gold", (0, 0, 0), 28)
ico((0, 0, 0.004), (0.008, 0.008, 0.003), "sand", 1)
for k in range(6): ico((0.016 * math.cos(k), 0.016 * math.sin(k), 0.001), (0.002, 0.002, 0.001), "sand", 1)
finish(7)
# 8 polaroid: bílý rámeček, noční fotka, čtyři postavy a za nimi vysoká postava bez tváře
reset()
box((0, 0, 0.002), (0.088, 0.072, 0.003), "white", (0, 0, 0))
box((0.0, 0.005, 0.0038), (0.074, 0.058, 0.001), "dark")
box((0.0, 0.005, 0.0042), (0.074, 0.02, 0.0004), "sand").location = (0, -0.017, 0.0042)
for k in range(4): box((-0.02 + k * 0.012, -0.012, 0.0046), (0.005, 0.004, 0.0005), "white"); box((-0.02 + k * 0.012, -0.006, 0.0046), (0.004, 0.003, 0.0005), "white")
box((0.028, 0.008, 0.0047), (0.0035, 0.032, 0.0005), "white"); box((0.028, 0.026, 0.0047), (0.006, 0.006, 0.0005), "white")   # vysoká postava bez tváře na obzoru
box((0.0, -0.029, 0.0042), (0.05, 0.004, 0.0004), "grey")                                                       # popisek fixou
bpy.ops.object.select_all(action='DESELECT')
for o in P: o.select_set(True)
bpy.context.view_layer.objects.active = P[0]
bpy.ops.transform.rotate(value=rad(90), orient_axis='Z', center_override=(0, 0, 0))                                 # fotka „nahoru“ = nahoru na ikoně
finish(8)
