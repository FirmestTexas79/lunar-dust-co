# Unreal: M_HitFlash = rudý záblesk po zásahu (překryvný materiál přes pavouky a stavby hnízd, LunarVisual::HitFlash).
# Neosvětlený a aditivní: model pod ním zůstane vidět, jen zrudne; okraje (Fresnel) svítí víc.
#   UnrealEditor-Cmd.exe MyProject.uproject -run=pythonscript -script="C:/dev/lunar-dust-co/Tools/import_hitflash.py"
import unreal
at = unreal.AssetToolsHelpers.get_asset_tools()
L = unreal.MaterialEditingLibrary
path = "/Game/Materials/M_HitFlash"
if unreal.EditorAssetLibrary.does_asset_exist(path):
    unreal.EditorAssetLibrary.delete_asset(path)
m = at.create_asset("M_HitFlash", "/Game/Materials", unreal.Material, unreal.MaterialFactoryNew())
m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
red = L.create_material_expression(m, unreal.MaterialExpressionConstant3Vector, -500, 0)
red.set_editor_property("constant", unreal.LinearColor(1.4, 0.06, 0.03, 1))
fr = L.create_material_expression(m, unreal.MaterialExpressionFresnel, -500, 200)
fr.set_editor_property("exponent", 2.0)
k = L.create_material_expression(m, unreal.MaterialExpressionAdd, -300, 200)
k.set_editor_property("const_b", 0.45)
L.connect_material_expressions(fr, "", k, "A")
mul = L.create_material_expression(m, unreal.MaterialExpressionMultiply, -150, 0)
L.connect_material_expressions(red, "", mul, "A")
L.connect_material_expressions(k, "", mul, "B")
L.connect_material_property(mul, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
L.recompile_material(m)
unreal.EditorAssetLibrary.save_asset(path)
unreal.log("Lunar import M_HitFlash: ok")
