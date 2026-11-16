# Blender: úlomek meteoritu ve stylu Queen's Domain (leží na zemi po dopadu, hráč ho sebere).
# SM_MeteorShard = ohořelý kámen s krátery a prasklinami (malovaný bake, T_MeteorShard.png),
# SM_MeteorShardCrystal = krystaly, které z něj trčí (C++ je obarví a rozsvítí jako dřív kužel).
# Origin dole uprostřed, osa +Z. Metry: kámen asi 0,45 x 0,4 x 0,3 m, krystaly do 0,5 m.
# Spuštění: LUNAR_OUT=<složka> python3 make_meteorshard_blender.py ; LUNAR_PREVIEW=<png> = jen náhled.
import os, math, random
_src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "make_crew_blender.py"), encoding="utf-8").read().split("PREV = os.environ")[0]
exec(compile(_src, "crew_helpers", "exec"))

def rock(name, ox=0.0):
    random.seed(7)
    G, D, Sd = "grey", "dark", "sand"
    ico((0, 0, 0.13), (0.24, 0.2, 0.15), D, 1)                       # tělo: hrubý mnohostěn
    ico((0.1, 0.06, 0.2), (0.14, 0.12, 0.1), G, 1)                   # horní hrbol
    ico((-0.12, -0.05, 0.09), (0.12, 0.11, 0.09), G, 1)
    ico((0.05, -0.12, 0.08), (0.1, 0.09, 0.08), D, 1)
    for k in range(5):                                              # roztavená kůra a krátery (světlejší skvrny)
        a = k * 1.25; box((math.cos(a) * 0.2, math.sin(a) * 0.17, 0.12 + 0.05 * (k % 2)), (0.05, 0.05, 0.02), Sd, (rad(30 * k), rad(20), a))
    for k in range(3):                                              # praskliny, ze kterých září krystal
        a = 0.6 + k * 2.0; box((math.cos(a) * 0.18, math.sin(a) * 0.15, 0.17), (0.12, 0.012, 0.03), "blue", (0, rad(25), a))

def crystals(name, ox=0.0):
    for (x, y, h, tx, ty) in ((0.02, 0.02, 0.5, 8, -6), (-0.08, 0.05, 0.34, -22, 10), (0.09, -0.06, 0.28, 18, 20), (-0.02, -0.1, 0.22, -10, -25)):
        cone((x, y, 0.1 + h * 0.5), 0.055, 0.0, h, "blue", 5, (rad(tx), rad(ty), 0))

CREW["Rock"] = dict(h=0.5); CREW["Crys"] = dict(h=0.6)
PREV = os.environ.get("LUNAR_PREVIEW")
reset()
globals()["person"] = rock; o, img = baked("Rock", 0.0, 128); o.name = "SM_MeteorShard"
globals()["person"] = crystals; c, cimg = baked("Crys", 0.0, 64); c.name = "SM_MeteorShardCrystal"
if PREV:
    show_tex(o, img); show_tex(c, cimg)
    sc = bpy.context.scene
    sc.render.resolution_x, sc.render.resolution_y = 640, 480
    cam = bpy.data.objects.new("c", bpy.data.cameras.new("c")); sc.collection.objects.link(cam); sc.camera = cam
    cam.location = (1.1, -0.8, 0.7); cam.rotation_euler = (Vector((0, 0, 0.18)) - cam.location).to_track_quat('-Z', 'Y').to_euler(); cam.data.lens = 50
    for e, rot in ((2.5, (rad(55), 0, rad(20))), (0.6, (rad(70), 0, rad(160)))):
        l = bpy.data.objects.new("s", bpy.data.lights.new("s", 'SUN')); l.data.energy = e; l.rotation_euler = rot; sc.collection.objects.link(l)
    if not sc.world: sc.world = bpy.data.worlds.new("w"); sc.world.use_nodes = True
    sc.world.node_tree.nodes["Background"].inputs[0].default_value = (0.05, 0.05, 0.06, 1)
    sc.render.filepath = PREV; bpy.ops.render.render(write_still=True); print("PREVIEW_OK")
else:
    for ob, im, n in ((o, img, "MeteorShard"), (c, cimg, "MeteorShardCrystal")):
        im.filepath_raw = os.path.join(OUT, "T_" + n + ".png"); im.file_format = 'PNG'; im.save()
        show_tex(ob, im)
        bpy.ops.object.select_all(action='DESELECT'); ob.select_set(True); bpy.context.view_layer.objects.active = ob
        bpy.ops.export_scene.fbx(filepath=os.path.join(OUT, "SM_" + n + ".fbx"), use_selection=True, mesh_smooth_type='FACE')
        print("MODEL_OK", ob.name, len(ob.data.polygons))
