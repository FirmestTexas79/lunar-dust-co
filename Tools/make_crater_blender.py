# Blender: low poly terrain of the crater location (location 3) + an old lander. 1 unit = 1 m, +X = Unreal forward (Blender -Y = Unreal +Y).
# Origin = crater centre (world X 15000, Y -270 cm). The flat crater floor and every flat bit (height ~0) is left OUT of the mesh,
# so the game's voxel ground with its dust and the dig spot shows there. Run: blender -b --python make_crater_blender.py
import bpy, bmesh, math, random
from mathutils import Vector

CELL = {"grey": (0.25, 0.83), "dark": (0.75, 0.83), "white": (0.25, 0.49), "orange": (0.75, 0.49), "blue": (0.25, 0.16), "sand": (0.75, 0.16)}
OUT = r"C:\dev\models_v2"
rnd = random.Random(11)

# region of location 3 in crater-local metres (world X 8000..22000, Y -6000..6000 cm; Unreal Y = -Blender y)
X0, X1 = -70.0, 70.0
Y0, Y1 = -62.0, 57.0   # Blender y = -(Unreal y): Unreal -6000..6000 cm around -270 cm
STEP = 2.0

def smooth(t):
    t = max(0.0, min(1.0, t))
    return t * t * (3 - 2 * t)

hills = [(rnd.uniform(-60, 65), rnd.uniform(-58, 55), rnd.uniform(2.0, 6.5), rnd.uniform(7, 16)) for _ in range(22)]
pits = [(rnd.uniform(-40, 60), rnd.uniform(-55, 50), rnd.uniform(3, 6)) for _ in range(6)]
waves = [(rnd.uniform(0.04, 0.12), rnd.uniform(0.04, 0.12), rnd.uniform(0, 6.28), rnd.uniform(0.3, 0.7)) for _ in range(5)]

def height(x, y):
    r = math.hypot(x, y)
    ang = math.atan2(y, x)
    if r < 20.0:
        return 0.0                                                     # crater floor: the game's ground
    gap = 1.0 - 0.85 * math.exp(-((abs(abs(ang) - math.pi)) / 0.32) ** 2)  # breach in the rim toward the west (where you come from)
    if r < 30.0:
        h = 7.0 * smooth((r - 20.0) / 10.0) ** 1.4 * gap
    elif r < 52.0:
        h = (7.0 - 5.5 * smooth((r - 30.0) / 22.0)) * gap
    else:
        h = 1.5 * gap
    for hx, hy, hh, hr in hills:
        if math.hypot(hx, hy) > 34.0:                                  # no hills inside the crater
            h += hh * math.exp(-((x - hx) ** 2 + (y - hy) ** 2) / (hr * hr))
    for a, b, ph, amp in waves:
        h += amp * math.sin(a * x + b * y + ph)
    for px, py, pr in pits:                                            # small craters: a bowl with a little rim
        d = math.hypot(x - px, y - py) / pr
        if d < 1.6 and math.hypot(px, py) > 36.0:
            h += -1.2 * max(0.0, 1 - d * d) + 0.5 * math.exp(-((d - 1.05) / 0.25) ** 2)
    h *= smooth((x - X0) / 18.0)                                        # flat toward the west edge (entrance from location 2)
    return max(0.0, h)

bpy.ops.wm.read_factory_settings(use_empty=True)
me = bpy.data.meshes.new("SM_CraterTerrain")
bm = bmesh.new()
nx, ny = int((X1 - X0) / STEP) + 1, int((Y1 - Y0) / STEP) + 1
grid = []
for j in range(ny):
    row = []
    for i in range(nx):
        x, y = X0 + i * STEP, Y0 + j * STEP
        if 0 < i < nx - 1 and 0 < j < ny - 1:
            x += rnd.uniform(-0.45, 0.45); y += rnd.uniform(-0.45, 0.45)   # less regular facets
        row.append(bm.verts.new((x, y, height(x, y))))
    grid.append(row)
for j in range(ny - 1):
    for i in range(nx - 1):
        v = [grid[j][i], grid[j][i + 1], grid[j + 1][i + 1], grid[j + 1][i]]
        if max(q.co.z for q in v) < 0.05:
            continue                                                   # flat: the voxel ground shows here
        if (i + j) % 2:
            bm.faces.new((v[0], v[1], v[2])); bm.faces.new((v[0], v[2], v[3]))
        else:
            bm.faces.new((v[0], v[1], v[3])); bm.faces.new((v[1], v[2], v[3]))
for v in [v for v in bm.verts if not v.link_faces]:
    bm.verts.remove(v)
for v in bm.verts:                                                     # tuck the rim of the mesh a bit under the dust
    if v.co.z < 0.05:
        v.co.z = -0.3
uv = bm.loops.layers.uv.new()
for f in bm.faces:
    steep = f.normal.z < 0.8 if f.normal.length > 0 else False
    for l in f.loops:
        l[uv].uv = CELL["grey"]
    f.smooth = False
