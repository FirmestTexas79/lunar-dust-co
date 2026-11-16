# Unreal: post-process materiál M_RetroPP: retro filtr obrazu (Nastavení -> Retro filtr).
#   Mode 0 = VHS  (lehká pixelizace, chvění řádků, putující pruh "trackingu", chromatická aberace, šum, scanlines, rýhy, vinětace)
#   Mode 1 = PSX  (obraz v rozlišení ~240 řádků, 15bit barvy s Bayer ditheringem jako PS1, bez rušení pásky)
#   Mode 2 = černobílý (pixelizace, tvrdý kontrast, zrno, vinětace)
#   Mode 3 = KRONIKA (styl Queen's Domain): ~360 řádků s ostrými pixely, stupňovitá paleta s Bayer ditheringem, studené stíny / jantarová světla,
#            zamáčknutá černá, silná vinětace
#   "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" MyProject.uproject -run=pythonscript -script="C:/dev/lunar-dust-co/Tools/make_retro_pp.py"
import unreal
L = unreal.MaterialEditingLibrary
at = unreal.AssetToolsHelpers.get_asset_tools()
path = "/Game/Materials/M_RetroPP"
if unreal.EditorAssetLibrary.does_asset_exist(path):
    unreal.EditorAssetLibrary.delete_asset(path)
m = at.create_asset("M_RetroPP", "/Game/Materials", unreal.Material, unreal.MaterialFactoryNew())
m.set_editor_property("material_domain", unreal.MaterialDomain.MD_POST_PROCESS)
m.set_editor_property("blendable_location", unreal.BlendableLocation.BL_SCENE_COLOR_AFTER_TONEMAPPING)

UVCODE = r"""
float2 R = View.ViewSizeAndInvSize.xy;
float2 q;
if (Mode < 0.5)
{
    q = (floor(UV * R / 2) + 0.5) * 2 / R;
    float row = floor(q.y * R.y / 2);
    float h = frac(sin(row * 12.9898 + floor(T * 24) * 78.233) * 43758.5453);
    float band = 1 - saturate(abs(q.y - frac(T * 0.07)) * 18);
    q.x += (h - 0.5) * 0.0012 + band * (h - 0.5) * 0.015;
}
else
{
    float ps = Mode > 2.5 ? max(1, floor(R.y / 320)) : max(1, floor(R.y / 240));   // celé pixely: necelý blok dělal dvojice/trojice, které blikaly
    q = (floor(UV * R / ps) + 0.5) * ps / R;
}
return clamp(q, 0.5 / R, 1 - 0.5 / R);
"""
CODE = r"""
float2 R = View.ViewSizeAndInvSize.xy;
float3 col;
float g = frac(sin(dot(floor(UV * R) + frac(T * 7.13) * 91.0, float2(12.9898, 78.233))) * 43758.5453);
float2 dv = UV - 0.5;
if (Mode < 0.5)
{
    float band = 1 - saturate(abs(UV.y - frac(T * 0.07)) * 18);
    col = float3(Cr.r, Cg.g, Cb.b);
    float l = dot(col, float3(0.299, 0.587, 0.114));
    col = lerp(l.xxx, col, 0.82) * float3(1.04, 0.98, 1.05);
    col += (g - 0.5) * (0.07 + band * 0.12);
    col *= 0.88 + 0.12 * sin(UV.y * R.y * 1.5708);
    float k = floor(T * 6);
    float sx = frac(sin(k * 91.7) * 43758.5);
    col += saturate(1 - abs(UV.x - sx) * R.x * 0.6) * 0.18 * step(0.6, frac(sin(k * 13.1) * 4375.5));
    col = lerp(col, g.xxx, step(0.975, UV.y) * 0.55);
    col *= 1 - dot(dv, dv) * 0.7;
}
else
{
    col = Cg.rgb;
    if (Mode > 2.5)
    {
        float ps = max(1, floor(R.y / 320));
        float2 p = floor(UV * R / ps);
        float2 c = (p + 0.5) * ps / R, o = ps * 0.3 / R;                    // průměr 4 vzorků v bloku: šum obrazu (TSR, Lumen) nepřeklápí stupně palety
        col = (SceneTextureLookup(ViewportUVToBufferUV(c + float2(-o.x, -o.y)), 14, false).rgb + SceneTextureLookup(ViewportUVToBufferUV(c + float2(o.x, -o.y)), 14, false).rgb
             + SceneTextureLookup(ViewportUVToBufferUV(c + float2(-o.x, o.y)), 14, false).rgb + SceneTextureLookup(ViewportUVToBufferUV(c + float2(o.x, o.y)), 14, false).rgb) * 0.25;
        const float B[16] = { 0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5 };
        float d = B[int(fmod(p.y, 4)) * 4 + int(fmod(p.x, 4))] / 16 - 0.5;
        col = saturate(col);
        float l = dot(col, float3(0.299, 0.587, 0.114));
        col = lerp(l.xxx, col, 0.9);                                          // trochu vybledlé barvy
        col = saturate((col - 0.05) * 1.18);                                  // zamáčknutá černá, víc kontrastu
        col = col * col * (3 - 2 * col) * 0.5 + col * 0.5;                    // S-křivka
        float3 shadowT = float3(0.80, 0.95, 1.12), lightT = float3(1.12, 0.98, 0.78);
        col *= lerp(shadowT, lightT, smoothstep(0.06, 0.55, l));             // studené stíny, jantarová světla
        col = sqrt(saturate(col));                                            // kvantizace v odmocnině: víc stupňů ve tmě
        col = floor(col * 9 + 0.5 + d) / 9;                                   // 10 stupňů na kanál, Bayer dither
        col *= col;
        col *= 1 - smoothstep(0.2, 0.85, length(dv) * 1.25) * 0.8;           // silná vinětace
    }
    else if (Mode < 1.5)
    {
        float ps = max(1, floor(R.y / 240));
        float2 p = floor(UV * R / ps);
        const float B[16] = { 0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5 };
        float d = B[int(fmod(p.y, 4)) * 4 + int(fmod(p.x, 4))] / 16 - 0.5;
        col = floor(saturate(col) * 31 + 0.5 + d) / 31;
    }
    else
    {
        float l = dot(col, float3(0.299, 0.587, 0.114));
        l = saturate((l - 0.5) * 1.35 + 0.5) + (g - 0.5) * 0.09;
        col = l.xxx * (1 - dot(dv, dv) * 0.9);
    }
}
return saturate(col);
"""
def custom(code, names, out, x, y):
    cu = L.create_material_expression(m, unreal.MaterialExpressionCustom, x, y)
    cu.set_editor_property("code", code)
    cu.set_editor_property("output_type", out)
    ins = []
    for n in names:
        ci = unreal.CustomInput(); ci.set_editor_property("input_name", n); ins.append(ci)
    cu.set_editor_property("inputs", ins)
    return cu
