# Unreal: styl Queen's Domain pro modely z primitiv a paletové modely. Do M_LunarSolid a M_Palette vloží mezi původní barvu
# a Base Color násobení texturou detailu promítnutou ve světových souřadnicích (dlaždice 2 m): podlahy (normála nahoru)
# T_DetailFloor, ostatní T_DetailWall (Tools/make_detail_textures.py). 128 šedé = beze změny. Spustit znovu = jen přenačte textury.
#   UnrealEditor-Cmd.exe MyProject.uproject -run=pythonscript -script="C:/dev/lunar-dust-co/Tools/add_detail_grunge.py"
import unreal, os
ART = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Art"))
at = unreal.AssetToolsHelpers.get_asset_tools(); L = unreal.MaterialEditingLibrary
tex = {}
for n in ("T_DetailWall", "T_DetailFloor", "T_DetailRegolith", "T_DetailPave"):
    t = unreal.AssetImportTask(); t.filename = os.path.join(ART, n + ".png"); t.destination_path = "/Game/Art/Textures"; t.destination_name = n
    t.automated = True; t.replace_existing = True; t.save = True; at.import_asset_tasks([t])
    x = unreal.load_asset("/Game/Art/Textures/" + n)
    x.set_editor_property("filter", unreal.TextureFilter.TF_NEAREST)
    x.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_WORLD)
    unreal.EditorAssetLibrary.save_loaded_asset(x); tex[n] = x
CODE = r"""
float3 n = abs(N);
float2 uv = n.z > 0.7 ? WP.xy : (n.x > n.y ? WP.yz : WP.xz);
return float3(uv / 200.0, n.z > 0.7 ? 1 : 0);
"""
for path in ("/Game/Materials/M_LunarSolid", "/Game/Art/Materials/M_Palette"):
    m = unreal.load_asset(path)
    if not m: unreal.log("Lunar detail %s: MISSING" % path); continue
    src = L.get_material_property_input_node(m, unreal.MaterialProperty.MP_BASE_COLOR)
    out = L.get_material_property_input_node_output_name(m, unreal.MaterialProperty.MP_BASE_COLOR)
    if src and src.get_editor_property("desc") == "LunarDetail":
        unreal.log("Lunar detail %s: already" % path); continue
    wp = L.create_material_expression(m, unreal.MaterialExpressionWorldPosition, -1600, 600)
    nn = L.create_material_expression(m, unreal.MaterialExpressionVertexNormalWS, -1600, 700)
    cu = L.create_material_expression(m, unreal.MaterialExpressionCustom, -1400, 650)
    cu.set_editor_property("code", CODE); cu.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    ins = []
    for nm in ("WP", "N"):
        ci = unreal.CustomInput(); ci.set_editor_property("input_name", nm); ins.append(ci)
    cu.set_editor_property("inputs", ins)
    L.connect_material_expressions(wp, "", cu, "WP"); L.connect_material_expressions(nn, "", cu, "N")
    uvm = L.create_material_expression(m, unreal.MaterialExpressionComponentMask, -1200, 600)
    uvm.set_editor_property("r", True); uvm.set_editor_property("g", True); uvm.set_editor_property("b", False); uvm.set_editor_property("a", False)
    L.connect_material_expressions(cu, "", uvm, "")
    sel = L.create_material_expression(m, unreal.MaterialExpressionComponentMask, -1200, 750)
    sel.set_editor_property("r", False); sel.set_editor_property("g", False); sel.set_editor_property("b", True); sel.set_editor_property("a", False)
    L.connect_material_expressions(cu, "", sel, "")
    sw = L.create_material_expression(m, unreal.MaterialExpressionTextureSample, -1000, 550); sw.set_editor_property("texture", tex["T_DetailWall"])
    sf = L.create_material_expression(m, unreal.MaterialExpressionTextureSample, -1000, 750); sf.set_editor_property("texture", tex["T_DetailFloor"])
    L.connect_material_expressions(uvm, "", sw, "UVs"); L.connect_material_expressions(uvm, "", sf, "UVs")
    lp = L.create_material_expression(m, unreal.MaterialExpressionLinearInterpolate, -800, 650)
    L.connect_material_expressions(sw, "RGB", lp, "A"); L.connect_material_expressions(sf, "RGB", lp, "B"); L.connect_material_expressions(sel, "", lp, "Alpha")
    k2 = L.create_material_expression(m, unreal.MaterialExpressionMultiply, -650, 650); k2.set_editor_property("const_b", 2.0)
    L.connect_material_expressions(lp, "", k2, "A")
    mul = L.create_material_expression(m, unreal.MaterialExpressionMultiply, -450, 400); mul.set_editor_property("desc", "LunarDetail")
    if src: L.connect_material_expressions(src, out or "", mul, "A")
    L.connect_material_expressions(k2, "", mul, "B")
    L.connect_material_property(mul, "", unreal.MaterialProperty.MP_BASE_COLOR)
    L.recompile_material(m); unreal.EditorAssetLibrary.save_asset(path)
    unreal.log("Lunar detail %s: ok (from %s.%s)" % (path, src.get_name() if src else None, out))

