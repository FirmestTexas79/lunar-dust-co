# Unreal: SM_MeteorSecret (houba z Art/SM_MeteorSecret.blend, upravená Samuelem: čepice, třeň, oči) do /Game/Art/Meshes s lesklými materiály M_MushroomCap a M_MushroomStem.
# Hra ji sama dá do pukliny velkého meteoritu (ALunarSkyFx::LandBig).
#   "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" MyProject.uproject -run=pythonscript -script="C:/dev/lunar-dust-co/Tools/import_mushroom.py"
import unreal, os
ART = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Art"))
at = unreal.AssetToolsHelpers.get_asset_tools()
L = unreal.MaterialEditingLibrary

def glossy(name, col):
    path = "/Game/Materials/" + name
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        unreal.EditorAssetLibrary.delete_asset(path)
    m = at.create_asset(name, "/Game/Materials", unreal.Material, unreal.MaterialFactoryNew())
    c = L.create_material_expression(m, unreal.MaterialExpressionConstant3Vector, -400, 0)
    c.set_editor_property("constant", unreal.LinearColor(*col))
    L.connect_material_property(c, "", unreal.MaterialProperty.MP_BASE_COLOR)
    r = L.create_material_expression(m, unreal.MaterialExpressionConstant, -400, 200)
    r.set_editor_property("r", 0.22)                      # lesklý povrch
    L.connect_material_property(r, "", unreal.MaterialProperty.MP_ROUGHNESS)
    L.recompile_material(m); unreal.EditorAssetLibrary.save_asset(path)
    return m

cap = glossy("M_MushroomCap", (0.2, 0.5, 0.1, 1))
stem = glossy("M_MushroomStem", (0.82, 0.74, 0.58, 1))
eye = glossy("M_MushroomEye", (0.01, 0.008, 0.006, 1))     # oči, které Samuel do modelu přidal
t = unreal.AssetImportTask()
t.filename = os.path.join(ART, "SM_MeteorSecret.fbx"); t.destination_path = "/Game/Art/Meshes"; t.destination_name = "SM_MeteorSecret"
t.automated = True; t.replace_existing = True; t.save = True
o = unreal.FbxImportUI()
o.set_editor_property("import_mesh", True); o.set_editor_property("import_materials", False)
o.set_editor_property("import_textures", False); o.set_editor_property("import_as_skeletal", False)
o.static_mesh_import_data.set_editor_property("combine_meshes", True)
t.options = o
at.import_asset_tasks([t])
mesh = unreal.load_asset("/Game/Art/Meshes/SM_MeteorSecret")
if mesh:
    for i, sm in enumerate(mesh.get_editor_property("static_materials")):      # podle názvu slotu z Blenderu
        n = str(sm.get_editor_property("material_slot_name"))
        mesh.set_material(i, cap if "Cap" in n else stem if "Stem" in n else eye)
    unreal.EditorAssetLibrary.save_loaded_asset(mesh)