bm.to_mesh(me)
bm.free()
o = bpy.data.objects.new("SM_CraterTerrain", me)
bpy.context.collection.objects.link(o)
o.data.materials.append(bpy.data.materials.new("M_Palette"))
bpy.ops.object.select_all(action='DESELECT'); o.select_set(True); bpy.context.view_layer.objects.active = o
bpy.ops.export_scene.fbx(filepath=OUT + r"\SM_CraterTerrain.fbx", use_selection=True, mesh_smooth_type='FACE')
print("CRATER_OK", len(me.polygons), [round(v, 1) for v in o.dimensions])

# ---------- SM_Lander: old lunar lander (gold foil descent stage, grey ascent stage, 4 legs with pads, ladder). Origin on the ground.
bpy.ops.wm.read_factory_settings(use_empty=True)
parts = []
def paint(obj, col):
    if not obj.data.uv_layers: obj.data.uv_layers.new()
    for l in obj.data.uv_layers.active.data: l.uv = CELL[col]
    for p in obj.data.polygons: p.use_smooth = False
    parts.append(obj); return obj
def rod(a, b, r, col, verts=6):
    a, b = Vector(a), Vector(b); d = b - a
    bpy.ops.mesh.primitive_cylinder_add(vertices=verts, radius=r, depth=d.length, location=(a + b) / 2)
    o = bpy.context.object; o.rotation_mode = 'QUATERNION'; o.rotation_quaternion = Vector((0, 0, 1)).rotation_difference(d.normalized())
    return paint(o, col)
bpy.ops.mesh.primitive_cylinder_add(vertices=8, radius=1.9, depth=1.5, location=(0, 0, 1.75)); paint(bpy.context.object, "orange")   # descent stage
bpy.ops.mesh.primitive_cylinder_add(vertices=8, radius=1.95, depth=0.12, location=(0, 0, 2.55)); paint(bpy.context.object, "dark")
bpy.ops.mesh.primitive_cube_add(size=1, location=(0, 0, 3.4)); o = bpy.context.object; o.scale = (2.2, 2.6, 1.6); paint(o, "grey")       # ascent stage
bpy.ops.mesh.primitive_cube_add(size=1, location=(1.15, 0, 3.55)); o = bpy.context.object; o.scale = (0.25, 1.2, 0.7); paint(o, "white")
for y in (-0.35, 0.35):
    bpy.ops.mesh.primitive_cube_add(size=1, location=(1.29, y, 3.75)); o = bpy.context.object; o.scale = (0.02, 0.35, 0.3); paint(o, "dark")  # windows
bpy.ops.mesh.primitive_cube_add(size=1, location=(1.29, 0, 3.0)); o = bpy.context.object; o.scale = (0.03, 0.8, 0.8); paint(o, "dark")  # hatch
rod((0, 0.9, 4.2), (0, 0.9, 5.0), 0.03, "grey"); bpy.ops.mesh.primitive_cone_add(vertices=8, radius1=0.45, depth=0.25, location=(0, 0.9, 5.05)); paint(bpy.context.object, "white")  # dish
for k in range(4):
    a = math.radians(45 + 90 * k)
    top = (1.5 * math.cos(a), 1.5 * math.sin(a), 2.2); foot = (3.0 * math.cos(a), 3.0 * math.sin(a), 0.12)
    rod(top, foot, 0.08, "grey")
    rod((1.7 * math.cos(a), 1.7 * math.sin(a), 1.1), ((foot[0] + top[0]) / 2, (foot[1] + top[1]) / 2, 1.1), 0.04, "grey")
    bpy.ops.mesh.primitive_cylinder_add(vertices=8, radius=0.42, depth=0.12, location=foot); paint(bpy.context.object, "grey")
for i in range(6):                                                     # ladder on the +X leg
    t = (i + 1) / 7.0
    a = (1.5 + 1.5 * t, 0, 2.2 - 2.1 * t)
    rod((a[0], -0.3, a[2]), (a[0], 0.3, a[2]), 0.025, "white", 5)
rod((1.5, -0.3, 2.2), (3.0, -0.3, 0.1), 0.03, "white", 5); rod((1.5, 0.3, 2.2), (3.0, 0.3, 0.1), 0.03, "white", 5)
bpy.ops.object.select_all(action='DESELECT')
for o in parts: o.select_set(True)
bpy.context.view_layer.objects.active = parts[0]
bpy.ops.object.join(); o = bpy.context.object; o.name = "SM_Lander"
bpy.ops.object.transform_apply(location=False, rotation=True, scale=True)
o.data.materials.append(bpy.data.materials.new("M_Palette"))
bpy.ops.export_scene.fbx(filepath=OUT + r"\SM_Lander.fbx", use_selection=True, mesh_smooth_type='FACE')
print("LANDER_OK", len(o.data.polygons), [round(v, 2) for v in o.dimensions])
