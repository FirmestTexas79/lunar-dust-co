# Unreal: SM_MeteorCracked (Art/SM_MeteorCracked.fbx z make_meteor_blender.py) s materiálem palety. Tajemství do pukliny:
# vlastní model naimportuj jako /Game/Art/Meshes/SM_MeteorSecret (origin dole uprostřed, 1 m = 100 cm), hra ho tam dá sama.
#   "C:\\Program Files\\Epic Games\\UE_5.8\\Engine\\Binaries\\Win64\\UnrealEditor-Cmd.exe" MyProject.uproject -run=pythonscript -script="C:/dev/lunar-dust-co/Tools/import_meteor.py"
import unreal, os
ART = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Art"))
at = unreal.AssetToolsHelpers.get_asset_tools()
t = unreal.AssetImportTask()
t.filename = os.path.join(ART, "SM_MeteorCracked.fbx"); t.destination_path = "/Game/Art/Meshes"; t.destination_name = "SM_MeteorCracked"
t.automated = True; t.replace_existing = True; t.save = True
o = unreal.FbxImportUI()
o.set_editor_property("import_mesh", True); o.set_editor_property("import_materials", False)
o.set_editor_property("import_textures", False); o.set_editor_property("import_as_skeletal", False)
o.static_mesh_import_data.set_editor_property("combine_meshes", True)
t.options = o
at.import_asset_tasks([t])
m = unreal.load_asset("/Game/Art/Meshes/SM_MeteorCracked")
if m:
    m.set_material(0, unreal.load_asset("/Game/Art/Materials/M_Palette"))
    unreal.EditorAssetLibrary.save_loaded_asset(m)
unreal.log("Lunar import SM_MeteorCracked: %s" % ("ok" if m else "MISSING"))
