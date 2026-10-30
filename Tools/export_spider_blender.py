# Blender: export pavouka z Art/Spider_v2.blend (model upravený ručně) do FBX pro Unreal.
#   SM_Spider_Body   tělo (kápě, chobot, kusadla, chapadla, hruď, zadeček); origin na zemi pod hrudí, kouká k +X
#   SM_Spider_Eyes   oči (slot M_SpiderEye, svítí) a tmavé jamky (slot M_SpiderSocket); ve stejných souřadnicích jako tělo
#   SM_Spider_SegA/B/C  články nohy podél +X s počátkem v kloubu (délky 1,3 / 1,5 / 0,75 m); C++ je skládá a ohýbá (LunarSpider)
# Spuštění: blender -b --python export_spider_blender.py -- <Spider_v2.blend> <složka pro FBX>
import bpy, os, sys

argv = sys.argv[sys.argv.index("--") + 1:]
SRC, OUT = argv[0], argv[1]
bpy.ops.wm.open_mainfile(filepath=SRC)
scn = bpy.context.scene

def export(name, mesh, matrix):
    me = mesh.copy(); me.transform(matrix)                  # posazení objektu se zapéká do geometrie
    o = bpy.data.objects.new(name, me); scn.collection.objects.link(o)
    vl = scn.view_layers[0]
    for x in scn.objects: x.select_set(False, view_layer=vl)
    o.select_set(True, view_layer=vl); vl.objects.active = o
    with bpy.context.temp_override(scene=scn, view_layer=vl, active_object=o, selected_objects=[o]):
        bpy.ops.export_scene.fbx(filepath=os.path.join(OUT, name + ".fbx"), use_selection=True, mesh_smooth_type='FACE')
    print("MODEL_OK", name, len(me.polygons), [m.name for m in me.materials], [round(v, 2) for v in o.dimensions])

O = bpy.data.objects
export("SM_Spider_Body", O["Spider_Body"].data, O["Spider_Body"].matrix_world)
export("SM_Spider_Eyes", O["Spider_Eyes"].data, O["Spider_Eyes"].matrix_world)
for n in ("SegA", "SegB", "SegC"):
    export("SM_Spider_" + n, bpy.data.meshes["Spider_" + n], O["Spider_" + n].matrix_world)
