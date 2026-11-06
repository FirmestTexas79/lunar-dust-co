# Blender: SM_MeteorSecret = houba se zeleným kloboukem, která vyrostla v puklině velkého meteoritu (hra ji tam dá sama).
# Skutečná hloubka povrchu: síť je jemně rozdělená a posunutá šumem (displacement je přímo v geometrii, ne jen v textuře).
# Dva objekty: Cap (zelená porovitá čepice, lesklá) a Stem (krémová třeň). 1 jednotka = 1 m, origin dole uprostřed, výška asi 0,64 m.
# Spuštění: blender -b --python make_mushroom_blender.py   (LUNAR_OUT = složka pro FBX, výchozí ../Art)
import bpy, bmesh, math, os
from mathutils import Vector, noise

OUT = os.environ.get("LUNAR_OUT", os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Art"))
bpy.ops.wm.read_factory_settings(use_empty=True)

def lathe(profile, segs, name):
    """Rotační těleso z profilu [(poloměr, výška), ...] odspodu nahoru; poloměr 0 na konci = špička z trojúhelníků (čistý pól)."""
    bm = bmesh.new()
    rings = []
    for r, z in profile:
        if r == 0.0: rings.append(bm.verts.new((0, 0, z)))
        else: rings.append([bm.verts.new((r * math.cos(a), r * math.sin(a), z)) for a in (2 * math.pi * i / segs for i in range(segs))])
    for a, b in zip(rings, rings[1:]):
        for i in range(segs):
            j = (i + 1) % segs
            if isinstance(a, list) and isinstance(b, list): bm.faces.new((a[i], a[j], b[j], b[i]))
            elif isinstance(b, list): bm.faces.new((a, b[j], b[i]))
            else: bm.faces.new((a[i], a[j], b))
    if isinstance(rings[0], list): bm.faces.new(list(reversed(rings[0])))
    if isinstance(rings[-1], list): bm.faces.new(rings[-1])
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

# třeň: zavalitá a baculatá, dole nejširší, nahoře se mírně zužuje pod klobouk
stem = lathe([(0.15, 0.0), (0.21, 0.03), (0.235, 0.10), (0.23, 0.19), (0.21, 0.27), (0.19, 0.33), (0.18, 0.36)], 40, "Stem")
bumpy(stem, 2, 0.01, 10.0, 1.0)
# klobouk: tlustá zakulacená čepice s převislým okrajem
cap = lathe([(0.14, 0.29), (0.26, 0.305), (0.33, 0.34), (0.355, 0.40), (0.35, 0.47), (0.31, 0.54), (0.23, 0.6), (0.12, 0.63), (0.06, 0.638), (0.0, 0.64)], 48, "Cap")

def pores(o, voxel, depth, scale, seed):
    """Porovitý povrch: síť se přepočítá na rovnoměrnou mřížku (voxel remesh, bez švů u pólu) a kolem náhodných bodů
    (Voronoi) se vymáčknou drobné tečky dovnitř."""
    m = o.modifiers.new("Sub", 'SUBSURF'); m.levels = 2
    bpy.context.view_layer.objects.active = o; bpy.ops.object.modifier_apply(modifier="Sub")
    m = o.modifiers.new("Remesh", 'REMESH'); m.mode = 'VOXEL'; m.voxel_size = voxel; m.use_smooth_shade = True
    bpy.ops.object.modifier_apply(modifier="Remesh")
    for v in o.data.vertices:
        p = v.co * scale + Vector((seed, seed * 0.7, seed * 1.3))
        d = noise.voronoi(p)[0][0]                              # vzdálenost k nejbližšímu středu póru (v jednotkách mřížky)
        r = 0.3 + 0.1 * noise.noise(p * 0.37)                   # póry nestejně velké
        dent = max(0.0, 1.0 - d / r)
        v.co += v.normal * (-depth * dent * dent * (3 - 2 * dent) + 0.004 * noise.noise(p * 0.2))
    for p in o.data.polygons: p.use_smooth = True

pores(cap, 0.008, 0.008, 30.0, 5.0)

for o, name, col in ((cap, "M_MushroomCap", (0.22, 0.55, 0.12, 1)), (stem, "M_MushroomStem", (0.85, 0.78, 0.62, 1))):
    m = bpy.data.materials.new(name); m.use_nodes = True
    b = m.node_tree.nodes["Principled BSDF"]; b.inputs["Base Color"].default_value = col; b.inputs["Roughness"].default_value = 0.25
    o.data.materials.append(m)

# dva samostatné objekty (čepice a třeň); do Unrealu se importují jako jeden mesh se dvěma materiály
cap.name = "Cap"; stem.name = "Stem"
bpy.ops.object.select_all(action='DESELECT')
cap.select_set(True); stem.select_set(True); bpy.context.view_layer.objects.active = cap
bpy.ops.export_scene.fbx(filepath=os.path.join(OUT, "SM_MeteorSecret.fbx"), use_selection=True, mesh_smooth_type='FACE')
print("MODEL_OK SM_MeteorSecret", len(cap.data.polygons) + len(stem.data.polygons), [round(v, 2) for v in cap.dimensions], [round(v, 2) for v in stem.dimensions])
