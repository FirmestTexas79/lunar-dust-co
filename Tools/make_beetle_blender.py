# Blender: low poly space beetle for Lunar Dust Co. (enemy). Faces +X (= Unreal forward). Palette UVs (T_Palette 2x3 cells).
import bpy, bmesh, math
from mathutils import Vector

bpy.ops.wm.read_factory_settings(use_empty=True)
CELL = {"grey": (0.25, 0.83), "dark": (0.75, 0.83), "white": (0.25, 0.49), "orange": (0.75, 0.49), "blue": (0.25, 0.16), "sand": (0.75, 0.16)}
parts = []

def paint(obj, col):
    me = obj.data
    if not me.uv_layers:
        me.uv_layers.new()
    for l in me.uv_layers.active.data:
        l.uv = CELL[col]
    for p in me.polygons:
        p.use_smooth = False
    parts.append(obj)

def blob(loc, scale, col, seg=10, rings=6):
    bpy.ops.mesh.primitive_uv_sphere_add(segments=seg, ring_count=rings, location=loc)
    o = bpy.context.object
    o.scale = scale
    paint(o, col)
    return o

def rod(a, b, r, col, verts=5):
    a, b = Vector(a), Vector(b)
    d = b - a
    bpy.ops.mesh.primitive_cylinder_add(vertices=verts, radius=r, depth=d.length, location=(a + b) / 2)
    o = bpy.context.object
    o.rotation_mode = 'QUATERNION'
    o.rotation_quaternion = Vector((0, 0, 1)).rotation_difference(d.normalized())
    paint(o, col)
    return o

# body: big dark shell (abdomen), grey thorax, dark head
blob((-0.18, 0, 0.36), (0.55, 0.36, 0.24), "dark", 12, 7)
blob((0.30, 0, 0.36), (0.20, 0.26, 0.16), "grey", 10, 6)
blob((0.52, 0, 0.33), (0.13, 0.16, 0.11), "dark", 8, 5)
# orange split line and two stripes on the shell
def shell_z(x, y):
    k = 1 - ((x + 0.18) / 0.55) ** 2 - (y / 0.36) ** 2
    return 0.36 + 0.24 * math.sqrt(max(k, 0)) + 0.01
def stripe(y, x0, x1, r):
    xs = [x0 + (x1 - x0) * i / 5 for i in range(6)]
    for a, b in zip(xs, xs[1:]):
        rod((a, y, shell_z(a, y)), (b, y, shell_z(b, y)), r, "orange", 4)
stripe(0.0, -0.62, 0.30, 0.022)
for y in (-0.17, 0.17):
    stripe(y, -0.50, 0.05, 0.018)
# glowing blue eyes
for y in (-0.09, 0.09):
    blob((0.61, y, 0.37), (0.045, 0.045, 0.045), "blue", 6, 4)
# mandibles
for s in (-1, 1):
    rod((0.60, s * 0.07, 0.28), (0.78, s * 0.03, 0.26), 0.022, "orange", 4)
# antennae
for s in (-1, 1):
    rod((0.58, s * 0.06, 0.42), (0.80, s * 0.20, 0.62), 0.012, "grey", 4)
    blob((0.80, s * 0.20, 0.62), (0.03, 0.03, 0.03), "orange", 6, 4)
# six legs, two segments each, feet on the ground (z = 0)
for x in (0.30, 0.05, -0.22):
    for s in (-1, 1):
        root = (x, s * 0.22, 0.30)
        knee = (x + 0.05, s * 0.48, 0.42)
        foot = (x + (0.12 if x > 0.1 else -0.06), s * 0.66, 0.0)
        rod(root, knee, 0.03, "grey")
        rod(knee, foot, 0.022, "dark")

bpy.ops.object.select_all(action='DESELECT')
for o in parts:
    o.select_set(True)
bpy.context.view_layer.objects.active = parts[0]
bpy.ops.object.join()
o = bpy.context.object
o.name = "SM_Beetle"
bpy.ops.object.transform_apply(location=False, rotation=True, scale=True)
mat = bpy.data.materials.new("M_Palette")
o.data.materials.append(mat)
bpy.ops.export_scene.fbx(filepath=r"C:\dev\models_v2\SM_Beetle.fbx", use_selection=True, mesh_smooth_type='FACE')
print("BEETLE_OK", len(o.data.polygons), [round(v, 2) for v in o.dimensions])
