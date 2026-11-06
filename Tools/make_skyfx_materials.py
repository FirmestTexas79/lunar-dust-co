# Unreal: materiály událostí na obloze. M_StarStreak pro hvězdný déšť (ALunarSkyFx): neosvětlený, aditivní, bílo-žlutý; jas každé hvězdy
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

# M_StormDust: prach ve vzduchu při bouři. Průsvitný, neosvětlený, pískový; okraje koule měkké (Fresnel), u země měkký
# přechod (DepthFade), průhlednost každého zrnka posílá kód přes PerInstanceCustomData[0].
path = "/Game/Materials/M_StormDust"
if unreal.EditorAssetLibrary.does_asset_exist(path):
    unreal.EditorAssetLibrary.delete_asset(path)
d = at.create_asset("M_StormDust", "/Game/Materials", unreal.Material, unreal.MaterialFactoryNew())
d.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
d.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
d.set_editor_property("used_with_instanced_static_meshes", True)
d.set_editor_property("two_sided", True)                    # hráč stojí uvnitř chuchvalce a pořád ho vidí
sand = L.create_material_expression(d, unreal.MaterialExpressionConstant3Vector, -600, -100)
sand.set_editor_property("constant", unreal.LinearColor(0.78, 0.62, 0.4, 1))
L.connect_material_property(sand, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
fr = L.create_material_expression(d, unreal.MaterialExpressionFresnel, -800, 100)
fr.set_editor_property("exponent", 1.0)
om = L.create_material_expression(d, unreal.MaterialExpressionOneMinus, -600, 100)
L.connect_material_expressions(fr, "", om, "")
cd2 = L.create_material_expression(d, unreal.MaterialExpressionPerInstanceCustomData, -600, 250)
cd2.set_editor_property("data_index", 0)
mu = L.create_material_expression(d, unreal.MaterialExpressionMultiply, -400, 150)
L.connect_material_expressions(om, "", mu, "A")
L.connect_material_expressions(cd2, "", mu, "B")
df = L.create_material_expression(d, unreal.MaterialExpressionDepthFade, -200, 150)
df.set_editor_property("fade_distance_default", 120.0)
L.connect_material_expressions(mu, "", df, "Opacity")
L.connect_material_property(df, "", unreal.MaterialProperty.MP_OPACITY)
L.recompile_material(d)
unreal.EditorAssetLibrary.save_asset(path)
unreal.log("Lunar skyfx materials: ok")
