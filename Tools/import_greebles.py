# Unreal: technopunkové serepetičky (make_greebles_blender.py) a obal základny z geometry nodes (make_base_greebles_gn.py), M_Palette.
#   UnrealEditor-Cmd.exe MyProject.uproject -run=pythonscript -script="C:/dev/lunar-dust-co/Tools/import_greebles.py"
import unreal, os
ART = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Art"))
at = unreal.AssetToolsHelpers.get_asset_tools()
pal = unreal.load_asset("/Game/Art/Materials/M_Palette")
NAMES = ("SM_GrTank", "SM_GrBox", "SM_GrFan", "SM_GrCatwalk", "SM_GrLadder", "SM_GrMast", "SM_GrSign", "SM_BaseGreebles")
tasks = []
for n in NAMES:
    if unreal.EditorAssetLibrary.does_asset_exist("/Game/Art/Meshes/" + n):
        unreal.EditorAssetLibrary.delete_asset("/Game/Art/Meshes/" + n)
    t = unreal.AssetImportTask()
    t.filename = os.path.join(ART, n + ".fbx"); t.destination_path = "/Game/Art/Meshes"; t.destination_name = n
    t.automated = True; t.replace_existing = True; t.save = True
    o = unreal.FbxImportUI()
    o.set_editor_property("import_mesh", True); o.set_editor_property("import_materials", False)
    o.set_editor_property("import_textures", False); o.set_editor_property("import_as_skeletal", False)
    o.static_mesh_import_data.set_editor_property("combine_meshes", True)
    t.options = o
    tasks.append(t)
at.import_asset_tasks(tasks)
for n in NAMES:
    m = unreal.load_asset("/Game/Art/Meshes/" + n)
    if m:
        m.set_material(0, pal)
        unreal.EditorAssetLibrary.save_loaded_asset(m)
    unreal.log("Lunar import %s: %s" % (n, "ok" if m else "MISSING"))
