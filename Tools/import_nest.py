# Unreal: stavby pavoučích hnízd z make_nest_blender.py (Art/SM_Nest*.fbx) a materiály frakce Snovačů podle jmen slotů:
#   M_NestChitin (tmavý lesklý krunýř), M_NestBone, M_NestWeb (oboustranná, slabě svítí, ať jde vidět v noci), M_NestGlow (jantarové
#   světélkování, pulzuje jako dech), M_NestFlesh, M_NestEgg (vejce svítí zevnitř, pulzují), M_NestPrey (skafandr), M_NestRock
#   (měsíční kámen kráterů), M_NestSheet (průsvitná blána, okraje světlejší).
#   "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" MyProject.uproject -run=pythonscript -script="C:/dev/lunar-dust-co/Tools/import_nest.py"
import unreal, os
ART = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Art"))
NAMES = ["SM_Nest_Hive", "SM_Nest_Eggs", "SM_Nest_Spire", "SM_Nest_Cocoon", "SM_Nest_Totem", "SM_Nest_Gate", "SM_Nest_Web",
         "SM_Nest_Carpet", "SM_Nest_Throne", "SM_Nest_Crown", "SM_NestCrater_A", "SM_NestCrater_B", "SM_NestCrater_C", "SM_NestCrater_D"]
at = unreal.AssetToolsHelpers.get_asset_tools()
L = unreal.MaterialEditingLibrary
MP = unreal.MaterialProperty


def fresh(name):
    path = "/Game/Materials/" + name
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        unreal.EditorAssetLibrary.delete_asset(path)
    return at.create_asset(name, "/Game/Materials", unreal.Material, unreal.MaterialFactoryNew()), path


def const3(m, col, x, y):
    c = L.create_material_expression(m, unreal.MaterialExpressionConstant3Vector, x, y)
    c.set_editor_property("constant", unreal.LinearColor(col[0], col[1], col[2], 1))
    return c


def scalar(m, v, x, y):
    c = L.create_material_expression(m, unreal.MaterialExpressionConstant, x, y)
    c.set_editor_property("r", v)
    return c


def pulse(m, speed, lo, x, y):
    """0..1 dech: lo + (1-lo) * (0.5 + 0.5 sin(čas * speed + posun podle polohy))."""
    t = L.create_material_expression(m, unreal.MaterialExpressionTime, x - 600, y)
    wp = L.create_material_expression(m, unreal.MaterialExpressionWorldPosition, x - 600, y + 100)
    msk = L.create_material_expression(m, unreal.MaterialExpressionComponentMask, x - 450, y + 100)
    msk.set_editor_property("r", True); msk.set_editor_property("g", False); msk.set_editor_property("b", False); msk.set_editor_property("a", False)
    L.connect_material_expressions(wp, "", msk, "")
    ph = L.create_material_expression(m, unreal.MaterialExpressionMultiply, x - 300, y + 100)
    L.connect_material_expressions(msk, "", ph, "A"); L.connect_material_expressions(scalar(m, 0.004, x - 450, y + 200), "", ph, "B")
    ts = L.create_material_expression(m, unreal.MaterialExpressionMultiply, x - 450, y)
    L.connect_material_expressions(t, "", ts, "A"); L.connect_material_expressions(scalar(m, speed, x - 600, y - 80), "", ts, "B")
    add = L.create_material_expression(m, unreal.MaterialExpressionAdd, x - 300, y)
    L.connect_material_expressions(ts, "", add, "A"); L.connect_material_expressions(ph, "", add, "B")
    sn = L.create_material_expression(m, unreal.MaterialExpressionSine, x - 200, y)
    sn.set_editor_property("period", 6.2832)
    L.connect_material_expressions(add, "", sn, "")
    a = L.create_material_expression(m, unreal.MaterialExpressionMultiply, x - 100, y)
    L.connect_material_expressions(sn, "", a, "A"); L.connect_material_expressions(scalar(m, (1 - lo) * 0.5, x - 200, y + 80), "", a, "B")
    b = L.create_material_expression(m, unreal.MaterialExpressionAdd, x, y)
    L.connect_material_expressions(a, "", b, "A"); L.connect_material_expressions(scalar(m, lo + (1 - lo) * 0.5, x - 100, y + 80), "", b, "B")
    return b


def surface(name, col, rough, emissive=None, glow_pulse=None, two_sided=False):
    m, path = fresh(name)
    m.set_editor_property("two_sided", two_sided)
    L.connect_material_property(const3(m, col, -400, 0), "", MP.MP_BASE_COLOR)
    L.connect_material_property(scalar(m, rough, -400, 150), "", MP.MP_ROUGHNESS)
    if emissive:
        e = const3(m, emissive, -400, 300)
        if glow_pulse:
            mul = L.create_material_expression(m, unreal.MaterialExpressionMultiply, -150, 300)
            L.connect_material_expressions(e, "", mul, "A"); L.connect_material_expressions(pulse(m, glow_pulse[0], glow_pulse[1], -250, 500), "", mul, "B")
            L.connect_material_property(mul, "", MP.MP_EMISSIVE_COLOR)
        else:
            L.connect_material_property(e, "", MP.MP_EMISSIVE_COLOR)
    L.recompile_material(m); unreal.EditorAssetLibrary.save_asset(path)
    return m


