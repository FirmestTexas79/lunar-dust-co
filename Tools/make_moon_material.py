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

def finish(m, base, name):
    ok(L.connect_material_property(base, "", unreal.MaterialProperty.MP_BASE_COLOR), "base")
    k = L.create_material_expression(m, unreal.MaterialExpressionConstant, -300, 500)
    k.set_editor_property("r", 0.08)
    em = L.create_material_expression(m, unreal.MaterialExpressionMultiply, -150, 400)
    ok(L.connect_material_expressions(base, "", em, "A"), "emissive A")
    ok(L.connect_material_expressions(k, "", em, "B"), "emissive B")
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
ring = col(m, 0.95, 0.45, 0.05, -900, 540)
l1 = lerp(m, rego, pad, t, "", "", "G", -600, 300)
l2 = lerp(m, l1, ring, t, "", "", "B", -400, 300)
finish(m, l2, "M_MoonBedrock")

# prach: maskovaný, barva = odstín z kanálu R
m = new("M_MoonDust")
m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
m.set_editor_property("opacity_mask_clip_value", 0.5)
t = mask(m)
dust = col(m, 0.80, 0.78, 0.74, -900, 300)
mul = L.create_material_expression(m, unreal.MaterialExpressionMultiply, -500, 100)
ok(L.connect_material_expressions(dust, "", mul, "A"), "dust A")
ok(L.connect_material_expressions(t, "R", mul, "B"), "dust B")
ok(L.connect_material_property(t, "A", unreal.MaterialProperty.MP_OPACITY_MASK), "opacity mask")
finish(m, mul, "M_MoonDust")
