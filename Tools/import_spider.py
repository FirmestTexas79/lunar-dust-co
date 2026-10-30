# Unreal: noční pavouk. Naimportuje Art/T_Spider.png (128x128, nejbližší filtrování bez mipmap = PS1), vytvoří materiály
# M_Spider (textura, matný, trochu vlastního svitu), M_SpiderEye (žluté svítící oči) a M_SpiderSocket (černé jamky)
# a modely SM_Spider_Body/Eyes/SegA/SegB/SegC z export_spider_blender.py.
#   "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" MyProject.uproject -run=pythonscript -script="Tools/import_spider.py"
import unreal, os
ART = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Art"))
at = unreal.AssetToolsHelpers.get_asset_tools()
L = unreal.MaterialEditingLibrary

t = unreal.AssetImportTask()
t.filename = os.path.join(ART, "T_Spider.png"); t.destination_path = "/Game/Art/Textures"; t.destination_name = "T_Spider"
t.automated = True; t.replace_existing = True; t.save = True
at.import_asset_tasks([t])
tex = unreal.load_asset("/Game/Art/Textures/T_Spider")
tex.set_editor_property("filter", unreal.TextureFilter.TF_NEAREST)
tex.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON)
tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_PIXELS2D)
unreal.EditorAssetLibrary.save_loaded_asset(tex)

def new_mat(name):
    path = "/Game/Materials/" + name
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        unreal.EditorAssetLibrary.delete_asset(path)
    return at.create_asset(name, "/Game/Materials", unreal.Material, unreal.MaterialFactoryNew()), path

m, mp = new_mat("M_Spider")
s = L.create_material_expression(m, unreal.MaterialExpressionTextureSample, -400, 0)
s.set_editor_property("texture", tex); s.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
L.connect_material_property(s, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
e = L.create_material_expression(m, unreal.MaterialExpressionMultiply, -150, 200); e.set_editor_property("const_b", 0.1)
L.connect_material_expressions(s, "RGB", e, "A"); L.connect_material_property(e, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
r = L.create_material_expression(m, unreal.MaterialExpressionConstant, -150, 350); r.set_editor_property("r", 0.85)
L.connect_material_property(r, "", unreal.MaterialProperty.MP_ROUGHNESS)
L.recompile_material(m); unreal.EditorAssetLibrary.save_asset(mp)

def flat(name, base, glow):
    mm, path = new_mat(name)
    c = L.create_material_expression(mm, unreal.MaterialExpressionConstant3Vector, -400, 0); c.set_editor_property("constant", base)
    L.connect_material_property(c, "", unreal.MaterialProperty.MP_BASE_COLOR)
    if glow > 0:
        g = L.create_material_expression(mm, unreal.MaterialExpressionMultiply, -150, 200); g.set_editor_property("const_b", glow)
        L.connect_material_expressions(c, "", g, "A"); L.connect_material_property(g, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    L.recompile_material(mm); unreal.EditorAssetLibrary.save_asset(path)
    return mm
eye = flat("M_SpiderEye", unreal.LinearColor(1.0, 0.75, 0.2, 1), 25.0)
sock = flat("M_SpiderSocket", unreal.LinearColor(0.01, 0.01, 0.012, 1), 0.0)

NAMES = ("SM_Spider_Body", "SM_Spider_Eyes", "SM_Spider_SegA", "SM_Spider_SegB", "SM_Spider_SegC")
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
    mesh = unreal.load_asset("/Game/Art/Meshes/" + n)
    if not mesh:
        unreal.log("Lunar import %s: MISSING" % n); continue
    for i, sm in enumerate(mesh.get_editor_property("static_materials")):
        slot = str(sm.get_editor_property("material_slot_name"))
        mesh.set_material(i, eye if "Eye" in slot else sock if "Socket" in slot else m)
    unreal.EditorAssetLibrary.save_loaded_asset(mesh)
    unreal.log("Lunar import %s: ok slots=%d" % (n, len(mesh.get_editor_property("static_materials"))))
