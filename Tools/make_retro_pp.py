# Unreal: post-process materiál M_RetroPP: retro filtr obrazu (Nastavení -> Retro filtr).
#   Mode 0 = VHS  (lehká pixelizace, chvění řádků, putující pruh "trackingu", chromatická aberace, šum, scanlines, rýhy, vinětace)
#   Mode 1 = PSX  (obraz v rozlišení ~240 řádků, 15bit barvy s Bayer ditheringem jako PS1, bez rušení pásky)
#   Mode 2 = černobílý (pixelizace, tvrdý kontrast, zrno, vinětace)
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

CODE = r"""
#define SMP(u) SceneTextureLookup((clamp(u, 0.5 * View.ViewSizeAndInvSize.zw, 1 - 1.5 * View.ViewSizeAndInvSize.zw) * View.ViewSizeAndInvSize.xy + View.ViewRectMin.xy) * View.BufferSizeAndInvSize.zw, 14, false).rgb
float2 R = View.ViewSizeAndInvSize.xy;
float3 col = Dummy.rgb * 0;
float g = frac(sin(dot(floor(UV * R) + frac(T * 7.13) * 91.0, float2(12.9898, 78.233))) * 43758.5453);
float2 dv = UV - 0.5;
if (Mode < 0.5)
{
    float2 q = (floor(UV * R / 2) + 0.5) * 2 / R;
    float row = floor(q.y * R.y / 2);
    float h = frac(sin(row * 12.9898 + floor(T * 24) * 78.233) * 43758.5453);
    float band = 1 - saturate(abs(q.y - frac(T * 0.07)) * 18);
    q.x += (h - 0.5) * 0.0012 + band * (h - 0.5) * 0.015;
    float ca = 0.0022 + band * 0.004;
    col = float3(SMP(q + float2(ca, 0)).r, SMP(q).g, SMP(q - float2(ca, 0)).b);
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
    float ps = max(1, floor(R.y / 240));
    float2 p = floor(UV * R / ps);
    col = SMP((p + 0.5) * ps / R);
    if (Mode < 1.5)
    {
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
cu = L.create_material_expression(m, unreal.MaterialExpressionCustom, -300, 0)
cu.set_editor_property("code", CODE)
cu.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
ins = []
for n in ("UV", "T", "Mode", "Dummy"):
    ci = unreal.CustomInput(); ci.set_editor_property("input_name", n); ins.append(ci)
cu.set_editor_property("inputs", ins)
uv = L.create_material_expression(m, unreal.MaterialExpressionTextureCoordinate, -700, -200)
tm = L.create_material_expression(m, unreal.MaterialExpressionTime, -700, -100)
tm.set_editor_property("ignore_pause", True)
md = L.create_material_expression(m, unreal.MaterialExpressionScalarParameter, -700, 0)
md.set_editor_property("parameter_name", "Mode")
st = L.create_material_expression(m, unreal.MaterialExpressionSceneTexture, -700, 100)
st.set_editor_property("scene_texture_id", unreal.SceneTextureId.PPI_POST_PROCESS_INPUT0)
L.connect_material_expressions(uv, "", cu, "UV")
L.connect_material_expressions(tm, "", cu, "T")
L.connect_material_expressions(md, "", cu, "Mode")
L.connect_material_expressions(st, "Color", cu, "Dummy")
L.connect_material_property(cu, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
L.recompile_material(m)
unreal.EditorAssetLibrary.save_asset(path)
unreal.log("Lunar retro pp: ok")