# Měsíc (M_MoonDust, M_MoonBedrock): regolit s krátery a kamínky, triplanárně (koule), dlaždice 4 m
TRI = r"""
float3 w = pow(abs(N), 4); w /= (w.x + w.y + w.z);
return A * w.z + B * w.x + C * w.y;
"""
# na plošině základny (šestiúhelník kolem pólu, LunarBase::PadDist, PadR 40 m, poloměr Měsíce 150 m) regolit ne: dlažba zůstane čistá
TRI_PAD = r"""
float3 w = pow(abs(N), 4); w /= (w.x + w.y + w.z);
float3 r = A * w.z + B * w.x + C * w.y;
float3 L = WP - (O + float3(0, 0, 15000));
float ax = abs(L.x), ay = abs(L.y);
float pd = max(ay - 3464.0, 0.866 * ax + 0.5 * ay - 3464.0);
return lerp(r, 0.5, saturate(-pd / 40.0));
"""
for path in ("/Game/Materials/M_MoonDust", "/Game/Materials/M_MoonBedrock"):
    m = unreal.load_asset(path)
    if not m: unreal.log("Lunar detail %s: MISSING" % path); continue
    src = L.get_material_property_input_node(m, unreal.MaterialProperty.MP_BASE_COLOR)
    out = L.get_material_property_input_node_output_name(m, unreal.MaterialProperty.MP_BASE_COLOR)
    if src and src.get_editor_property("desc") == "LunarDetail":
        unreal.log("Lunar detail %s: already" % path); continue
    wp = L.create_material_expression(m, unreal.MaterialExpressionWorldPosition, -1900, 900)
    nn = L.create_material_expression(m, unreal.MaterialExpressionVertexNormalWS, -1900, 1100)
    sc = L.create_material_expression(m, unreal.MaterialExpressionDivide, -1750, 900); sc.set_editor_property("const_b", 400.0)
    L.connect_material_expressions(wp, "", sc, "A")
    smp = []
    for k, (r, g, b) in enumerate(((True, True, False), (False, True, True), (True, False, True))):
        mk = L.create_material_expression(m, unreal.MaterialExpressionComponentMask, -1600, 850 + 120 * k)
        mk.set_editor_property("r", r); mk.set_editor_property("g", g); mk.set_editor_property("b", b); mk.set_editor_property("a", False)
        L.connect_material_expressions(sc, "", mk, "")
        t = L.create_material_expression(m, unreal.MaterialExpressionTextureSample, -1400, 850 + 120 * k); t.set_editor_property("texture", tex["T_DetailRegolith"])
        L.connect_material_expressions(mk, "", t, "UVs"); smp.append(t)
    cu = L.create_material_expression(m, unreal.MaterialExpressionCustom, -1150, 950)
    bed = path.endswith("Bedrock")
    cu.set_editor_property("code", TRI_PAD if bed else TRI); cu.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    ins = []
    for nm in ("A", "B", "C", "N") + (("WP", "O") if bed else ()):
        ci = unreal.CustomInput(); ci.set_editor_property("input_name", nm); ins.append(ci)
    cu.set_editor_property("inputs", ins)
    for t, nm in zip(smp, ("A", "B", "C")): L.connect_material_expressions(t, "RGB", cu, nm)
    L.connect_material_expressions(nn, "", cu, "N")
    if bed:
        op = L.create_material_expression(m, unreal.MaterialExpressionObjectPositionWS, -1900, 1250)
        L.connect_material_expressions(wp, "", cu, "WP"); L.connect_material_expressions(op, "", cu, "O")
    k2 = L.create_material_expression(m, unreal.MaterialExpressionMultiply, -950, 950); k2.set_editor_property("const_b", 2.0)
    L.connect_material_expressions(cu, "", k2, "A")
    mul = L.create_material_expression(m, unreal.MaterialExpressionMultiply, -700, 700); mul.set_editor_property("desc", "LunarDetail")
    if src: L.connect_material_expressions(src, out or "", mul, "A")
    L.connect_material_expressions(k2, "", mul, "B")
    L.connect_material_property(mul, "", unreal.MaterialProperty.MP_BASE_COLOR)
    L.recompile_material(m); unreal.EditorAssetLibrary.save_asset(path)
    unreal.log("Lunar detail %s: ok (from %s.%s)" % (path, src.get_name() if src else None, out))

