# Blender: kupka prachu v přijímači ve stylu Queen's Domain (malovaný bake, T_DustPile.png).
# Origin dole uprostřed, průměr 1 m, výška 0,35 m (C++ ji škáluje podle kg). Hrudky, světlejší hřebínky, pár tmavých kamínků, modré jiskry.
# Spuštění: LUNAR_OUT=<složka> python3 make_dustpile_blender.py ; LUNAR_PREVIEW=<png> = jen náhled.
import os, math, random
_src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "make_crew_blender.py"), encoding="utf-8").read().split("PREV = os.environ")[0]
exec(compile(_src, "crew_helpers", "exec"))

def pile(name, ox=0.0):
    r = random.Random(5)
    H = 0.35
    def top(d): return H * max(0.0, 1 - d / 0.5)                                     # výška svahu kupky ve vzdálenosti d
    cone((0, 0, H * 0.5), 0.5, 0.05, H, "sand", 11)                                 # kužel nasypaného prachu
    cone((0.02, -0.01, H * 0.62 + 0.01), 0.27, 0.025, H * 0.56, "white", 9)   # čerstvě nasypaný světlejší vršek
    for k in range(10):                                                            # sesuvy a hrudky na svahu
        a = k * 2 * math.pi / 10 + r.uniform(-0.25, 0.25); d = r.uniform(0.22, 0.44)
        ico((math.cos(a) * d, math.sin(a) * d, top(d) + 0.03), (r.uniform(0.13, 0.19), r.uniform(0.13, 0.19), r.uniform(0.08, 0.11)), "grey" if k % 4 == 0 else "sand", 1)
    for k in range(6):                                                             # šedé kamínky
        a = r.uniform(0, 2 * math.pi); d = r.uniform(0.1, 0.46)
        ico((math.cos(a) * d, math.sin(a) * d, top(d)), (0.04, 0.035, 0.03), "grey", 1)
    for k in range(6):                                                             # modré jiskry (svítící prach)
        a = r.uniform(0, 2 * math.pi); d = r.uniform(0.05, 0.4)
        box((math.cos(a) * d, math.sin(a) * d, top(d) + 0.004), (0.03, 0.03, 0.015), "blue", (0, 0, a))

CREW["Pile"] = dict(h=0.4)
PREV = os.environ.get("LUNAR_PREVIEW")
reset()
globals()["person"] = pile; o, img = baked("Pile", 0.0, 256); o.name = "SM_DustPile"
import bmesh                                                                       # spodek pod podlahou pryč (kupa začíná na z = 0)
bm = bmesh.new(); bm.from_mesh(o.data)
for v in bm.verts: v.co.z = max(v.co.z, 0.0)
bm.to_mesh(o.data); bm.free()
if PREV:
    show_tex(o, img)
    sc = bpy.context.scene
    sc.render.resolution_x, sc.render.resolution_y = 640, 480
    cam = bpy.data.objects.new("c", bpy.data.cameras.new("c")); sc.collection.objects.link(cam); sc.camera = cam
    cam.location = (1.0, -0.75, 0.55); cam.rotation_euler = (Vector((0, 0, 0.1)) - cam.location).to_track_quat('-Z', 'Y').to_euler(); cam.data.lens = 50
    for e, rot in ((2.5, (rad(55), 0, rad(20))), (0.6, (rad(70), 0, rad(160)))):
        l = bpy.data.objects.new("s", bpy.data.lights.new("s", 'SUN')); l.data.energy = e; l.rotation_euler = rot; sc.collection.objects.link(l)
    if not sc.world: sc.world = bpy.data.worlds.new("w"); sc.world.use_nodes = True
    sc.world.node_tree.nodes["Background"].inputs[0].default_value = (0.05, 0.05, 0.06, 1)
    sc.render.filepath = PREV; bpy.ops.render.render(write_still=True); print("PREVIEW_OK")
else:
    img.filepath_raw = os.path.join(OUT, "T_DustPile.png"); img.file_format = 'PNG'; img.save()
    show_tex(o, img)
    bpy.ops.object.select_all(action='DESELECT'); o.select_set(True); bpy.context.view_layer.objects.active = o
    bpy.ops.export_scene.fbx(filepath=os.path.join(OUT, "SM_DustPile.fbx"), use_selection=True, mesh_smooth_type='FACE')
    print("MODEL_OK", o.name, len(o.data.polygons))
