# Blender: low poly factory + tools for Lunar Dust Co. (palette UVs, +X = Unreal forward, 1 unit = 1 m, origin on the ground).
# Drone terminal, conveyor belt (1 x 1 m cell, moves items toward +X), press (dust -> bricks, input at -X, output at +X),
# sell pad, dust bag, brick, hand drill and bat (held tools, origin = grip). Run: blender -b --python make_factory_blender.py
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

# drone terminal: plinth, column, landing pad for drones on top, screen, little radar
reset()
box((0, 0, 0.15), (1.0, 1.0, 0.3), "dark")
box((0, 0, 0.32), (0.9, 0.9, 0.04), "orange")
cyl((0, 0, 0.85), 0.16, 1.0, "grey", 10)
cyl((0, 0, 1.4), 0.55, 0.1, "dark", 12)
cyl((0, 0, 1.46), 0.42, 0.03, "orange", 12)
for k in range(4):
    a = math.radians(45 + 90 * k)
    cyl((0.5 * math.cos(a), 0.5 * math.sin(a), 1.47), 0.04, 0.04, "blue", 6)
box((0.2, 0, 0.8), (0.06, 0.4, 0.3), "dark", (0, math.radians(-15), 0))
box((0.235, 0, 0.8), (0.01, 0.34, 0.24), "blue", (0, math.radians(-15), 0))
cyl((-0.1, 0.25, 1.62), 0.015, 0.25, "grey", 5)
cone((-0.1, 0.25, 1.78), 0.12, 0.02, 0.08, "white", 8, (math.radians(30), 0, 0))
export("SM_DroneTerminal")

# conveyor belt cell: frame, dark belt, orange chevron showing the direction (+X), four legs
reset()
for y in (-0.38, 0.38):
    box((0, y, 0.22), (1.0, 0.07, 0.24), "grey")
box((0, 0, 0.31), (1.0, 0.7, 0.05), "dark")
for x in (-0.42, 0.42):
    cyl((x, 0, 0.31), 0.045, 0.72, "grey", 8, (math.radians(90), 0, 0))
for x in (-0.4, 0.4):
    for y in (-0.36, 0.36):
        box((x, y, 0.06), (0.06, 0.06, 0.12), "dark")
box((0.06, 0.1, 0.345), (0.04, 0.24, 0.012), "orange", (0, 0, math.radians(50)))  # ">" pointing +X
box((0.06, -0.1, 0.345), (0.04, 0.24, 0.012), "orange", (0, 0, math.radians(-50)))
export("SM_Belt")

# press: body, top housing with piston, input hopper at the back (-X), output slot at the front (+X)
reset()
box((0, 0, 0.5), (0.86, 0.86, 1.0), "grey")
box((0, 0, 1.15), (0.7, 0.7, 0.3), "dark")
cyl((0, 0, 1.45), 0.08, 0.35, "white", 8)
box((0, 0, 1.64), (0.3, 0.3, 0.06), "dark")
bpy.ops.mesh.primitive_cone_add(vertices=4, radius1=0.38, radius2=0.18, depth=0.4, location=(-0.42, 0, 0.62), rotation=(0, math.radians(-90), math.radians(45))); paint(bpy.context.object, "orange")
box((0.44, 0, 0.36), (0.04, 0.6, 0.18), "dark")
for z in (0.12, 0.88):
    box((0, 0, z), (0.9, 0.9, 0.05), "orange")
box((0.44, 0.3, 0.75), (0.02, 0.12, 0.12), "blue")
export("SM_Press")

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

# hand drill (tip toward +X), origin at the grip
reset()
box((0.05, 0, 0.06), (0.18, 0.09, 0.1), "grey")
box((0.0, 0, -0.02), (0.05, 0.05, 0.12), "dark", (0, math.radians(15), 0))
box((0.16, 0, 0.06), (0.04, 0.07, 0.07), "orange")
cone((0.26, 0, 0.06), 0.03, 0.004, 0.16, "white", 8, Y90)
export("SM_HandDrill")

# bat along +X, origin at the grip
reset()
cyl((0.12, 0, 0), 0.018, 0.26, "dark", 8, Y90)
cone((0.52, 0, 0), 0.03, 0.05, 0.56, "grey", 8, Y90)
cyl((0.25, 0, 0), 0.024, 0.05, "orange", 8, Y90)
cyl((0.0, 0, 0), 0.03, 0.02, "dark", 8, Y90)
export("SM_Bat")