# M_LightShaft: falešný paprsek světla (aditivní, neosvětlený, oboustranný). Color, Strength; slábne k okrajům (fresnel)
# a ke spodku (parametry Top/Bottom = světová výška v cm, nastavuje hra). Používá ALunarStation (průduchy, světlo kopule).
sp = "/Game/Materials/M_LightShaft"
if not unreal.EditorAssetLibrary.does_asset_exist(sp):
    m = at.create_asset("M_LightShaft", "/Game/Materials", unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("two_sided", True)
    def prm(n, v, y):
        p = L.create_material_expression(m, unreal.MaterialExpressionScalarParameter, -900, y); p.set_editor_property("parameter_name", n); p.set_editor_property("default_value", v); return p
    cp = L.create_material_expression(m, unreal.MaterialExpressionVectorParameter, -900, -200)
    cp.set_editor_property("parameter_name", "Color"); cp.set_editor_property("default_value", unreal.LinearColor(1.0, 0.82, 0.55, 1))
    stv, top, bot = prm("Strength", 0.08, 0), prm("Top", 600.0, 100), prm("Bottom", 0.0, 200)
    wp = L.create_material_expression(m, unreal.MaterialExpressionWorldPosition, -900, 300)
    nn = L.create_material_expression(m, unreal.MaterialExpressionVertexNormalWS, -900, 400)
    cv = L.create_material_expression(m, unreal.MaterialExpressionCameraVectorWS, -900, 500)
    cu = L.create_material_expression(m, unreal.MaterialExpressionCustom, -500, 100)
    cu.set_editor_property("code", "float f = pow(saturate(abs(dot(N, V))), 2.0); float h = pow(saturate((WP.z - Bot) / max(1, Top - Bot)), 0.8); return C.rgb * S * f * h;")
    cu.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    ins = []
    for nm in ("C", "S", "Top", "Bot", "WP", "N", "V"):
        ci = unreal.CustomInput(); ci.set_editor_property("input_name", nm); ins.append(ci)
    cu.set_editor_property("inputs", ins)
    for a, nm in ((cp, "C"), (stv, "S"), (top, "Top"), (bot, "Bot"), (wp, "WP"), (nn, "N"), (cv, "V")): L.connect_material_expressions(a, "", cu, nm)
    L.connect_material_property(cu, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    L.recompile_material(m); unreal.EditorAssetLibrary.save_asset(sp)
    unreal.log("Lunar detail M_LightShaft: ok")
