# Unreal: materiál M_StarStreak pro hvězdný déšť (ALunarSkyFx): neosvětlený, aditivní, bílo-žlutý; jas každé hvězdy
# posílá kód přes PerInstanceCustomData[0] (0 = neviditelná, 1 = plná, 3 = jasný bolid).
#   "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" MyProject.uproject -run=pythonscript -script="C:/dev/lunar-dust-co/Tools/make_skyfx_materials.py"
import unreal
L = unreal.MaterialEditingLibrary
at = unreal.AssetToolsHelpers.get_asset_tools()
path = "/Game/Materials/M_StarStreak"
if unreal.EditorAssetLibrary.does_asset_exist(path):
    unreal.EditorAssetLibrary.delete_asset(path)
m = at.create_asset("M_StarStreak", "/Game/Materials", unreal.Material, unreal.MaterialFactoryNew())
m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
m.set_editor_property("two_sided", True)
m.set_editor_property("used_with_instanced_static_meshes", True)
col = L.create_material_expression(m, unreal.MaterialExpressionConstant3Vector, -600, 0)
col.set_editor_property("constant", unreal.LinearColor(4.0, 3.6, 2.6, 1))
cd = L.create_material_expression(m, unreal.MaterialExpressionPerInstanceCustomData, -600, 150)
cd.set_editor_property("data_index", 0)
mul = L.create_material_expression(m, unreal.MaterialExpressionMultiply, -300, 50)
L.connect_material_expressions(col, "", mul, "A")
L.connect_material_expressions(cd, "", mul, "B")
L.connect_material_property(mul, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
L.recompile_material(m)
unreal.EditorAssetLibrary.save_asset(path)
unreal.log("Lunar skyfx materials: ok")
