# Unreal: postava do cutscény konce hry. Naimportuje Art/T_Elon.png (atlas 128x128, nejbližší filtrování bez mipmap = PS1),
# vytvoří /Game/Materials/M_Elon (textura -> barva, matný) a modely SM_Elon_Body/Head/Jaw z make_elon_blender.py s tímto materiálem.
#   "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" MyProject.uproject -run=pythonscript -script="Tools/import_elon.py"
import unreal, os
ART = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Art"))
at = unreal.AssetToolsHelpers.get_asset_tools()
L = unreal.MaterialEditingLibrary

t = unreal.AssetImportTask()
t.filename = os.path.join(ART, "T_Elon.png"); t.destination_path = "/Game/Art/Textures"; t.destination_name = "T_Elon"
t.automated = True; t.replace_existing = True; t.save = True
at.import_asset_tasks([t])
tex = unreal.load_asset("/Game/Art/Textures/T_Elon")
tex.set_editor_property("filter", unreal.TextureFilter.TF_NEAREST)
tex.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON)
tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_PIXELS2D)
unreal.EditorAssetLibrary.save_loaded_asset(tex)

path = "/Game/Materials/M_Elon"
if unreal.EditorAssetLibrary.does_asset_exist(path):
    unreal.EditorAssetLibrary.delete_asset(path)
m = at.create_asset("M_Elon", "/Game/Materials", unreal.Material, unreal.MaterialFactoryNew())
s = L.create_material_expression(m, unreal.MaterialExpressionTextureSample, -400, 0)
s.set_editor_property("texture", tex)
s.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
L.connect_material_property(s, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
e = L.create_material_expression(m, unreal.MaterialExpressionMultiply, -150, 200)  # trochu vlastního svitu, ať je vidět i ve stínu
e.set_editor_property("const_b", 0.12)
L.connect_material_expressions(s, "RGB", e, "A")
L.connect_material_property(e, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
r = L.create_material_expression(m, unreal.MaterialExpressionConstant, -150, 350); r.set_editor_property("r", 0.95)
L.connect_material_property(r, "", unreal.MaterialProperty.MP_ROUGHNESS)
L.recompile_material(m)
unreal.EditorAssetLibrary.save_asset(path)

tasks = []
for n in ("SM_Elon_Body", "SM_Elon_Head", "SM_Elon_Jaw"):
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
for n in ("SM_Elon_Body", "SM_Elon_Head", "SM_Elon_Jaw"):
    mesh = unreal.load_asset("/Game/Art/Meshes/" + n)
    if mesh:
        mesh.set_material(0, m)
        unreal.EditorAssetLibrary.save_loaded_asset(mesh)
    unreal.log("Lunar import %s: %s" % (n, "ok" if mesh else "MISSING"))
