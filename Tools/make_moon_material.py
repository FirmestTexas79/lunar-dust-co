# Vytvoří /Game/Materials/M_MoonBedrock (podloží + dlažba základny) a M_MoonDust (vrstva prachu, maskovaná).
# Obě čtou parametr textury "Mask" (B,G,R,A = okraj, dlažba, odstín prachu, prach je/není); textury dodává ALunarPlanet.
import unreal
at = unreal.AssetToolsHelpers.get_asset_tools()
L = unreal.MaterialEditingLibrary
tex = unreal.load_asset("/Engine/EngineResources/DefaultTexture")

def new(name):
    path = "/Game/Materials/" + name
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        unreal.EditorAssetLibrary.delete_asset(path)
    return at.create_asset(name, "/Game/Materials", unreal.Material, unreal.MaterialFactoryNew())

def ok(v, what):
    if not v:
        unreal.log_error("Lunar: connect failed: " + what)

def col(m, r, g, b, x, y):
    c = L.create_material_expression(m, unreal.MaterialExpressionConstant3Vector, x, y)
    c.set_editor_property("constant", unreal.LinearColor(r, g, b, 1.0))
    return c

def mask(m):
    t = L.create_material_expression(m, unreal.MaterialExpressionTextureSampleParameter2D, -900, 0)
    t.set_editor_property("parameter_name", "Mask")
    t.set_editor_property("texture", tex)
    return t

def lerp(m, a, b, alpha, aout, bout, alphaout, x, y):
    n = L.create_material_expression(m, unreal.MaterialExpressionLinearInterpolate, x, y)
    ok(L.connect_material_expressions(a, aout, n, "A"), "lerp A")
    ok(L.connect_material_expressions(b, bout, n, "B"), "lerp B")
    ok(L.connect_material_expressions(alpha, alphaout, n, "Alpha"), "lerp Alpha")
    return n

def un(m, cls, src, x, y, pin=""):
    n = L.create_material_expression(m, cls, x, y)
    ok(L.connect_material_expressions(src, "", n, pin), "unary " + str(cls))
    return n

def bin_(m, cls, a, b, x, y):
    n = L.create_material_expression(m, cls, x, y)
    ok(L.connect_material_expressions(a, "", n, "A"), "bin A")
    ok(L.connect_material_expressions(b, "", n, "B"), "bin B")
    return n

def scalar(m, v, x, y):
    c = L.create_material_expression(m, unreal.MaterialExpressionConstant, x, y)
    c.set_editor_property("r", v)
    return c

def tex_param(m, name, x, y, uv=None):
    t = L.create_material_expression(m, unreal.MaterialExpressionTextureSampleParameter2D, x, y)
    t.set_editor_property("parameter_name", name)
    t.set_editor_property("texture", tex)
    if uv is not None:
        ok(L.connect_material_expressions(uv, "", t, "UVs"), "uv " + name)
    return t

def param(m, name, v, x, y):
    c = L.create_material_expression(m, unreal.MaterialExpressionScalarParameter, x, y)
    c.set_editor_property("parameter_name", name)
    c.set_editor_property("default_value", v)
    return c

GLOW = []

def lines(m, base, glyph=False):
    # detail povrchu (dlaždice 1 m, předpečené stínování v R) a odstín vrstvy "Shade"; pak žluté hranice sektorů z textury "Lines"
    tc = L.create_material_expression(m, unreal.MaterialExpressionTextureCoordinate, -1500, 1000)
    tc.set_editor_property("u_tiling", 236.0); tc.set_editor_property("v_tiling", 236.0)
    det = tex_param(m, "Detail", -1300, 1000, tc)
    dm = L.create_material_expression(m, unreal.MaterialExpressionComponentMask, -1000, 1000)  # jen kanál R (výchozí maska je R+G = float2 -> materiál se nekompiloval)
    dm.set_editor_property("r", True); dm.set_editor_property("g", False); dm.set_editor_property("b", False); dm.set_editor_property("a", False)
    ok(L.connect_material_expressions(det, "", dm, ""), "detail mask")
    base = bin_(m, unreal.MaterialExpressionMultiply, base, bin_(m, unreal.MaterialExpressionMultiply, dm, param(m, "Shade", 1.0, -1000, 1100), -800, 1000), -600, 1000)
    ln = tex_param(m, "Lines", -900, 700)
    cm = L.create_material_expression(m, unreal.MaterialExpressionComponentMask, -650, 700)
    cm.set_editor_property("r", True); cm.set_editor_property("g", False); cm.set_editor_property("b", False); cm.set_editor_property("a", False)
    ok(L.connect_material_expressions(ln, "", cm, ""), "lines mask")
    # Lines: 255 = hranice sektoru (žlutě), ~100 = vyrytý obrazec pod prachem (jen podloží, ALunarPlanet::BuildDust)
    line = custom(m, "return saturate((L - 0.6) * 4.0);", [("L", cm, "")], -500, 700, unreal.CustomMaterialOutputType.CMOT_FLOAT1)
    if glyph:
        base = custom(m, "float g = saturate(1.0 - abs(L - 0.392) * 9.0); return lerp(B, B * 0.18, g);", [("L", cm, ""), ("B", base, "")], -450, 850)
        tm = L.create_material_expression(m, unreal.MaterialExpressionTime, -650, 950)
        GLOW.append(custom(m, "float g = saturate(1.0 - abs(L - 0.392) * 9.0); return float3(0.9, 0.12, 0.04) * g * (0.12 + 0.12 * sin(T * 0.7));", [("L", cm, ""), ("T", tm, "")], -450, 1000))
    yellow = col(m, 0.95, 0.72, 0.05, -300, 600)
    n = L.create_material_expression(m, unreal.MaterialExpressionLinearInterpolate, 0, 700)
    ok(L.connect_material_expressions(base, "", n, "A"), "lines A")
    ok(L.connect_material_expressions(yellow, "", n, "B"), "lines B")
    ok(L.connect_material_expressions(line, "", n, "Alpha"), "lines alpha")
    return n

