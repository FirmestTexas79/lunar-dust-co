# Blender: SM_Canister = kanystr na prach ve stylu Queen's Domain (hráč ho nese, jezdí po pásech jako tanker).
# Ocelový sud 50 × 70 cm s oranžovými obručemi, výstražným pruhem, průhledítkem s prachem, uchem, ventilem a štítkem LDC.
# Origin uprostřed (jako engine válec, který nahrazuje), osa +Z. Zapečený malovaný stín (Tools/paint_bake.py) do T_Canister.png 256×256.
# Spuštění: LUNAR_OUT=<složka> python3 make_canister_blender.py ; LUNAR_PREVIEW=<png> = jen náhled.
import os, math
_src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "make_crew_blender.py"), encoding="utf-8").read().split("PREV = os.environ")[0]
exec(compile(_src, "crew_helpers", "exec"))

def canister(name, ox=0.0):
    W, O, G, D, Sd = "white", "orange", "grey", "dark", "sand"
    R, H = 0.25, 0.7
    cyl((0, 0, 0), R * 0.97, H * 0.9, W, 16)                                  # plášť
    for z in (-0.3, 0.3): cyl((0, 0, z), R, 0.07, O, 16)                      # obruče nahoře a dole
    cyl((0, 0, 0.12), R * 1.005, 0.018, G, 16); cyl((0, 0, -0.12), R * 1.005, 0.018, G, 16)   # prolisy
    for k in range(16):                                                       # výstražný pruh kolem dokola: střídavě černá a oranžová
        a = rad(k * 22.5 + 11.25)
        box((math.cos(a) * R * 0.985, math.sin(a) * R * 0.985, -0.2), (0.02, 0.098, 0.055), D if k % 2 else O, (0, 0, a))
    box((R * 0.99, 0, 0.02), (0.02, 0.09, 0.22), D)                            # průhledítko: rámeček
    box((R * 1.01, 0, -0.02), (0.02, 0.06, 0.11), Sd)                          # ... prach uvnitř
    box((R * 1.01, 0, 0.075), (0.02, 0.06, 0.07), "blue")                      # ... prázdná horní část (sklo)
    box((math.cos(rad(70)) * R, math.sin(rad(70)) * R, 0.06), (0.012, 0.11, 0.07), G, (0, 0, rad(70)))   # štítek LDC
    box((math.cos(rad(70)) * R * 1.03, math.sin(rad(70)) * R * 1.03, 0.07), (0.012, 0.07, 0.02), O, (0, 0, rad(70)))
    cyl((0, 0, 0.355), R * 0.8, 0.02, G, 16)                                  # víko
    cyl((0.08, 0.06, 0.38), 0.035, 0.05, D, 10); cyl((0.08, 0.06, 0.41), 0.045, 0.02, O, 10)   # ventil s oranžovou krytkou
    for s in (-1, 1): box((-0.04, s * 0.13, 0.41), (0.03, 0.025, 0.09), G)    # nožky ucha
    box((-0.04, 0, 0.455), (0.04, 0.29, 0.03), D)                             # ucho
    cyl((-0.04, 0, 0.455), 0.022, 0.16, O, 8, (rad(90), 0, 0))                # pogumovaný úchop
    cyl((0, 0, -0.36), R * 0.85, 0.02, D, 16)                                 # patka

person = canister
CREW["Canister"] = dict(h=0.8)

PREV = os.environ.get("LUNAR_PREVIEW")
reset(); o, img = baked("Canister", 0.0, 256); o.name = "SM_Canister"
if PREV:
    show_tex(o, img)
    sc = bpy.context.scene
    c2 = o.copy(); c2.data = o.data; sc.collection.objects.link(c2); c2.location.y = 0.7; c2.rotation_euler.z = rad(180)
    sc.render.resolution_x, sc.render.resolution_y = 800, 560
    cam = bpy.data.objects.new("c", bpy.data.cameras.new("c")); sc.collection.objects.link(cam); sc.camera = cam
    cam.location = (2.0, 0.35, 0.6); cam.rotation_euler = (Vector((0, 0.35, 0.0)) - cam.location).to_track_quat('-Z', 'Y').to_euler(); cam.data.lens = 40
    for e, rot in ((2.5, (rad(55), 0, rad(20))), (0.6, (rad(70), 0, rad(160)))):
        l = bpy.data.objects.new("s", bpy.data.lights.new("s", 'SUN')); l.data.energy = e; l.rotation_euler = rot; sc.collection.objects.link(l)
    if not sc.world: sc.world = bpy.data.worlds.new("w"); sc.world.use_nodes = True
    sc.world.node_tree.nodes["Background"].inputs[0].default_value = (0.05, 0.05, 0.06, 1)
    sc.render.filepath = PREV; bpy.ops.render.render(write_still=True); print("PREVIEW_OK")
else:
    img.filepath_raw = os.path.join(OUT, "T_Canister.png"); img.file_format = 'PNG'; img.save()
    show_tex(o, img)
    bpy.ops.object.select_all(action='DESELECT'); o.select_set(True)
    bpy.ops.export_scene.fbx(filepath=os.path.join(OUT, "SM_Canister.fbx"), use_selection=True, mesh_smooth_type='FACE')
    print("MODEL_OK", o.name, len(o.data.polygons))
