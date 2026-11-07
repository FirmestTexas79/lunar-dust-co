# Unreal: Bellwether a nouzová páka z make_bellwether_blender.py (Art/SM_Bell_*.fbx, Art/SM_Lever_*.fbx) a jejich materiály:
#   M_BellSkin (bledá suchá kůže, matná), M_BellRag (černé cáry, oboustranné), M_BellVoid (prázdnota: černá bez odlesku, jen nepatrně
#   fialová v hloubce), M_BellStar (chladné bílo-modré hvězdy, silně svítí), M_BellWarn (rudá výstražná lampa, pulzuje).
#   Chitin, Bone, Prey se berou z import_nest.py (M_NestChitin, M_NestBone, M_NestPrey).
#   "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" MyProject.uproject -run=pythonscript -script="C:/dev/lunar-dust-co/Tools/import_bellwether.py"
import unreal, os

ART = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Art"))
NAMES = ["SM_Bell_Stand", "SM_Bell_Crouch", "SM_Bell_Lean", "SM_Bell_Stars", "SM_Lever_Panel", "SM_Lever_Handle"]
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


def surface(name, col, rough, emissive=None, spec=None, two_sided=False, pulse=None):
    m, path = fresh(name)
    m.set_editor_property("two_sided", two_sided)
    L.connect_material_property(const3(m, col, -400, 0), "", MP.MP_BASE_COLOR)
    L.connect_material_property(scalar(m, rough, -400, 150), "", MP.MP_ROUGHNESS)
    if spec is not None:
        L.connect_material_property(scalar(m, spec, -400, 220), "", MP.MP_SPECULAR)
    if emissive:
        e = const3(m, emissive, -400, 300)
        if pulse:                                                   # rychlost a spodní hranice blikání: lo + (1-lo)*(0,5+0,5 sin(t*speed))
            t = L.create_material_expression(m, unreal.MaterialExpressionTime, -900, 500)
            ts = L.create_material_expression(m, unreal.MaterialExpressionMultiply, -750, 500)
            L.connect_material_expressions(t, "", ts, "A"); L.connect_material_expressions(scalar(m, pulse[0], -900, 600), "", ts, "B")
            sn = L.create_material_expression(m, unreal.MaterialExpressionSine, -600, 500); sn.set_editor_property("period", 6.2832)
            L.connect_material_expressions(ts, "", sn, "")
            a = L.create_material_expression(m, unreal.MaterialExpressionMultiply, -450, 500)
            L.connect_material_expressions(sn, "", a, "A"); L.connect_material_expressions(scalar(m, (1 - pulse[1]) * 0.5, -600, 600), "", a, "B")
            b = L.create_material_expression(m, unreal.MaterialExpressionAdd, -300, 500)
            L.connect_material_expressions(a, "", b, "A"); L.connect_material_expressions(scalar(m, pulse[1] + (1 - pulse[1]) * 0.5, -450, 600), "", b, "B")
            mul = L.create_material_expression(m, unreal.MaterialExpressionMultiply, -150, 300)
            L.connect_material_expressions(e, "", mul, "A"); L.connect_material_expressions(b, "", mul, "B")
            L.connect_material_property(mul, "", MP.MP_EMISSIVE_COLOR)
        else:
            L.connect_material_property(e, "", MP.MP_EMISSIVE_COLOR)
    L.recompile_material(m); unreal.EditorAssetLibrary.save_asset(path)
    return m


MATS = {
    "Skin": surface("M_BellSkin", (0.42, 0.4, 0.36), 0.88, spec=0.3),
    "Rag": surface("M_BellRag", (0.018, 0.016, 0.016), 0.95, spec=0.1, two_sided=True),
    "Void": surface("M_BellVoid", (0.0, 0.0, 0.0), 1.0, emissive=(0.004, 0.002, 0.012), spec=0.0),
    "Star": surface("M_BellStar", (0.8, 0.9, 1.0), 0.4, emissive=(14.0, 17.0, 24.0), pulse=(3.7, 0.55)),
    "Warn": surface("M_BellWarn", (1.0, 0.05, 0.02), 0.4, emissive=(6.0, 0.25, 0.08), pulse=(4.0, 0.3)),
}
for k in ("Chitin", "Bone", "Prey"):
    MATS[k] = unreal.load_asset("/Game/Materials/M_Nest" + k)

for n in NAMES:                                                     # reimport přes existující asset nechává starou geometrii: nejdřív smazat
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
    o.static_mesh_import_data.set_editor_property("auto_generate_collision", n.startswith("SM_Lever"))  # páka: E na ni míří paprskem
    t.options = o
    tasks.append(t)
at.import_asset_tasks(tasks)
for n in NAMES:
    mesh = unreal.load_asset("/Game/Art/Meshes/" + n)
    if not mesh:
        unreal.log_error("Lunar bell import %s: MISSING" % n); continue
    for i, sm in enumerate(mesh.get_editor_property("static_materials")):
        slot = str(sm.get_editor_property("material_slot_name"))
        key = next((k for k in MATS if k in slot), "Skin")
        mesh.set_material(i, MATS[key])
    unreal.EditorAssetLibrary.save_loaded_asset(mesh)
    unreal.log("Lunar bell import %s: ok slots=%d" % (n, len(mesh.get_editor_property("static_materials"))))
unreal.log("Lunar bell import: ok")
