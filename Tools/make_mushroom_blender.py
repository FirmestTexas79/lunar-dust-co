# Blender: SM_MeteorSecret = houba se zeleným kloboukem, která vyrostla v puklině velkého meteoritu (hra ji tam dá sama).
# Skutečná hloubka povrchu: síť je jemně rozdělená a posunutá šumem (displacement je přímo v geometrii, ne jen v textuře).
# Dva materiálové sloty: 0 = klobouk (zelený, lesklý), 1 = třeň (krémová). 1 jednotka = 1 m, origin dole uprostřed, výška asi 0,6 m.
# Spuštění: blender -b --python make_mushroom_blender.py   (LUNAR_OUT = složka pro FBX, výchozí ../Art)
import bpy, bmesh, math, os
from mathutils import Vector, noise

OUT = os.environ.get("LUNAR_OUT", os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Art"))
bpy.ops.wm.read_factory_settings(use_empty=True)

def lathe(profile, segs, name):
    """Rotační těleso z profilu [(poloměr, výška), ...] odspodu nahoru."""
    bm = bmesh.new()
    rings = []
    for r, z in profile:
        ring = [bm.verts.new((r * math.cos(a), r * math.sin(a), z)) for a in (2 * math.pi * i / segs for i in range(segs))]
        rings.append(ring)
    for a, b in zip(rings, rings[1:]):
        for i in range(segs):
            bm.faces.new((a[i], a[(i + 1) % segs], b[(i + 1) % segs], b[i]))
    bm.faces.new(list(reversed(rings[0])))
    bm.faces.new(rings[-1])
    me = bpy.data.meshes.new(name); bm.to_mesh(me); bm.free()
    o = bpy.data.objects.new(name, me); bpy.context.collection.objects.link(o)
    return o

def bumpy(o, level, amp, scale, seed):
    """Rozdělí síť a posune vrcholy šumem podél normály (hloubka povrchu)."""
    m = o.modifiers.new("Sub", 'SUBSURF'); m.levels = level; m.render_levels = level
    bpy.context.view_layer.objects.active = o; bpy.ops.object.modifier_apply(modifier="Sub")
    for v in o.data.vertices:
        p = v.co * scale + Vector((seed, seed * 0.7, seed * 1.3))
        d = noise.noise(p) * 0.65 + noise.noise(p * 3.1) * 0.35
        v.co += v.normal * d * amp
    for p in o.data.polygons: p.use_smooth = True

# třeň: baculatá, dole širší a zaoblená, nahoře se zužuje pod klobouk
stem = lathe([(0.0, 0.0), (0.10, 0.0), (0.15, 0.03), (0.17, 0.10), (0.16, 0.20), (0.14, 0.30), (0.125, 0.38), (0.12, 0.42), (0.0, 0.42)], 32, "Stem")
bumpy(stem, 2, 0.012, 11.0, 1.0)
# klobouk: plochá kopule s převislým okrajem a lupeny zespodu
cap = lathe([(0.0, 0.34), (0.12, 0.345), (0.22, 0.36), (0.27, 0.39), (0.285, 0.43), (0.27, 0.48), (0.22, 0.53), (0.14, 0.565), (0.0, 0.58)], 40, "Cap")
bumpy(cap, 2, 0.013, 9.0, 5.0)

for o, name, col in ((cap, "M_MushroomCap", (0.22, 0.55, 0.12, 1)), (stem, "M_MushroomStem", (0.85, 0.78, 0.62, 1))):
    m = bpy.data.materials.new(name); m.use_nodes = True
    b = m.node_tree.nodes["Principled BSDF"]; b.inputs["Base Color"].default_value = col; b.inputs["Roughness"].default_value = 0.25
    o.data.materials.append(m)

bpy.ops.object.select_all(action='DESELECT')
cap.select_set(True); stem.select_set(True); bpy.context.view_layer.objects.active = cap
bpy.ops.object.join(); o = bpy.context.object; o.name = "SM_MeteorSecret"
bpy.ops.export_scene.fbx(filepath=os.path.join(OUT, "SM_MeteorSecret.fbx"), use_selection=True, mesh_smooth_type='FACE')
print("MODEL_OK SM_MeteorSecret", len(o.data.polygons), [round(v, 2) for v in o.dimensions])