def custom(m, code, ins, x, y, out=unreal.CustomMaterialOutputType.CMOT_FLOAT3):
    # HLSL uzel; ins = [(jméno vstupu, uzel, výstup uzlu)]
    c = L.create_material_expression(m, unreal.MaterialExpressionCustom, x, y)
    c.set_editor_property("code", code)
    c.set_editor_property("output_type", out)
    arr = []
    for nm, _, _ in ins:
        ci = unreal.CustomInput(); ci.set_editor_property("input_name", nm); arr.append(ci)
    c.set_editor_property("inputs", arr)
    for nm, src, so in ins:
        ok(L.connect_material_expressions(src, so, c, nm), "custom " + nm)
    return c

def finish(m, base, name, extra=None, glyph=False):
    base = lines(m, base, glyph)
    if glyph: extra = GLOW[-1]
    ok(L.connect_material_property(base, "", unreal.MaterialProperty.MP_BASE_COLOR), "base")
    k = L.create_material_expression(m, unreal.MaterialExpressionConstant, -300, 500)
    k.set_editor_property("r", 0.08)
    em = L.create_material_expression(m, unreal.MaterialExpressionMultiply, -150, 400)
    ok(L.connect_material_expressions(base, "", em, "A"), "emissive A")
    ok(L.connect_material_expressions(k, "", em, "B"), "emissive B")
    if extra is not None:  # svítící prach: pulz navíc
        em = bin_(m, unreal.MaterialExpressionAdd, em, extra, -50, 450)
    ok(L.connect_material_property(em, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR), "emissive")  # slabé ambient, ať stín není úplně černý
    r = L.create_material_expression(m, unreal.MaterialExpressionConstant, -300, 650)
    r.set_editor_property("r", 1.0)
    ok(L.connect_material_property(r, "", unreal.MaterialProperty.MP_ROUGHNESS), "roughness")
    L.recompile_material(m)
    unreal.EditorAssetLibrary.save_asset("/Game/Materials/" + name)
    unreal.log("Lunar: " + name + " created, base=" + str(L.get_material_property_input_node(m, unreal.MaterialProperty.MP_BASE_COLOR)))

# podloží: regolit, dlažba (G), oranžový okraj (B)
m = new("M_MoonBedrock")
t = mask(m)
rego = col(m, 0.20, 0.20, 0.23, -900, 300)
pad = col(m, 0.30, 0.36, 0.44, -900, 420)
pave_t = unreal.load_asset("/Game/Art/Textures/T_DetailPave")   # styl QD: dlažba plošiny jako vzorované pláty (Tools/make_detail_textures.py)
if pave_t:
    wpn = L.create_material_expression(m, unreal.MaterialExpressionWorldPosition, -1400, 620)
    uvc = custom(m, "return WP.xy / 400.0;", [("WP", wpn, "")], -1250, 620, unreal.CustomMaterialOutputType.CMOT_FLOAT2)
    pts = L.create_material_expression(m, unreal.MaterialExpressionTextureSample, -1100, 620); pts.set_editor_property("texture", pave_t)
    ok(L.connect_material_expressions(uvc, "", pts, "UVs"), "pave uv")
    pad = custom(m, "return P * T * 2.0;", [("P", pad, ""), ("T", pts, "RGB")], -1000, 480, unreal.CustomMaterialOutputType.CMOT_FLOAT3)
ring = col(m, 0.95, 0.45, 0.05, -900, 540)
# dlažba jen kde G = 255 (menší G jsou druhy prachu nad podložím, přes bilineární filtr by prosvítaly)
pw = custom(m, "return saturate((G - 0.95) * 20.0);", [("G", t, "G")], -800, 380, unreal.CustomMaterialOutputType.CMOT_FLOAT1)
l1 = lerp(m, rego, pad, pw, "", "", "", -600, 300)
l2 = lerp(m, l1, ring, t, "", "", "B", -400, 300)
# vysáté pruhy: v R vysátého políčka je odstín pruhu (0 = dlažba, 128 = bez pruhu)
st = custom(m, "return lerp(1.0, 0.4 + 1.2 * R, saturate(R * 255.0));", [("R", t, "R")], -600, 160, unreal.CustomMaterialOutputType.CMOT_FLOAT1)
l2 = bin_(m, unreal.MaterialExpressionMultiply, l2, st, -300, 300)
finish(m, l2, "M_MoonBedrock", glyph=True)   # vyrytý obrazec bytosti svítí slabě rudě

