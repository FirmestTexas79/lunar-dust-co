# Unreal: výzdoba z make_deco_blender.py (SM_Deposit, SM_HoloTable, SM_Locker, SM_Vent s M_Palette; SM_HoloGlobe s M_HoloGlobe:
# neosvětlený, aditivní, svítí azurově = hologram).
#   "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" MyProject.uproject -run=pythonscript -script="C:/dev/lunar-dust-co/Tools/import_deco.py"
import unreal, os
ART = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Art"))
at = unreal.AssetToolsHelpers.get_asset_tools()
L = unreal.MaterialEditingLibrary

path = "/Game/Materials/M_HoloGlobe"
if unreal.EditorAssetLibrary.does_asset_exist(path):
    unreal.EditorAssetLibrary.delete_asset(path)
holo = at.create_asset("M_HoloGlobe", "/Game/Materials", unreal.Material, unreal.MaterialFactoryNew())
holo.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
holo.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
holo.set_editor_property("two_sided", True)
c = L.create_material_expression(holo, unreal.MaterialExpressionConstant3Vector, -300, 0)
c.set_editor_property("constant", unreal.LinearColor(0.25, 0.8, 1.6, 1))
L.connect_material_property(c, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
L.recompile_material(holo); unreal.EditorAssetLibrary.save_asset(path)

pal = unreal.load_asset("/Game/Art/Materials/M_Palette")
NAMES = ("SM_Deposit", "SM_HoloTable", "SM_HoloGlobe", "SM_Locker", "SM_Vent")
tasks = []
for n in NAMES:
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
        m.set_material(0, holo if n == "SM_HoloGlobe" else pal)
        unreal.EditorAssetLibrary.save_loaded_asset(m)
    unreal.log("Lunar import %s: %s" % (n, "ok" if m else "MISSING"))
