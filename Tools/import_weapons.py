# Unreal: zbraně z make_weapons_blender.py (Art/SM_Wpn_*.fbx) a jejich materiály M_GunWhite (bílý plast), M_GunMetal (ošoupaný kov),
# M_GunRust (rez). Prey/Chitin/Glow z import_nest.py, Star z import_bellwether.py.
#   "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" MyProject.uproject -run=pythonscript -script="C:/dev/lunar-dust-co/Tools/import_weapons.py"
import unreal, os

ART = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Art"))
NAMES = ["SM_Wpn_Crowbar", "SM_Wpn_Pistol", "SM_Wpn_Rifle"]
at = unreal.AssetToolsHelpers.get_asset_tools()
L = unreal.MaterialEditingLibrary
MP = unreal.MaterialProperty


def surface(name, col, rough, metal=0.0):
    path = "/Game/Materials/" + name
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        unreal.EditorAssetLibrary.delete_asset(path)
    m = at.create_asset(name, "/Game/Materials", unreal.Material, unreal.MaterialFactoryNew())
    c = L.create_material_expression(m, unreal.MaterialExpressionConstant3Vector, -400, 0); c.set_editor_property("constant", unreal.LinearColor(col[0], col[1], col[2], 1))
    r = L.create_material_expression(m, unreal.MaterialExpressionConstant, -400, 150); r.set_editor_property("r", rough)
    k = L.create_material_expression(m, unreal.MaterialExpressionConstant, -400, 250); k.set_editor_property("r", metal)
    L.connect_material_property(c, "", MP.MP_BASE_COLOR); L.connect_material_property(r, "", MP.MP_ROUGHNESS); L.connect_material_property(k, "", MP.MP_METALLIC)
    L.recompile_material(m); unreal.EditorAssetLibrary.save_asset(path)
    return m


MATS = {"GunWhite": surface("M_GunWhite", (0.62, 0.62, 0.6), 0.45), "GunMetal": surface("M_GunMetal", (0.12, 0.12, 0.13), 0.38, 0.8),
        "GunRust": surface("M_GunRust", (0.2, 0.08, 0.035), 0.9, 0.3)}
for k, p in (("Prey", "M_NestPrey"), ("Chitin", "M_NestChitin"), ("Glow", "M_NestGlow"), ("Star", "M_BellStar")):
    MATS[k] = unreal.load_asset("/Game/Materials/" + p)
for n in NAMES:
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
    o.static_mesh_import_data.set_editor_property("auto_generate_collision", True)   # pistole na stole: E na ni míří paprskem
    t.options = o
    tasks.append(t)
at.import_asset_tasks(tasks)
for n in NAMES:
    mesh = unreal.load_asset("/Game/Art/Meshes/" + n)
    if not mesh:
        unreal.log_error("Lunar weapon import %s: MISSING" % n); continue
    for i, sm in enumerate(mesh.get_editor_property("static_materials")):
        slot = str(sm.get_editor_property("material_slot_name"))
        key = next((k for k in MATS if k in slot), "GunWhite")
        mesh.set_material(i, MATS[key])
    unreal.EditorAssetLibrary.save_loaded_asset(mesh)
    unreal.log("Lunar weapon import %s: ok" % n)
