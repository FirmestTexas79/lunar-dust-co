# Unreal: tajný sklep a Lenka. Naimportuje textury Art/T_Lenka, T_CellarWall, T_CellarFloor, T_CellarProps (PS1: nejbližší filtrování, bez mipmap),
# vytvoří materiály M_Lenka / M_CellarWall / M_CellarFloor / M_CellarProps (textura -> barva a trochu vlastního svitu; parametr Glow ho řídí z kódu)
# a naimportuje modely z make_lenka_blender.py a make_cellar_blender.py. Sklep má složitou kolizi (je dutý).
#   "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" MyProject.uproject -run=pythonscript -script="Tools/import_cellar.py"
import unreal, os
ART = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Art"))
at = unreal.AssetToolsHelpers.get_asset_tools()
L = unreal.MaterialEditingLibrary

def texture(name):
    t = unreal.AssetImportTask()
    t.filename = os.path.join(ART, name + ".png"); t.destination_path = "/Game/Art/Textures"; t.destination_name = name
    t.automated = True; t.replace_existing = True; t.save = True
    at.import_asset_tasks([t])
    tex = unreal.load_asset("/Game/Art/Textures/" + name)
    tex.set_editor_property("filter", unreal.TextureFilter.TF_NEAREST)
    tex.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON)
    tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_PIXELS2D)
    tex.set_editor_property("srgb", True)
    unreal.EditorAssetLibrary.save_loaded_asset(tex)
    return tex

def material(name, tex, glow):
    path = "/Game/Materials/" + name
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        unreal.EditorAssetLibrary.delete_asset(path)
    m = at.create_asset(name, "/Game/Materials", unreal.Material, unreal.MaterialFactoryNew())
    s = L.create_material_expression(m, unreal.MaterialExpressionTextureSample, -500, 0)
    s.set_editor_property("texture", tex)
    s.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
    L.connect_material_property(s, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
    g = L.create_material_expression(m, unreal.MaterialExpressionScalarParameter, -500, 300)
    g.set_editor_property("parameter_name", "Glow"); g.set_editor_property("default_value", glow)
    e = L.create_material_expression(m, unreal.MaterialExpressionMultiply, -200, 150)
    L.connect_material_expressions(s, "RGB", e, "A")
    L.connect_material_expressions(g, "", e, "B")
    L.connect_material_property(e, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    r = L.create_material_expression(m, unreal.MaterialExpressionConstant, -200, 350); r.set_editor_property("r", 0.95)
    L.connect_material_property(r, "", unreal.MaterialProperty.MP_ROUGHNESS)
    L.recompile_material(m)
    unreal.EditorAssetLibrary.save_asset(path)
    return m

mats = {}
for tn, mn, glow in (("T_Lenka", "M_Lenka", 0.22), ("T_CellarWall", "M_CellarWall", 0.30), ("T_CellarFloor", "M_CellarFloor", 0.30), ("T_CellarProps", "M_CellarProps", 0.38)):
    mats[mn] = material(mn, texture(tn), glow)

MESHES = (("SM_Lenka_Body", "M_Lenka", False), ("SM_Lenka_Torso", "M_Lenka", False), ("SM_Lenka_Head", "M_Lenka", False),
          ("SM_Cellar_Walls", "M_CellarWall", True), ("SM_Cellar_Floor", "M_CellarFloor", True), ("SM_Cellar_Props", "M_CellarProps", True))
tasks = []
for n, mn, solid in MESHES:
    t = unreal.AssetImportTask()
    t.filename = os.path.join(ART, n + ".fbx"); t.destination_path = "/Game/Art/Meshes"; t.destination_name = n
    t.automated = True; t.replace_existing = True; t.save = True
    o = unreal.FbxImportUI()
    o.set_editor_property("import_mesh", True); o.set_editor_property("import_materials", False)
    o.set_editor_property("import_textures", False); o.set_editor_property("import_as_skeletal", False)
    o.static_mesh_import_data.set_editor_property("combine_meshes", True)
    o.static_mesh_import_data.set_editor_property("auto_generate_collision", not solid)
    t.options = o
    tasks.append(t)
at.import_asset_tasks(tasks)
for n, mn, solid in MESHES:
    mesh = unreal.load_asset("/Game/Art/Meshes/" + n)
    if mesh:
        mesh.set_material(0, mats[mn])
        if solid:
            bs = mesh.get_editor_property("body_setup")
            bs.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
        unreal.EditorAssetLibrary.save_loaded_asset(mesh)
    unreal.log("Lunar import %s: %s" % (n, "ok" if mesh else "MISSING"))
