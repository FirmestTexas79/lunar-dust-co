# Unreal: textury z make_boards.py (tabule nad BATSIGNAL, plakáty v garáži) a materiály s parametrem textury "Tex":
#   M_Chalkboard (výchozí T_Chalk_Locked; hra přepne na T_Chalk_Ready), M_Poster (plakát; hra nastaví T_Poster_*).
#   "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" MyProject.uproject -run=pythonscript -script="C:/dev/lunar-dust-co/Tools/import_boards.py"
import unreal, os
ART = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Art"))
at = unreal.AssetToolsHelpers.get_asset_tools()
L = unreal.MaterialEditingLibrary

tex = {}
for n in ("T_Chalk_Locked", "T_Chalk_Ready", "T_Poster_HM", "T_Poster_Game", "T_Poster_Spider"):
    t = unreal.AssetImportTask()
    t.filename = os.path.join(ART, n + ".png"); t.destination_path = "/Game/Art/Textures"; t.destination_name = n
    t.automated = True; t.replace_existing = True; t.save = True
    at.import_asset_tasks([t])
    x = unreal.load_asset("/Game/Art/Textures/" + n)
    x.set_editor_property("filter", unreal.TextureFilter.TF_NEAREST)
    x.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    x.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON)
    x.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_PIXELS2D)
    unreal.EditorAssetLibrary.save_loaded_asset(x)
    tex[n] = x
    unreal.log("Lunar import %s: %s" % (n, "ok" if x else "MISSING"))

def mat(name, default, glow):
    path = "/Game/Materials/" + name
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        unreal.EditorAssetLibrary.delete_asset(path)
    m = at.create_asset(name, "/Game/Materials", unreal.Material, unreal.MaterialFactoryNew())
    s = L.create_material_expression(m, unreal.MaterialExpressionTextureSampleParameter2D, -400, 0)
    s.set_editor_property("parameter_name", "Tex"); s.set_editor_property("texture", default)
    s.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
    L.connect_material_property(s, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
    e = L.create_material_expression(m, unreal.MaterialExpressionMultiply, -150, 200); e.set_editor_property("const_b", glow)
    L.connect_material_expressions(s, "RGB", e, "A"); L.connect_material_property(e, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    r = L.create_material_expression(m, unreal.MaterialExpressionConstant, -150, 350); r.set_editor_property("r", 0.95)
    L.connect_material_property(r, "", unreal.MaterialProperty.MP_ROUGHNESS)
    L.recompile_material(m); unreal.EditorAssetLibrary.save_asset(path)
    unreal.log("Lunar import %s: ok" % name)

mat("M_Chalkboard", tex["T_Chalk_Locked"], 0.25)
mat("M_Poster", tex["T_Poster_HM"], 0.3)
