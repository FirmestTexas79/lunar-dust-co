# Blender: low poly props for Lunar Dust Co. - Starlink-style dish, comm terminal, crashed module with a window and a skeleton inside.
# Palette UVs (T_Palette 2x3 cells), +X = Unreal forward, 1 unit = 1 m. Run: blender -b --python make_props2.py
import bpy, bmesh, math
from mathutils import Vector

CELL = {"grey": (0.25, 0.83), "dark": (0.75, 0.83), "white": (0.25, 0.49), "orange": (0.75, 0.49), "blue": (0.25, 0.16), "sand": (0.75, 0.16)}
OUT = r"C:\dev\models_v2"

def reset():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    return []

def paint(obj, col, parts):
    me = obj.data
    if not me.uv_layers:
        me.uv_layers.new()
    for l in me.uv_layers.active.data:
        l.uv = CELL[col]
    for p in me.polygons:
        p.use_smooth = False
    parts.append(obj)
    return obj

def box(parts, loc, size, col, rot=(0, 0, 0)):
    bpy.ops.mesh.primitive_cube_add(size=1, location=loc, rotation=rot)
    o = bpy.context.object
    o.scale = size
    return paint(o, col, parts)

def blob(parts, loc, scale, col, seg=8, rings=5):
    bpy.ops.mesh.primitive_uv_sphere_add(segments=seg, ring_count=rings, location=loc)
    o = bpy.context.object
    o.scale = scale
    return paint(o, col, parts)

def rod(parts, a, b, r, col, verts=6):
    a, b = Vector(a), Vector(b)
    d = b - a
    bpy.ops.mesh.primitive_cylinder_add(vertices=verts, radius=r, depth=d.length, location=(a + b) / 2)
    o = bpy.context.object
    o.rotation_mode = 'QUATERNION'
    o.rotation_quaternion = Vector((0, 0, 1)).rotation_difference(d.normalized())
    return paint(o, col, parts)

def export(parts, name):
    bpy.ops.object.select_all(action='DESELECT')
    for o in parts:
        o.select_set(True)
    bpy.context.view_layer.objects.active = parts[0]
    bpy.ops.object.join()
    o = bpy.context.object
    o.name = name
    bpy.ops.object.transform_apply(location=False, rotation=True, scale=True)
    o.data.materials.append(bpy.data.materials.new("M_Palette"))
    bpy.ops.export_scene.fbx(filepath=OUT + "\\" + name + ".fbx", use_selection=True, mesh_smooth_type='FACE')
    print("PROP_OK", name, len(o.data.polygons), [round(v, 2) for v in o.dimensions])
    return o

# ---------- SM_Starlink: flat rectangular dish on a short mast (origin = foot of the mast, on a roof)
p = reset()
box(p, (0, 0, 0.03), (0.32, 0.32, 0.06), "dark")                       # mounting plate
rod(p, (0, 0, 0.05), (0, 0, 1.15), 0.045, "grey", 8)                   # mast
box(p, (0, 0, 1.18), (0.12, 0.12, 0.10), "dark")                       # tilt head
tilt = math.radians(35)                                                # faces the sky toward +X
box(p, (0.03, 0, 1.30), (0.52, 0.80, 0.045), "white", (0, tilt, 0))    # the dish
box(p, (-0.02, 0, 1.27), (0.40, 0.62, 0.03), "grey", (0, tilt, 0))     # back plate
export(p, "SM_Starlink")

# ---------- SM_CommTerminal: console on a stand with a screen (+X), keypad, antenna (origin on the ground)
p = reset()
box(p, (0, 0, 0.04), (0.45, 0.45, 0.08), "dark")                       # foot
box(p, (0, 0, 0.55), (0.18, 0.22, 0.95), "grey")                       # column
box(p, (0.02, 0, 1.22), (0.34, 0.56, 0.42), "dark", (0, math.radians(-12), 0))   # head
box(p, (0.20, 0, 1.25), (0.02, 0.44, 0.28), "blue", (0, math.radians(-12), 0))   # screen
box(p, (0.17, 0, 0.98), (0.10, 0.36, 0.05), "orange", (0, math.radians(-25), 0)) # keypad shelf
rod(p, (-0.05, 0.18, 1.42), (-0.08, 0.20, 1.95), 0.012, "grey", 5)     # antenna
blob(p, (-0.08, 0.20, 1.97), (0.035, 0.035, 0.035), "orange", 6, 4)
rod(p, (-0.12, -0.15, 1.0), (-0.30, -0.25, 0.02), 0.02, "dark", 5)     # cable to the ground
export(p, "SM_CommTerminal")