def sheet_mat():
    m, path = fresh("M_NestSheet")
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    m.set_editor_property("two_sided", True)
    m.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE)
    L.connect_material_property(const3(m, (0.75, 0.74, 0.78), -400, 0), "", MP.MP_BASE_COLOR)
    L.connect_material_property(scalar(m, 0.8, -400, 120), "", MP.MP_ROUGHNESS)
    L.connect_material_property(const3(m, (0.05, 0.05, 0.06), -400, 220), "", MP.MP_EMISSIVE_COLOR)
    fr = L.create_material_expression(m, unreal.MaterialExpressionFresnel, -600, 400)
    fr.set_editor_property("exponent", 2.0)
    mul = L.create_material_expression(m, unreal.MaterialExpressionMultiply, -400, 400)
    L.connect_material_expressions(fr, "", mul, "A"); L.connect_material_expressions(scalar(m, 0.45, -600, 520), "", mul, "B")
    add = L.create_material_expression(m, unreal.MaterialExpressionAdd, -200, 400)
    L.connect_material_expressions(mul, "", add, "A"); L.connect_material_expressions(scalar(m, 0.42, -400, 520), "", add, "B")
    L.connect_material_property(add, "", MP.MP_OPACITY)
    L.recompile_material(m); unreal.EditorAssetLibrary.save_asset(path)
    return m


def regolith_mat():
    """Val kráteru: barva z vertex color (uvnitř tmavé podloží, na okraji barva prachu) a jemné kolísání šumem podle polohy."""
    m, path = fresh("M_NestRegolith")
    m.set_editor_property("two_sided", True)
    vc = L.create_material_expression(m, unreal.MaterialExpressionVertexColor, -700, 0)
    nz = L.create_material_expression(m, unreal.MaterialExpressionNoise, -700, 200)
    nz.set_editor_property("scale", 0.02); nz.set_editor_property("output_min", 0.82); nz.set_editor_property("output_max", 1.06)
    mul = L.create_material_expression(m, unreal.MaterialExpressionMultiply, -400, 0)
    L.connect_material_expressions(vc, "", mul, "A"); L.connect_material_expressions(nz, "", mul, "B")
    L.connect_material_property(mul, "", MP.MP_BASE_COLOR)
    L.connect_material_property(scalar(m, 0.97, -400, 150), "", MP.MP_ROUGHNESS)
    L.connect_material_property(scalar(m, 0.2, -400, 220), "", MP.MP_SPECULAR)
    L.recompile_material(m); unreal.EditorAssetLibrary.save_asset(path)
    return m


MATS = {
    "Regolith": regolith_mat(),
    "Chitin": surface("M_NestChitin", (0.03, 0.026, 0.038), 0.25),
    "Bone": surface("M_NestBone", (0.55, 0.5, 0.4), 0.7),
    "Web": surface("M_NestWeb", (0.78, 0.78, 0.8), 0.9, (0.07, 0.07, 0.08), None, True),
    "Glow": surface("M_NestGlow", (1.0, 0.6, 0.15), 0.5, (9.0, 4.6, 0.9), (2.0, 0.35)),
    "Flesh": surface("M_NestFlesh", (0.16, 0.012, 0.018), 0.3),
    "Egg": surface("M_NestEgg", (0.55, 0.4, 0.12), 0.18, (1.6, 0.9, 0.18), (1.3, 0.45)),
    "Prey": surface("M_NestPrey", (1.0, 0.38, 0.04), 0.6),
    "Rock": surface("M_NestRock", (0.34, 0.33, 0.31), 0.95, None, None, True),   # oboustranný: val kráteru je vidět z obou stran
    "Sheet": sheet_mat(),
}

for n in NAMES:                                       # reimport přes existující asset nechává starou geometrii: nejdřív smazat
    if unreal.EditorAssetLibrary.does_asset_exist("/Game/Art/Meshes/" + n):
        unreal.EditorAssetLibrary.delete_asset("/Game/Art/Meshes/" + n)
tasks = []
for n in NAMES:
    t = unreal.AssetImportTask()
    t.filename = os.path.join(ART, n + ".fbx"); t.destination_path = "/Game/Art/Meshes"; t.destination_name = n
    t.automated = True; t.replace_existing = True; t.save = True
    o = unreal.FbxImportUI()
    o.set_editor_property("import_mesh", True); o.set_editor_property("import_materials", False)
    o.set_editor_property("import_textures", False); o.set_editor_property("import_as_skeletal", False)
    o.static_mesh_import_data.set_editor_property("combine_meshes", True)
    o.static_mesh_import_data.set_editor_property("vertex_color_import_option", unreal.VertexColorImportOption.REPLACE)  # barva valu kráteru
    t.options = o
    tasks.append(t)
at.import_asset_tasks(tasks)
for n in NAMES:
    mesh = unreal.load_asset("/Game/Art/Meshes/" + n)
    if not mesh:
        unreal.log_error("Lunar nest import %s: MISSING" % n); continue
    for i, sm in enumerate(mesh.get_editor_property("static_materials")):
        slot = str(sm.get_editor_property("material_slot_name"))
        key = next((k for k in MATS if k in slot), "Chitin")
        mesh.set_material(i, MATS[key])
    bs = mesh.get_editor_property("body_setup")          # kolize přesně podle tvaru (pod bránou jde projít, úl jde trefit)
    if bs:
        bs.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
    unreal.EditorAssetLibrary.save_loaded_asset(mesh)
unreal.log("Lunar nest import: ok")
