# Unreal: SVÍTÍCÍ NOČNÍ PRACH (návrh Samuela 15. 11.). Do MPC_Lunar přidá NightGlow (0 den .. 1 noc, nastavuje DayNightDirector)
# a do M_MoonDust přičte k emisivitě tyrkysové jiskřící body prachu dál než 80 m od základny (pól planety), v noci pulzují.
# Hra za takový prach v noci dává trojnásobek (MyProjectCharacter, vysávání).
import unreal
L = unreal.MaterialEditingLibrary
mpc = unreal.load_asset("/Game/Materials/MPC_Lunar")
ps = list(mpc.get_editor_property("scalar_parameters"))
if not any(str(p.get_editor_property("parameter_name")) == "NightGlow" for p in ps):
    p = unreal.CollectionScalarParameter(); p.set_editor_property("parameter_name", "NightGlow"); p.set_editor_property("default_value", 0.0)
    ps.append(p); mpc.set_editor_property("scalar_parameters", ps); unreal.EditorAssetLibrary.save_asset("/Game/Materials/MPC_Lunar")
path = "/Game/Materials/M_MoonDust"
m = unreal.load_asset(path)
src = L.get_material_property_input_node(m, unreal.MaterialProperty.MP_EMISSIVE_COLOR)
out = L.get_material_property_input_node_output_name(m, unreal.MaterialProperty.MP_EMISSIVE_COLOR)
if src and src.get_editor_property("desc") == "NightGlow":
    unreal.log("Lunar nightglow: already")
else:
    cp = L.create_material_expression(m, unreal.MaterialExpressionCollectionParameter, -1500, 1300)
    cp.set_editor_property("collection", mpc); cp.set_editor_property("parameter_name", "NightGlow")
    wp = L.create_material_expression(m, unreal.MaterialExpressionWorldPosition, -1500, 1400)
    op = L.create_material_expression(m, unreal.MaterialExpressionObjectPositionWS, -1500, 1500)
    tm = L.create_material_expression(m, unreal.MaterialExpressionTime, -1500, 1600)
    cu = L.create_material_expression(m, unreal.MaterialExpressionCustom, -1200, 1400)
    cu.set_editor_property("code", r"""
float3 v = WP - OP; float r = length(v);
float far = smoothstep(7000.0, 9500.0, length(v - float3(0, 0, r)));
float2 c = floor(WP.xy / 28.0) + floor(WP.z / 28.0);
float h = frac(sin(dot(c, float2(12.9898, 78.233))) * 43758.5453);
float spark = step(0.8, h) * (0.55 + 0.45 * sin(T * (1.5 + h * 3.0) + h * 40.0));
return float3(0.3, 0.95, 1.0) * (spark * 3.0 + 0.12) * far * G;
""")
    cu.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    ins = []
    for nm in ("G", "WP", "OP", "T"):
        ci = unreal.CustomInput(); ci.set_editor_property("input_name", nm); ins.append(ci)
    cu.set_editor_property("inputs", ins)
    for a, nm in ((cp, "G"), (wp, "WP"), (op, "OP"), (tm, "T")): L.connect_material_expressions(a, "", cu, nm)
    add = L.create_material_expression(m, unreal.MaterialExpressionAdd, -700, 1300); add.set_editor_property("desc", "NightGlow")
    if src: L.connect_material_expressions(src, out or "", add, "A")
    L.connect_material_expressions(cu, "", add, "B")
    L.connect_material_property(add, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    L.recompile_material(m); unreal.EditorAssetLibrary.save_asset(path)
    unreal.log("Lunar nightglow: ok")
