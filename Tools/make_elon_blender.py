# Blender: "Elon Musk 2.0", PS1 loutka do cutscény konce hry. Kvádry potažené jedním atlasem 128x128 (Art/T_Elon.png
# z Tools/make_elon_atlas.py: obličej z fotky, vlasy, oblek, ruce). 1 jednotka = 1 m, kouká k +X, Unreal Y = -Blender y.
#   SM_Elon_Body  tělo (boty, nohavice, sako, rukávy, ruce, krk), origin na zemi
#   SM_Elon_Head  hlava bez čelisti + tmavá ústa uvnitř, origin v krku (z 1,66 nad zemí): kolem něj sebou hlava trhá
#   SM_Elon_Jaw   čelist (spodní ret a brada z fotky), origin v zadní horní hraně: při mluvení se pootevře
# Spuštění: blender -b --python make_elon_blender.py   (LUNAR_OUT = složka pro FBX, výchozí ../Art)
import bpy, bmesh, os

OUT = os.environ.get("LUNAR_OUT", os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Art"))
TEX = 128.0
# oblasti atlasu v pixelech (x0, y0, x1, y1)
FACE_UP, FACE_JAW = (0, 0, 40, 51), (0, 51, 40, 64)
HEAD_SIDE, HEAD_BACK, HAIR_TOP = (40, 0, 72, 51), (72, 0, 112, 48), (112, 0, 128, 16)
TORSO_F, TORSO_B, SLEEVE, PANTS = (0, 64, 48, 112), (48, 64, 80, 112), (80, 64, 96, 112), (96, 64, 112, 112)
SKIN, SHOES, MOUTH, NECK = (112, 64, 128, 80), (112, 80, 128, 96), (112, 96, 128, 112), (0, 112, 16, 128)
P = []

def reset():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    P.clear()

def tbox(lo, hi, front, back=None, side=None, top=None, bottom=None):
    """Kvádr od rohu lo do hi, každá stěna dostane celou svou oblast atlasu (front = +X, obraz zpříma při pohledu zvenku).
    Boky mají u od předku dozadu (oba stejně, levý je tedy zrcadlený)."""
    back = back or front; side = side or back; top = top or side; bottom = bottom or top
    bm = bmesh.new(); uvl = bm.loops.layers.uv.new()
    (x0, y0, z0), (x1, y1, z1) = lo, hi
    V = {}
    for i, x in enumerate((x0, x1)):
        for j, y in enumerate((y0, y1)):
            for k, z in enumerate((z0, z1)):
                V[i, j, k] = bm.verts.new((x, y, z))
    def quad(vs, rect, us, vs_):
        f = bm.faces.new(vs)
        rx0, ry0, rx1, ry1 = rect
        for loop, u, v in zip(f.loops, us, vs_):
            loop[uvl].uv = ((rx0 + (rx1 - rx0) * u) / TEX, 1.0 - (ry0 + (ry1 - ry0) * (1.0 - v)) / TEX)
    # +X (předek): u roste s +y
    quad([V[1, 0, 0], V[1, 1, 0], V[1, 1, 1], V[1, 0, 1]], front, (0, 1, 1, 0), (0, 0, 1, 1))
    # -X (záda): u roste s -y
    quad([V[0, 1, 0], V[0, 0, 0], V[0, 0, 1], V[0, 1, 1]], back, (0, 1, 1, 0), (0, 0, 1, 1))
    # +y a -y (boky): u od předku (+x) dozadu
    quad([V[0, 1, 0], V[0, 1, 1], V[1, 1, 1], V[1, 1, 0]], side, (1, 1, 0, 0), (0, 1, 1, 0))
    quad([V[1, 0, 0], V[1, 0, 1], V[0, 0, 1], V[0, 0, 0]], side, (0, 0, 1, 1), (0, 1, 1, 0))
    quad([V[0, 0, 1], V[1, 0, 1], V[1, 1, 1], V[0, 1, 1]], top, (1, 1, 0, 0), (0, 1, 1, 0))
    quad([V[0, 1, 0], V[1, 1, 0], V[1, 0, 0], V[0, 0, 0]], bottom, (0, 1, 1, 0), (1, 1, 0, 0))
    bm.normal_update()
    me = bpy.data.meshes.new("m"); bm.to_mesh(me); bm.free()
    for p in me.polygons: p.use_smooth = False
    o = bpy.data.objects.new("o", me); bpy.context.collection.objects.link(o)
    P.append(o); return o

def export(name):
    bpy.ops.object.select_all(action='DESELECT')
    for o in P: o.select_set(True)
    bpy.context.view_layer.objects.active = P[0]
    bpy.ops.object.join(); o = bpy.context.object; o.name = name
    o.data.materials.append(bpy.data.materials.new("M_Elon"))
    bpy.ops.export_scene.fbx(filepath=os.path.join(OUT, name + ".fbx"), use_selection=True, mesh_smooth_type='FACE')
    print("MODEL_OK", name, len(o.data.polygons), [round(v, 2) for v in o.dimensions])

def B(cx, cy, cz, sx, sy, sz):  # střed a rozměr -> rohy
    return (cx - sx / 2, cy - sy / 2, cz - sz / 2), (cx + sx / 2, cy + sy / 2, cz + sz / 2)

# ---------- tělo ----------
reset()
for y in (-0.11, 0.11):
    tbox(*B(0.05, y, 0.045, 0.3, 0.13, 0.09), SHOES)                                   # boty
    tbox(*B(0.0, y, 0.52, 0.16, 0.16, 0.86), PANTS)                                    # nohavice
tbox(*B(0.0, 0.0, 1.27, 0.27, 0.5, 0.66), TORSO_F, TORSO_B, TORSO_B, TORSO_B, TORSO_B)  # sako
tbox(*B(0.0, 0.0, 0.97, 0.29, 0.52, 0.08), TORSO_B)                                    # spodní lem saka
for y in (-0.32, 0.32):
    tbox(*B(0.02, y, 1.27, 0.14, 0.14, 0.6), SLEEVE)                                    # rukávy
    tbox(*B(0.03, y, 0.91, 0.1, 0.09, 0.14), SKIN)                                      # ruce
tbox(*B(0.0, 0.0, 1.63, 0.13, 0.13, 0.08), NECK)                                       # krk
export("SM_Elon_Body")

# ---------- hlava (origin v krku): lebka s obličejem, ústa uvnitř ----------
reset()
W, D, HJ, HS = 0.3, 0.3, 0.08, 0.32                                                    # šířka, hloubka, výška čelisti, výška lebky
tbox((-D / 2, -W / 2, HJ), (D / 2, W / 2, HJ + HS), FACE_UP, HEAD_BACK, HEAD_SIDE, HAIR_TOP, MOUTH)
tbox((-D / 2 + 0.02, -W / 2 + 0.02, 0.0), (D / 2 - 0.015, W / 2 - 0.02, HJ + 0.01), MOUTH)  # tmavá ústa, vidět jen při otevřené puse
export("SM_Elon_Head")

# ---------- čelist (origin v zadní horní hraně, tj. v hlavě v bodě x = -D/2, z = HJ) ----------
reset()
tbox((0.0, -W / 2 + 0.005, -HJ), (D, W / 2 - 0.005, 0.0), FACE_JAW, SKIN, SKIN, MOUTH, SKIN)
export("SM_Elon_Jaw")
print("JAW_PIVOT", -D / 2, HJ, "NECK_Z", 1.67)
