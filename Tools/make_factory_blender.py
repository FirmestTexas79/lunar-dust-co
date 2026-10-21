# Blender: low poly factory + tools for Lunar Dust Co. (palette UVs, +X = Unreal forward, 1 unit = 1 m, origin on the ground).
# Sell pad, dust bag, brick and bat (held tool, origin = grip). Terminal, belt, press and drill moved to make_models_v3_blender.py. Run: blender -b --python make_factory_blender.py
import bpy, math
from mathutils import Vector

CELL = {"grey": (0.25, 0.83), "dark": (0.75, 0.83), "white": (0.25, 0.49), "orange": (0.75, 0.49), "blue": (0.25, 0.16), "sand": (0.75, 0.16)}
OUT = r"C:\dev\models_v2"
P = []

def reset():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    P.clear()

def paint(o, col):
    if not o.data.uv_layers: o.data.uv_layers.new()
    for l in o.data.uv_layers.active.data: l.uv = CELL[col]
    for p in o.data.polygons: p.use_smooth = False
    P.append(o); return o

def box(loc, size, col, rot=(0, 0, 0)):
    bpy.ops.mesh.primitive_cube_add(size=1, location=loc, rotation=rot); o = bpy.context.object; o.scale = size; return paint(o, col)

def cyl(loc, r, h, col, verts=10, rot=(0, 0, 0)):
    bpy.ops.mesh.primitive_cylinder_add(vertices=verts, radius=r, depth=h, location=loc, rotation=rot); return paint(bpy.context.object, col)

def cone(loc, r1, r2, h, col, verts=10, rot=(0, 0, 0)):
    bpy.ops.mesh.primitive_cone_add(vertices=verts, radius1=r1, radius2=r2, depth=h, location=loc, rotation=rot); return paint(bpy.context.object, col)

def export(name):
    bpy.ops.object.select_all(action='DESELECT')
    for o in P: o.select_set(True)
    bpy.context.view_layer.objects.active = P[0]
    bpy.ops.object.join(); o = bpy.context.object; o.name = name
    bpy.ops.object.transform_apply(location=False, rotation=True, scale=True)
    o.data.materials.append(bpy.data.materials.new("M_Palette"))
    bpy.ops.export_scene.fbx(filepath=OUT + "\\" + name + ".fbx", use_selection=True, mesh_smooth_type='FACE')
    print("FAB_OK", name, len(o.data.polygons), [round(v, 2) for v in o.dimensions])

Y90 = (0, math.radians(90), 0)

# sell pad: low platform with an orange rim and a credit sign
reset()
box((0, 0, 0.07), (0.95, 0.95, 0.14), "dark")
box((0, 0, 0.15), (0.75, 0.75, 0.02), "orange")
cyl((0.35, 0.35, 0.6), 0.03, 0.9, "grey", 6)
cyl((0.35, 0.35, 1.1), 0.18, 0.04, "orange", 14, (math.radians(90), 0, 0))
cyl((0.35, 0.33, 1.1), 0.12, 0.02, "white", 14, (math.radians(90), 0, 0))
export("SM_SellPad")

# items
reset()
bpy.ops.mesh.primitive_uv_sphere_add(segments=8, ring_count=5, location=(0, 0, 0.09)); o = bpy.context.object; o.scale = (0.15, 0.13, 0.09); paint(o, "sand")
cyl((0, 0, 0.19), 0.03, 0.05, "dark", 6)
export("SM_DustBag")
reset()
box((0, 0, 0.075), (0.3, 0.2, 0.15), "white")
box((0, 0, 0.152), (0.12, 0.08, 0.005), "orange")
export("SM_Brick")

# bat along +X, origin at the grip
reset()
cyl((0.12, 0, 0), 0.018, 0.26, "dark", 8, Y90)
cone((0.52, 0, 0), 0.03, 0.05, 0.56, "grey", 8, Y90)
cyl((0.25, 0, 0), 0.024, 0.05, "orange", 8, Y90)
cyl((0.0, 0, 0), 0.03, 0.02, "dark", 8, Y90)
export("SM_Bat")