uv = L.create_material_expression(m, unreal.MaterialExpressionTextureCoordinate, -1300, -200)
tm = L.create_material_expression(m, unreal.MaterialExpressionTime, -1300, -100)
tm.set_editor_property("ignore_pause", True)
md = L.create_material_expression(m, unreal.MaterialExpressionScalarParameter, -1300, 0)
md.set_editor_property("parameter_name", "Mode")
cq = custom(UVCODE, ("UV", "T", "Mode"), unreal.CustomMaterialOutputType.CMOT_FLOAT2, -1000, 0)
for a, n in ((uv, "UV"), (tm, "T"), (md, "Mode")): L.connect_material_expressions(a, "", cq, n)
off = L.create_material_expression(m, unreal.MaterialExpressionConstant2Vector, -1000, 200)
off.set_editor_property("r", 0.0025); off.set_editor_property("g", 0.0)
add = L.create_material_expression(m, unreal.MaterialExpressionAdd, -800, -100)
sub = L.create_material_expression(m, unreal.MaterialExpressionSubtract, -800, 200)
L.connect_material_expressions(cq, "", add, "A"); L.connect_material_expressions(off, "", add, "B")
L.connect_material_expressions(cq, "", sub, "A"); L.connect_material_expressions(off, "", sub, "B")
sts = []
for k, src in enumerate((add, cq, sub)):                     # vzorky obrazu: posunutý červený, střední, posunutý modrý
    st = L.create_material_expression(m, unreal.MaterialExpressionSceneTexture, -600, -150 + 150 * k)
    st.set_editor_property("scene_texture_id", unreal.SceneTextureId.PPI_POST_PROCESS_INPUT0)
    L.connect_material_expressions(src, "", st, "UVs")
    sts.append(st)
cu = custom(CODE, ("UV", "T", "Mode", "Cr", "Cg", "Cb"), unreal.CustomMaterialOutputType.CMOT_FLOAT3, -300, 0)
for a, n in ((uv, "UV"), (tm, "T"), (md, "Mode")): L.connect_material_expressions(a, "", cu, n)
for st, n in zip(sts, ("Cr", "Cg", "Cb")): L.connect_material_expressions(st, "Color", cu, n)
L.connect_material_property(cu, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
L.recompile_material(m)
unreal.EditorAssetLibrary.save_asset(path)
unreal.log("Lunar retro pp: ok")