# prach: maskovaný, barva = odstín z kanálu R
m = new("M_MoonDust")
m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
m.set_editor_property("opacity_mask_clip_value", 0.5)
t = mask(m)
# druh prachu v G: 0 regolit, 85 železný (rez), 170 svítící (tyrkys), 230 prach posádky (bělavý, do modra)
mul = custom(m, """float g = M.g;
float wi = saturate(1.0 - abs(g - 0.333) * 8.0), wg = saturate(1.0 - abs(g - 0.667) * 8.0), wa = saturate(1.0 - abs(g - 0.902) * 8.0);
float3 c = float3(0.80, 0.78, 0.74) * M.r;
c = lerp(c, float3(0.46, 0.24, 0.12) * (0.55 + 0.6 * M.r), wi);
c = lerp(c, float3(0.30, 0.72, 0.68) * M.r, wg);
c = lerp(c, float3(0.86, 0.89, 0.96) * (0.45 + 0.6 * M.r), wa);
return c;""", [("M", t, "")], -500, 100)
tm = L.create_material_expression(m, unreal.MaterialExpressionTime, -800, 600)
glow = custom(m, """float wg = saturate(1.0 - abs(M.g - 0.667) * 8.0);
return float3(0.15, 1.0, 0.85) * wg * (0.35 + 0.35 * sin(T * 1.7 + M.r * 12.0));""", [("M", t, ""), ("T", tm, "")], -500, 600)
ok(L.connect_material_property(t, "A", unreal.MaterialProperty.MP_OPACITY_MASK), "opacity mask")
finish(m, mul, "M_MoonDust", glow)

# jednobarevný materiál pro modely z primitiv (stanice, základna, nástroje): Color + Glow (svícení oken a světel), slabé ambient
m = new("M_LunarSolid")
m.set_editor_property("used_with_instanced_static_meshes", True) # zelené bliknutí hotové zóny jsou instance kostek
cp = L.create_material_expression(m, unreal.MaterialExpressionVectorParameter, -900, 0)
cp.set_editor_property("parameter_name", "Color")
cp.set_editor_property("default_value", unreal.LinearColor(0.8, 0.8, 0.8, 1.0))
rgb = L.create_material_expression(m, unreal.MaterialExpressionComponentMask, -700, 0)
rgb.set_editor_property("r", True); rgb.set_editor_property("g", True); rgb.set_editor_property("b", True); rgb.set_editor_property("a", False)
ok(L.connect_material_expressions(cp, "", rgb, ""), "solid rgb")
ok(L.connect_material_property(rgb, "", unreal.MaterialProperty.MP_BASE_COLOR), "solid base")
glow = bin_(m, unreal.MaterialExpressionAdd, param(m, "Glow", 0.0, -900, 200), scalar(m, 0.06, -900, 300), -700, 200)
em = bin_(m, unreal.MaterialExpressionMultiply, rgb, glow, -500, 150)
ok(L.connect_material_property(em, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR), "solid emissive")
rough = scalar(m, 0.6, -500, 300)
ok(L.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS), "solid rough")
L.recompile_material(m)
unreal.EditorAssetLibrary.save_asset("/Game/Materials/M_LunarSolid")
unreal.log("Lunar: M_LunarSolid created")

# sklo (kontejner na prach): průsvitné, barva Color, průhlednost Opacity, lesklé
m = new("M_LunarGlass")
m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
try:
    m.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE)
except Exception as e:
    unreal.log_warning("Lunar: glass lighting mode: " + str(e))
cp = L.create_material_expression(m, unreal.MaterialExpressionVectorParameter, -900, 0)
cp.set_editor_property("parameter_name", "Color")
cp.set_editor_property("default_value", unreal.LinearColor(0.55, 0.8, 1.0, 1.0))
rgb = L.create_material_expression(m, unreal.MaterialExpressionComponentMask, -700, 0)
rgb.set_editor_property("r", True); rgb.set_editor_property("g", True); rgb.set_editor_property("b", True); rgb.set_editor_property("a", False)
ok(L.connect_material_expressions(cp, "", rgb, ""), "glass rgb")
ok(L.connect_material_property(rgb, "", unreal.MaterialProperty.MP_BASE_COLOR), "glass base")
ok(L.connect_material_property(param(m, "Opacity", 0.25, -700, 200), "", unreal.MaterialProperty.MP_OPACITY), "glass opacity")
ok(L.connect_material_property(scalar(m, 0.05, -700, 300), "", unreal.MaterialProperty.MP_ROUGHNESS), "glass rough")
ok(L.connect_material_property(scalar(m, 0.9, -700, 400), "", unreal.MaterialProperty.MP_SPECULAR), "glass spec")
L.recompile_material(m)
unreal.EditorAssetLibrary.save_asset("/Game/Materials/M_LunarGlass")
unreal.log("Lunar: M_LunarGlass created")

