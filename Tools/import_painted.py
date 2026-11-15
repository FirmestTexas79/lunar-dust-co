# Unreal: modely z paint_slots_blender.py (hnízda, Bellwether, páka). T_<N> (malovaná barva), volitelně T_<N>_E (maska svitu v barvě
# svitu: vejce, jantarové světélkování, výstražná lampa) -> M_<N>: barva + slabý vlastní svit + maska × 5 × pulz (dech).
# Sloty: Painted -> M_<N>; Sheet/Regolith -> M_NestSheet/M_NestRegolith; Void/Star -> M_BellVoid/M_BellStar. Hnízda: přesná kolize. Houba (MeteorSecret): lesklá.
#   LUNAR_ONLY=Nest_Hive,... UnrealEditor-Cmd.exe MyProject.uproject -run=pythonscript -script=".../Tools/import_painted.py"
import unreal, os
ART = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Art"))
at = unreal.AssetToolsHelpers.get_asset_tools(); L = unreal.MaterialEditingLibrary
ONLY = os.environ.get("LUNAR_ONLY", "")
KEEP = {"Sheet": "/Game/Materials/M_NestSheet", "Regolith": "/Game/Materials/M_NestRegolith", "Void": "/Game/Materials/M_BellVoid", "Star": "/Game/Materials/M_BellStar"}

def tex(n):
    p = os.path.join(ART, n + ".png")
    if not os.path.exists(p): return None
    t = unreal.AssetImportTask(); t.filename = p; t.destination_path = "/Game/Art/Textures"; t.destination_name = n
    t.automated = True; t.replace_existing = True; t.save = True; at.import_asset_tasks([t])
    x = unreal.load_asset("/Game/Art/Textures/" + n)
    x.set_editor_property("filter", unreal.TextureFilter.TF_NEAREST)
    x.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    x.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON)
    x.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_PIXELS2D)
    unreal.EditorAssetLibrary.save_loaded_asset(x); return x

for N in [x for x in ONLY.split(",") if x]:
    base, glow = tex("T_" + N), tex("T_" + N + "_E")
    path = "/Game/Materials/M_" + N
    if unreal.EditorAssetLibrary.does_asset_exist(path): unreal.EditorAssetLibrary.delete_asset(path)
    m = at.create_asset("M_" + N, "/Game/Materials", unreal.Material, unreal.MaterialFactoryNew())
    s = L.create_material_expression(m, unreal.MaterialExpressionTextureSample, -600, 0); s.set_editor_property("texture", base)
    L.connect_material_property(s, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
    e = L.create_material_expression(m, unreal.MaterialExpressionMultiply, -350, 200); e.set_editor_property("const_b", 0.14)
    L.connect_material_expressions(s, "RGB", e, "A")
    em = e
    if glow:
        g = L.create_material_expression(m, unreal.MaterialExpressionTextureSample, -600, 400); g.set_editor_property("texture", glow)
        tm = L.create_material_expression(m, unreal.MaterialExpressionTime, -800, 600)
        cu = L.create_material_expression(m, unreal.MaterialExpressionCustom, -350, 450)
        cu.set_editor_property("code", "return G * 5.0 * (0.62 + 0.38 * sin(T * 1.6));"); cu.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
        ins = []
        for nm in ("G", "T"):
            ci = unreal.CustomInput(); ci.set_editor_property("input_name", nm); ins.append(ci)
        cu.set_editor_property("inputs", ins)
        L.connect_material_expressions(g, "RGB", cu, "G"); L.connect_material_expressions(tm, "", cu, "T")
        em = L.create_material_expression(m, unreal.MaterialExpressionAdd, -150, 300)
        L.connect_material_expressions(e, "", em, "A"); L.connect_material_expressions(cu, "", em, "B")
    L.connect_material_property(em, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    r = L.create_material_expression(m, unreal.MaterialExpressionConstant, -150, 500); r.set_editor_property("r", 0.22 if N == "MeteorSecret" else 0.8)  # houba zůstává lesklá
    L.connect_material_property(r, "", unreal.MaterialProperty.MP_ROUGHNESS)
    L.recompile_material(m); unreal.EditorAssetLibrary.save_asset(path)
    n = "SM_" + N
    if unreal.EditorAssetLibrary.does_asset_exist("/Game/Art/Meshes/" + n): unreal.EditorAssetLibrary.delete_asset("/Game/Art/Meshes/" + n)
    t = unreal.AssetImportTask(); t.filename = os.path.join(ART, n + ".fbx"); t.destination_path = "/Game/Art/Meshes"; t.destination_name = n
    t.automated = True; t.replace_existing = True; t.save = True
    o = unreal.FbxImportUI()
    o.set_editor_property("import_mesh", True); o.set_editor_property("import_materials", False)
    o.set_editor_property("import_textures", False); o.set_editor_property("import_as_skeletal", False)
    o.static_mesh_import_data.set_editor_property("combine_meshes", True)
    o.static_mesh_import_data.set_editor_property("vertex_color_import_option", unreal.VertexColorImportOption.REPLACE)
    t.options = o; at.import_asset_tasks([t])
    mesh = unreal.load_asset("/Game/Art/Meshes/" + n)
    if not mesh: unreal.log("Lunar painted %s: MISSING" % n); continue
    for i, sm in enumerate(mesh.get_editor_property("static_materials")):
        slot = str(sm.get_editor_property("material_slot_name"))
        k = next((k for k in KEEP if k in slot), None)
        mesh.set_material(i, unreal.load_asset(KEEP[k]) if k else m)
    if N.startswith("Nest"):
        bs = mesh.get_editor_property("body_setup")
        if bs: bs.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
    unreal.EditorAssetLibrary.save_loaded_asset(mesh)
    unreal.log("Lunar painted %s: ok slots=%d glow=%d" % (n, len(mesh.get_editor_property("static_materials")), 1 if glow else 0))
