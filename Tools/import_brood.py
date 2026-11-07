# Unreal: královna a skákač z make_brood_blender.py (Art/SM_Queen_*.fbx, Art/SM_Jumper_*.fbx). Materiály se nevytvářejí,
# berou se hotové z import_nest.py (M_Nest*) a import_spider.py (M_SpiderEye) podle jmen slotů.
#   "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" MyProject.uproject -run=pythonscript -script="C:/dev/lunar-dust-co/Tools/import_brood.py"
import unreal, os
ART = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Art"))
NAMES = ["SM_%s_%s" % (k, p) for k in ("Queen", "Jumper") for p in ("Body", "SegA", "SegB", "SegC")]
MATS = {k: unreal.load_asset("/Game/Materials/M_Nest" + k) for k in ("Chitin", "Bone", "Web", "Glow", "Flesh", "Egg")}
MATS["Eye"] = unreal.load_asset("/Game/Materials/M_SpiderEye")
at = unreal.AssetToolsHelpers.get_asset_tools()
for n in NAMES:                                       # reimport přes existující asset nechával starou geometrii: nejdřív smazat
    if unreal.EditorAssetLibrary.does_asset_exist("/Game/Art/Meshes/" + n):
        unreal.EditorAssetLibrary.delete_asset("/Game/Art/Meshes/" + n)
tasks = []
for n in NAMES:
    t = unreal.AssetImportTask()
    t.filename = os.path.join(ART, n + ".fbx"); t.destination_path = "/Game/Art/Meshes"; t.destination_name = n
    t.automated = True; t.replace_existing = True; t.save = True
    o = unreal.FbxImportUI()
    o.set_editor_property("import_mesh", True); o.set_editor_property("import_materials", False)
    o.set_editor_property("import_textures", False); o.set_editor_property("import_as_skeletal", False)
    o.static_mesh_import_data.set_editor_property("combine_meshes", True)
    o.static_mesh_import_data.set_editor_property("auto_generate_collision", True)   # konvexní obal: blaster tělo trefí
    t.options = o
    tasks.append(t)
at.import_asset_tasks(tasks)
for n in NAMES:
    mesh = unreal.load_asset("/Game/Art/Meshes/" + n)
    if not mesh:
        unreal.log_error("Lunar brood import %s: MISSING" % n); continue
    for i, sm in enumerate(mesh.get_editor_property("static_materials")):
        slot = str(sm.get_editor_property("material_slot_name"))
        key = next((k for k in MATS if k in slot), "Chitin")
        mesh.set_material(i, MATS[key])
    unreal.EditorAssetLibrary.save_loaded_asset(mesh)
    unreal.log("Lunar brood import %s: ok slots=%d" % (n, len(mesh.get_editor_property("static_materials"))))
unreal.log("Lunar brood import: ok")
