# Vytvoří /Game/Materials/M_MoonDust: osvětlený materiál, barva = barva vrcholu (ALunarPlanet je obarvuje podle prachu).
import unreal
at = unreal.AssetToolsHelpers.get_asset_tools()
path = "/Game/Materials/M_MoonDust"
if unreal.EditorAssetLibrary.does_asset_exist(path):
    unreal.EditorAssetLibrary.delete_asset(path)
m = at.create_asset("M_MoonDust", "/Game/Materials", unreal.Material, unreal.MaterialFactoryNew())
L = unreal.MaterialEditingLibrary
vc = L.create_material_expression(m, unreal.MaterialExpressionVertexColor, -400, 0)
L.connect_material_property(vc, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
r = L.create_material_expression(m, unreal.MaterialExpressionConstant, -400, 200)
r.set_editor_property("r", 1.0)
L.connect_material_property(r, "", unreal.MaterialProperty.MP_ROUGHNESS)
em = L.create_material_expression(m, unreal.MaterialExpressionMultiply, -200, 400)
k = L.create_material_expression(m, unreal.MaterialExpressionConstant, -400, 400)
k.set_editor_property("r", 0.10)
L.connect_material_expressions(vc, "RGB", em, "A")
L.connect_material_expressions(k, "", em, "B")
L.connect_material_property(em, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)  # slabé ambient, ať stín není úplně černý
L.recompile_material(m)
unreal.EditorAssetLibrary.save_asset(path)
unreal.log("Lunar: M_MoonDust created")
