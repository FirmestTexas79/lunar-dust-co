# Unreal: modely noční obrany z make_towers_blender.py (Art/*.fbx) s materiálem palety + M_LightBeam (kužel světla reflektoru).
#   "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" MyProject.uproject -run=pythonscript -script="C:/dev/lunar-dust-co/Tools/import_towers.py"
import unreal, os
ART = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Art"))
NAMES = ["SM_TowerAgile_Base", "SM_TowerAgile_Head", "SM_TowerHeavy_Base", "SM_TowerHeavy_Head",
         "SM_Searchlight_Base", "SM_Searchlight_Head", "SM_AmmoDepot", "SM_Chitin"]
at = unreal.AssetToolsHelpers.get_asset_tools()
pal = unreal.load_asset("/Game/Art/Materials/M_Palette")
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
        m.set_material(0, pal)
        unreal.EditorAssetLibrary.save_loaded_asset(m)
    unreal.log("Lunar import %s: %s" % (n, "ok" if m else "MISSING"))

# M_LightBeam: aditivní neosvětlený kužel; barva a síla přes parametry (Color, Opacity), okraje měkké (Fresnel), u země DepthFade.
L = unreal.MaterialEditingLibrary
path = "/Game/Materials/M_LightBeam"
if unreal.EditorAssetLibrary.does_asset_exist(path):
    unreal.EditorAssetLibrary.delete_asset(path)
b = at.create_asset("M_LightBeam", "/Game/Materials", unreal.Material, unreal.MaterialFactoryNew())
b.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
b.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
b.set_editor_property("two_sided", True)
col = L.create_material_expression(b, unreal.MaterialExpressionVectorParameter, -900, -100)
col.set_editor_property("parameter_name", "Color")
col.set_editor_property("default_value", unreal.LinearColor(1.0, 0.92, 0.7, 1))
op = L.create_material_expression(b, unreal.MaterialExpressionScalarParameter, -900, 100)
op.set_editor_property("parameter_name", "Opacity")
op.set_editor_property("default_value", 0.25)
fr = L.create_material_expression(b, unreal.MaterialExpressionFresnel, -900, 250)
fr.set_editor_property("exponent", 1.5)
om = L.create_material_expression(b, unreal.MaterialExpressionOneMinus, -700, 250)
L.connect_material_expressions(fr, "", om, "")
m1 = L.create_material_expression(b, unreal.MaterialExpressionMultiply, -500, 150)
L.connect_material_expressions(op, "", m1, "A")
L.connect_material_expressions(om, "", m1, "B")
df = L.create_material_expression(b, unreal.MaterialExpressionDepthFade, -320, 150)
df.set_editor_property("fade_distance_default", 150.0)
L.connect_material_expressions(m1, "", df, "Opacity")
m2 = L.create_material_expression(b, unreal.MaterialExpressionMultiply, -150, 0)
L.connect_material_expressions(col, "", m2, "A")
L.connect_material_expressions(df, "", m2, "B")
L.connect_material_property(m2, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
L.recompile_material(b)
unreal.EditorAssetLibrary.save_asset(path)
unreal.log("Lunar towers import: ok")