# ---------- skeleton (seated against the +Y wall, looking toward -Y), origin = floor under the pelvis
def skeleton(p, o=(0, 0, 0)):
    ox, oy, oz = o
    B = "sand"
    def P(x, y, z): return (ox + x, oy + y, oz + z)
    blob(p, P(0, 0.02, 0.10), (0.15, 0.10, 0.07), B, 8, 4)               # pelvis
    for i in range(5):                                                    # spine leaning back on the wall
        z0, z1 = 0.14 + i * 0.09, 0.14 + (i + 1) * 0.09
        rod(p, P(0, 0.03 + i * 0.012, z0), P(0, 0.03 + (i + 1) * 0.012, z1), 0.022, B, 5)
    for i, z in enumerate((0.34, 0.41, 0.48, 0.55)):                      # ribs
        w = 0.15 - abs(i - 1.5) * 0.015
        bpy.ops.mesh.primitive_torus_add(major_radius=w, minor_radius=0.012, major_segments=10, minor_segments=4, location=P(0, 0.0, z))
        t = bpy.context.object; t.scale = (1.0, 0.7, 1.0); paint(t, B, p)
    blob(p, P(0, 0.07, 0.62), (0.14, 0.05, 0.03), B, 6, 3)               # shoulders / clavicles
    skull = blob(p, P(0, 0.02, 0.80), (0.10, 0.11, 0.115), B, 10, 6)      # skull, head hanging forward
    blob(p, P(0, -0.06, 0.73), (0.06, 0.05, 0.03), B, 6, 3)               # jaw
    for s in (-1, 1):
        blob(p, P(s * 0.04, -0.075, 0.81), (0.03, 0.015, 0.03), "dark", 6, 4)  # eye sockets
        sh, el, ha = P(s * 0.17, 0.06, 0.60), P(s * 0.22, -0.05, 0.36), P(s * 0.18, -0.25, 0.30)
        rod(p, sh, el, 0.018, B); rod(p, el, ha, 0.015, B)                # arms resting on the knees
        blob(p, ha, (0.04, 0.05, 0.015), B, 6, 3)
        hip, knee, foot = P(s * 0.10, -0.02, 0.10), P(s * 0.13, -0.42, 0.36), P(s * 0.13, -0.62, 0.03)
        rod(p, hip, knee, 0.022, B); rod(p, knee, foot, 0.019, B)         # legs: knees up
        blob(p, knee, (0.035, 0.035, 0.035), B, 6, 4)
        box(p, (foot[0], foot[1] - 0.05, foot[2]), (0.07, 0.16, 0.04), B)

p = reset()
skeleton(p)
export(p, "SM_Skeleton")

# ---------- SM_CrashedModule: hollow cylinder lying along X, round window on the -Y side, closed hatch at +X,
# floor inside, skeleton sitting against the far (+Y) wall, helmet next to it. Origin on the ground under the middle.
p = reset()
R, L, C = 1.3, 4.2, 1.0   # radius, length, height of the axis above the ground (the bottom is sunk 30 cm)
bpy.ops.mesh.primitive_cylinder_add(vertices=20, radius=R, depth=L, location=(0, 0, C), rotation=(0, math.radians(90), 0))
hull = bpy.context.object
sol = hull.modifiers.new("shell", 'SOLIDIFY'); sol.thickness = 0.1; sol.offset = -1
bpy.ops.object.modifier_apply(modifier="shell")
bpy.ops.mesh.primitive_cylinder_add(vertices=16, radius=0.42, depth=1.0, location=(0.2, -R, C + 0.15), rotation=(math.radians(90), 0, 0))
cutter = bpy.context.object
b = hull.modifiers.new("window", 'BOOLEAN'); b.operation = 'DIFFERENCE'; b.object = cutter; b.solver = 'EXACT'
bpy.context.view_layer.objects.active = hull
bpy.ops.object.modifier_apply(modifier="window")
bpy.data.objects.remove(cutter)
paint(hull, "grey", p)
bpy.ops.mesh.primitive_torus_add(major_radius=0.45, minor_radius=0.05, major_segments=16, minor_segments=5, location=(0.2, -R + 0.02, C + 0.15), rotation=(math.radians(90), 0, 0))
paint(bpy.context.object, "orange", p)                                   # window frame
for x in (-1.6, 1.6):                                                     # orange bands
    bpy.ops.mesh.primitive_cylinder_add(vertices=20, radius=R + 0.03, depth=0.18, location=(x, 0, C), rotation=(0, math.radians(90), 0))
    paint(bpy.context.object, "orange", p)
bpy.ops.mesh.primitive_cylinder_add(vertices=14, radius=0.75, depth=0.12, location=(L / 2 + 0.04, 0, C - 0.1), rotation=(0, math.radians(90), 0))
paint(bpy.context.object, "dark", p)                                      # jammed hatch
box(p, (L / 2 + 0.12, 0, C - 0.1), (0.06, 0.5, 0.08), "orange")           # hatch lever
box(p, (0, 0, C - R * 0.62), (L - 0.3, R * 1.5, 0.06), "dark")            # floor inside
box(p, (-1.4, 0.75, C - 0.25), (0.5, 0.35, 0.6), "dark")                  # broken console inside
box(p, (-1.4, 0.56, C - 0.05), (0.02, 0.28, 0.18), "blue", (0, 0, 0))
floor_z = C - R * 0.62 + 0.03
skeleton(p, (0.2, 0.62, floor_z))
blob(p, (0.75, 0.25, floor_z + 0.14), (0.15, 0.15, 0.14), "white", 10, 6)   # helmet on the floor
blob(p, (0.75, 0.12, floor_z + 0.15), (0.10, 0.04, 0.08), "blue", 8, 4)     # visor
export(p, "SM_CrashedModule")
