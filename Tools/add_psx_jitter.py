# Unreal: PS1 chvění vrcholů pro retro filtr PSX (Nastavení -> Retro filtr -> PSX).
# Vytvoří kolekci MPC_Lunar (Psx = 0/1 zapíná hra, PsxGrid = velikost mřížky v cm) a do hlavních materiálů přidá World Position
# Offset, který přichytí vrcholy k mřížce kolem kamery (čím dál, tím hrubší) jako PlayStation 1 bez sub-pixelové přesnosti.
# Starší chvění (Custom ve WPO) nahradí novým: hrubost po skocích, slabě u velkých objektů a u kamery (ruce). Po přegenerování materiálů jinými skripty (import_*.py) tento skript spusť znovu.
#   UnrealEditor-Cmd.exe MyProject.uproject -run=pythonscript -script="C:/dev/lunar-dust-co/Tools/add_psx_jitter.py"
import unreal
L = unreal.MaterialEditingLibrary
at = unreal.AssetToolsHelpers.get_asset_tools()
lib = unreal.EditorAssetLibrary

MPC = "/Game/Materials/MPC_Lunar"
if not lib.does_asset_exist(MPC):
    mpc = at.create_asset("MPC_Lunar", "/Game/Materials", unreal.MaterialParameterCollection, unreal.MaterialParameterCollectionFactoryNew())
else:
    mpc = unreal.load_asset(MPC)
params = []
for name, val in (("Psx", 0.0), ("PsxGrid", 1.2)):
    p = unreal.CollectionScalarParameter()
    p.set_editor_property("parameter_name", name)
    p.set_editor_property("default_value", val)
    params.append(p)
mpc.set_editor_property("scalar_parameters", params)
lib.save_loaded_asset(mpc)

CODE = r"""
float3 r = WP - Cam;
float d = length(r);
float g = max(0.05, Grid) * exp2(floor(log2(max(1.0, d / 600.0))));   // hrubost po skocích (ne plynule: nic neplave)
float nearF = saturate((d - 120.0) / 450.0);                             // ruce a nejbližší okolí: skoro bez chvění, plynulé přechody
float big = saturate(300.0 / max(ObjR, 1.0)); big *= big;               // velké objekty (zdi, podlahy): chvění jen slabě, jinak se trhají
return (round(r / g) * g - r) * Psx * nearF * lerp(0.12, 1.0, big);
"""
TARGETS = ["/Game/Art/Materials/M_Palette", "/Game/Materials/M_LunarSolid", "/Game/Materials/M_MoonDust", "/Game/Materials/M_MoonBedrock",
           "/Game/Materials/M_NestRegolith", "/Game/Materials/M_NestRock", "/Game/Materials/M_BellSkin", "/Game/Materials/M_BellRag",
           "/Game/Materials/M_GunWhite", "/Game/Materials/M_GunMetal", "/Game/Materials/M_GunRust", "/Game/Materials/M_Poster"]
for path in TARGETS:
    if not lib.does_asset_exist(path):
        unreal.log("Lunar psx %s: missing" % path); continue
    m = unreal.load_asset(path)
    if not isinstance(m, unreal.Material):
        unreal.log("Lunar psx %s: not a base material" % path); continue
    old = L.get_material_property_input_node(m, unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    if old:                                                              # starší verze chvění: smazat a postavit znovu
        if not isinstance(old, unreal.MaterialExpressionCustom):
            unreal.log("Lunar psx %s: foreign WPO, skipped" % path); continue
        # (DeleteMaterialExpression v UE 5.8 padá na !IsRooted: starý uzel se přepíše na místě)
    wp = L.create_material_expression(m, unreal.MaterialExpressionWorldPosition, -900, 900)
    cam = L.create_material_expression(m, unreal.MaterialExpressionCameraPositionWS, -900, 1000)
    ps = L.create_material_expression(m, unreal.MaterialExpressionCollectionParameter, -900, 1100)
    ps.set_editor_property("collection", mpc); ps.set_editor_property("parameter_name", "Psx")
    gr = L.create_material_expression(m, unreal.MaterialExpressionCollectionParameter, -900, 1200)
    gr.set_editor_property("collection", mpc); gr.set_editor_property("parameter_name", "PsxGrid")
    cu = old if old else L.create_material_expression(m, unreal.MaterialExpressionCustom, -600, 1000)
    cu.set_editor_property("code", CODE)
    cu.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    ins = []
    orad = L.create_material_expression(m, unreal.MaterialExpressionObjectRadius, -900, 1300)
    for n in ("WP", "Cam", "Psx", "Grid", "ObjR"):
        i = unreal.CustomInput(); i.set_editor_property("input_name", n); ins.append(i)
    cu.set_editor_property("inputs", ins)
    L.connect_material_expressions(wp, "", cu, "WP")
    L.connect_material_expressions(cam, "", cu, "Cam")
    L.connect_material_expressions(ps, "", cu, "Psx")
    L.connect_material_expressions(gr, "", cu, "Grid")
    L.connect_material_expressions(orad, "", cu, "ObjR")
    L.connect_material_property(cu, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    L.recompile_material(m)
    lib.save_loaded_asset(m)
    unreal.log("Lunar psx %s: ok" % path)
