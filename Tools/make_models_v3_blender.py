# Blender: low poly models v3 for Lunar Dust Co. (palette UVs, +X = Unreal forward, 1 unit = 1 m, origin on the ground).
# SM_HandDrill (held, origin = grip, tip +X), SM_DroneTerminal (console with landing pad), SM_Belt (1 x 1 m, moves toward +X),
# SM_Press (brick factory, 1 x 1 m footprint, input -X, output +X), SM_Arrow (build ghost direction), SM_Astronaut (the player's body),
# SM_ArmFP (first-person arm), base machinery: SM_Prop_Tank, SM_Prop_BottleRack, SM_Prop_Fan, SM_Prop_Generator, SM_Prop_Pipes, SM_Prop_Vent.
# Replaces the drill, terminal, belt and press from make_factory_blender.py. The palette has no yellow: "orange" is the accent.
# Run: blender -b --python make_models_v3_blender.py   (or pip bpy; set LUNAR_OUT to the folder for the FBX files, default ../Art)
import bpy, math, os
from mathutils import Vector

CELL = {"grey": (0.25, 0.83), "dark": (0.75, 0.83), "white": (0.25, 0.49), "orange": (0.75, 0.49), "blue": (0.25, 0.16), "sand": (0.75, 0.16)}
OUT = os.environ.get("LUNAR_OUT", os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Art"))
P = []
rad = math.radians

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

def ico(loc, size, col, sub=1):
    bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=sub, radius=1, location=loc); o = bpy.context.object; o.scale = size; return paint(o, col)

def pipe(a, b, r, col, verts=8):
    """Cylinder from point a to point b."""
    a, b = Vector(a), Vector(b); d = b - a
    bpy.ops.mesh.primitive_cylinder_add(vertices=verts, radius=r, depth=d.length, location=(a + b) / 2)
    o = bpy.context.object; o.rotation_mode = 'QUATERNION'; o.rotation_quaternion = Vector((0, 0, 1)).rotation_difference(d); return paint(o, col)

def limb(a, b, w, col):
    """Box of width w from point a to point b."""
    a, b = Vector(a), Vector(b); d = b - a
    bpy.ops.mesh.primitive_cube_add(size=1, location=(a + b) / 2); o = bpy.context.object
    o.rotation_mode = 'QUATERNION'; o.rotation_quaternion = Vector((0, 0, 1)).rotation_difference(d); o.scale = (w, w * 0.9, d.length); return paint(o, col)

def export(name):
    bpy.ops.object.select_all(action='DESELECT')
    for o in P: o.select_set(True)
    bpy.context.view_layer.objects.active = P[0]
    bpy.ops.object.join(); o = bpy.context.object; o.name = name
    bpy.ops.object.transform_apply(location=False, rotation=True, scale=True)
    o.data.materials.append(bpy.data.materials.new("M_Palette"))
    bpy.ops.export_scene.fbx(filepath=os.path.join(OUT, name + ".fbx"), use_selection=True, mesh_smooth_type='FACE')
    print("MODEL_OK", name, len(o.data.polygons), [round(v, 2) for v in o.dimensions])

Y90 = (0, rad(90), 0)

# ---------- hand drill: orange body, hazard collar, stepped grey bit (tip +X), origin at the grip ----------
reset()
cyl((0.11, 0, 0.04), 0.058, 0.22, "orange", 8, Y90)
cyl((-0.01, 0, 0.04), 0.05, 0.04, "dark", 8, Y90)
cyl((0.235, 0, 0.04), 0.064, 0.035, "dark", 8, Y90)
for k in range(4):
    cyl((0.21, 0, 0.04), 0.0615, 0.018, "white" if k % 2 else "dark", 8, Y90).rotation_euler[0] = rad(0)
cone((0.30, 0, 0.04), 0.055, 0.04, 0.10, "grey", 8, Y90)
cone((0.37, 0, 0.04), 0.040, 0.026, 0.07, "grey", 8, Y90)
cone((0.43, 0, 0.04), 0.026, 0.0, 0.07, "grey", 8, Y90)
box((0.10, 0, 0.1), (0.07, 0.05, 0.015), "blue")
box((0.03, 0, -0.045), (0.05, 0.045, 0.13), "dark", (0, rad(12), 0))
box((0.075, 0, -0.01), (0.03, 0.035, 0.03), "orange")
export("SM_HandDrill")

# ---------- drone terminal: orange console with sloped screen, keyboard, buttons and a landing pad on a mast ----------
reset()
T20 = math.tan(rad(20))
def slope_z(x): return 0.95 - x * T20           # top surface of the sloped panel (centre line)
box((0, 0, 0.05), (0.96, 1.0, 0.1), "dark")
box((0, 0, 0.45), (0.8, 0.9, 0.7), "orange")
box((-0.3, 0, 0.9), (0.22, 0.9, 0.4), "orange")
box((0, 0, 0.95), (0.9, 0.96, 0.12), "orange", (0, rad(20), 0))
box((-0.02, -0.06, slope_z(-0.02) + 0.065), (0.62, 0.74, 0.02), "dark", (0, rad(20), 0))
for k in range(3):
    box((-0.1 + 0.1 * k, -0.06, slope_z(-0.1 + 0.1 * k) + 0.078), (0.05, 0.5, 0.008), "blue", (0, rad(20), 0))
for i, c in enumerate(("blue", "orange", "white")):
    box((0.18 - 0.14 * i, 0.38, slope_z(0.18 - 0.14 * i) + 0.075), (0.07, 0.07, 0.03), "dark", (0, rad(20), 0))
    box((0.18 - 0.14 * i, 0.38, slope_z(0.18 - 0.14 * i) + 0.095), (0.05, 0.05, 0.02), c, (0, rad(20), 0))
box((0.52, 0, 0.76), (0.34, 0.6, 0.04), "dark", (0, rad(8), 0))
for k in range(3):
    box((0.52 + 0.04 * (k - 1), 0, 0.785 + 0.004 * (1 - k)), (0.05, 0.54, 0.012), "grey", (0, rad(8), 0))
for y in (-0.4, 0.4):
    box((-0.38, y, 1.12), (0.1, 0.1, 0.03), "dark")                    # dark pads on the top corners
box((0.1, 0.47, 0.35), (0.3, 0.02, 0.42), "dark")                       # side vent
box((0.43, 0, 0.3), (0.04, 0.3, 0.46), "dark")                          # drawers on the front
cyl((-0.34, 0, 1.38), 0.035, 0.55, "grey", 8)                           # mast with the landing pad for drones
cyl((-0.34, 0, 1.68), 0.4, 0.05, "dark", 12)
cyl((-0.34, 0, 1.71), 0.3, 0.02, "orange", 12)
for k in range(4):
    a = rad(45 + 90 * k)
    cyl((-0.34 + 0.36 * math.cos(a), 0.36 * math.sin(a), 1.715), 0.035, 0.03, "blue", 6)
export("SM_DroneTerminal")

# ---------- conveyor belt cell: orange rails, dark belt, rollers, white direction triangles (+X) ----------
reset()
for y in (-0.4, 0.4):
    box((0, y, 0.2), (1.0, 0.09, 0.26), "orange")
    box((0, y, 0.34), (1.0, 0.11, 0.03), "dark")
box((0, 0, 0.3), (1.0, 0.72, 0.06), "dark")
for x in (-0.44, 0.44):
    cyl((x, 0, 0.32), 0.05, 0.72, "grey", 8, (rad(90), 0, 0))
for x in (-0.38, 0.38):
    for y in (-0.36, 0.36):
        box((x, y, 0.06), (0.07, 0.07, 0.12), "dark")
for x in (-0.2, 0.18):
    t = cyl((x, 0, 0.335), 0.13, 0.012, "white", 3, (0, 0, -math.pi / 2))  # hrot trojúhelníku po směru pohybu (+X); válec o 3 stranách má v Blenderu první vrchol v +Y, proto -90°
for x in (-0.46, 0.46):
    box((x, 0.0, 0.17), (0.06, 0.8, 0.04), "grey")
export("SM_Belt")

# ---------- brick factory: blue block with chimneys, hopper in (-X), doorway and belt stub out (+X) ----------
reset()
box((0, 0, 0.05), (0.96, 0.96, 0.1), "dark")
box((-0.1, 0, 0.75), (0.62, 0.8, 1.3), "blue")
box((-0.2, -0.16, 1.55), (0.34, 0.34, 0.3), "blue")
box((-0.025, -0.16, 1.58), (0.02, 0.2, 0.14), "dark")
for y in (0.12, 0.3):
    cyl((-0.02, y, 1.62), 0.075, 0.6, "grey", 10)
    cyl((-0.02, y, 1.88), 0.082, 0.05, "orange", 10)
    cyl((-0.02, y, 1.35), 0.082, 0.05, "orange", 10)
box((0.215, 0, 0.36), (0.03, 0.5, 0.5), "dark")                           # doorway
box((0.215, 0, 0.64), (0.04, 0.56, 0.05), "grey")
box((0.36, 0, 0.2), (0.28, 0.46, 0.08), "dark")                          # belt stub toward the next cell
for y in (-0.24, 0.24):
    box((0.36, y, 0.25), (0.28, 0.04, 0.12), "orange")
box((0.35, 0, 0.27), (0.14, 0.09, 0.08), "white")                        # a brick on it
box((0.218, 0, 1.0), (0.03, 0.5, 0.24), "orange")                       # sign
box((0.236, 0, 1.0), (0.01, 0.22, 0.1), "white")
box((0.236, 0.09, 1.0), (0.01, 0.02, 0.1), "dark")
cone((-0.38, 0, 0.62), 0.34, 0.16, 0.24, "orange", 4, (0, rad(-90), rad(45)))   # hopper at the back (stays inside the cell)
box((-0.46, 0, 0.3), (0.08, 0.42, 0.1), "dark")
for k in range(4):
    box((-0.1 + 0.12 * (k - 1.5), -0.405, 0.9), (0.08, 0.01, 0.4), "dark")   # louvres on the side
pipe((-0.3, 0.43, 0.15), (-0.3, 0.43, 1.35), 0.035, "white")
pipe((-0.3, 0.43, 1.35), (-0.3, 0.2, 1.35), 0.035, "white")
for z in (0.3, 0.8, 1.25):
    cyl((-0.3, 0.43, z), 0.05, 0.03, "grey", 8)
export("SM_Press")

# ---------- arrow for the build ghost (flat, points +X, painted by the ghost material) ----------
reset()
box((-0.12, 0, 0), (0.46, 0.14, 0.03), "white")
cyl((0.2, 0, 0), 0.24, 0.03, "white", 3)
export("SM_Arrow")

# ---------- astronaut = the player character (origin at the feet; look: white suit, orange visor, backpack with antenna), faces +X ----------
reset()
Z0 = 0.0
for y in (-0.1, 0.1):                                                      # legs and boots (one leg stepping forward)
    dx = 0.1 if y > 0 else -0.06
    box((dx, y, Z0 + 0.42), (0.2, 0.19, 0.56), "white", (0, rad(8 if y > 0 else -6), 0))
    box((dx + 0.04, y, Z0 + 0.08), (0.3, 0.2, 0.16), "dark")
box((0, 0, Z0 + 0.88), (0.34, 0.4, 0.2), "white")                          # hips
box((0, 0, Z0 + 1.2), (0.38, 0.5, 0.52), "white")                          # torso
box((0.2, 0, Z0 + 1.28), (0.02, 0.26, 0.2), "grey")                        # chest panel
box((0.205, -0.07, Z0 + 1.3), (0.01, 0.05, 0.05), "orange")
box((0.205, 0.07, Z0 + 1.3), (0.01, 0.05, 0.05), "blue")
box((-0.28, 0, Z0 + 1.25), (0.2, 0.4, 0.52), "white")                      # backpack
box((-0.385, 0, Z0 + 1.25), (0.02, 0.3, 0.38), "grey")
cyl((-0.3, 0.12, Z0 + 1.75), 0.012, 0.5, "grey", 5)                        # antenna
ico((-0.3, 0.12, Z0 + 2.0), (0.03, 0.03, 0.03), "dark", 1)
limb((0.0, -0.26, Z0 + 1.4), (0.06, -0.46, Z0 + 0.98), 0.16, "white")      # arms hanging, slightly out and forward
box((0.06, -0.46, Z0 + 0.92), (0.17, 0.17, 0.12), "dark")
limb((0.0, 0.26, Z0 + 1.4), (0.12, 0.45, Z0 + 1.0), 0.16, "white")
box((0.12, 0.46, Z0 + 0.94), (0.17, 0.17, 0.12), "dark")
cyl((0.02, 0, Z0 + 1.5), 0.17, 0.05, "orange", 8)                          # neck ring
ico((0.03, 0, Z0 + 1.76), (0.34, 0.34, 0.33), "white", 1)                  # helmet
cyl((0.275, 0, Z0 + 1.76), 0.22, 0.07, "orange", 6, Y90)                    # visor frame
cyl((0.31, 0, Z0 + 1.76), 0.16, 0.04, "dark", 6, Y90)
export("SM_Astronaut")

# ---------- first-person arm: white sleeve, orange cuff, dark glove; 0.5 m along +X, origin at the shoulder ----------
reset()
box((0.17, 0, 0), (0.34, 0.1, 0.1), "white")
box((0.355, 0, 0), (0.03, 0.115, 0.115), "orange")
box((0.44, 0, 0), (0.13, 0.11, 0.11), "dark")
export("SM_ArmFP")

# ---------- base machinery (low poly industrial props) ----------
reset()  # vertical tank with legs, a dome, a level window and a pipe over the top
cyl((0, 0, 1.15), 0.45, 1.7, "white", 10)
cone((0, 0, 2.15), 0.45, 0.22, 0.3, "white", 10)
cyl((0, 0, 0.32), 0.47, 0.05, "grey", 10)
cyl((0, 0, 1.0), 0.47, 0.05, "grey", 10)
cyl((0, 0, 1.75), 0.47, 0.05, "grey", 10)
for k in range(4):
    a = rad(45 + 90 * k)
    box((0.4 * math.cos(a), 0.4 * math.sin(a), 0.16), (0.1, 0.1, 0.32), "grey")
box((0.44, 0, 1.2), (0.03, 0.14, 0.6), "dark")
pipe((0, 0, 2.3), (0, 0, 2.75), 0.05, "grey")
pipe((0, 0, 2.75), (0.7, 0, 2.75), 0.05, "grey")
pipe((0.7, 0, 2.75), (0.7, 0, 0.5), 0.05, "grey")
ico((0, 0, 2.75), (0.07, 0.07, 0.07), "grey", 1); ico((0.7, 0, 2.75), (0.07, 0.07, 0.07), "grey", 1)
for z in (1.0, 2.0): cyl((0.7, 0, z), 0.07, 0.04, "orange", 8)
export("SM_Prop_Tank")

reset()  # rack with four gas bottles, a manifold pipe and a control box
box((0, 0, 0.06), (1.5, 0.6, 0.12), "grey")
for y in (-0.27, 0.27):
    box((0, y, 0.55), (1.5, 0.04, 0.04), "grey"); box((0, y, 0.12), (1.5, 0.04, 0.04), "grey")
for x in (-0.7, 0.7): box((x, 0, 0.35), (0.05, 0.6, 0.05), "grey")
for k in range(4):
    x = -0.55 + 0.26 * k
    cyl((x, 0, 0.62), 0.11, 1.0, "white", 8)
    cone((x, 0, 1.22), 0.11, 0.04, 0.2, "white", 8)
    cyl((x, 0, 1.36), 0.03, 0.08, "orange", 6)
    pipe((x, 0, 1.4), (x, 0, 1.6), 0.025, "grey")
pipe((-0.55, 0, 1.6), (0.23, 0, 1.6), 0.03, "grey")
pipe((0.23, 0, 1.6), (0.5, 0, 1.6), 0.03, "grey")
box((0.58, 0, 0.7), (0.24, 0.5, 0.8), "white")
box((0.71, 0, 0.82), (0.01, 0.14, 0.2), "blue")
box((0.71, 0, 0.52), (0.01, 0.2, 0.03), "orange")
export("SM_Prop_BottleRack")

reset()  # radiator fan: dark housing, orange frame and bolts, seven blades (faces +X)
box((0, 0, 0.55), (0.18, 0.95, 0.95), "dark")
for z in (0.1, 1.0): box((0, 0, z), (0.2, 0.99, 0.05), "orange")
for y in (-0.47, 0.47): box((0, y, 0.55), (0.2, 0.05, 0.95), "orange")
cyl((0.1, 0, 0.55), 0.38, 0.03, "grey", 12, Y90)
for k in range(7):
    box((0.12, 0, 0.55), (0.02, 0.07, 0.34), "dark", (rad(360 / 7 * k + 15), 0, 0)).location = (0.12, 0.17 * math.sin(rad(360 / 7 * k + 15)) * -1, 0.55 + 0.17 * math.cos(rad(360 / 7 * k + 15)))
cyl((0.13, 0, 0.55), 0.07, 0.05, "orange", 8, Y90)
for y in (-0.42, 0.42):
    for z in (0.15, 0.95): cyl((0.105, y, z), 0.03, 0.02, "orange", 6, Y90)
for y in (-0.4, 0.4): box((0, y, 0.04), (0.5, 0.1, 0.08), "dark")
export("SM_Prop_Fan")

reset()  # generator / compressor with louvres, an exhaust and a hose
box((0, 0, 0.1), (1.3, 0.8, 0.1), "dark")
box((0, 0, 0.55), (1.1, 0.7, 0.8), "white")
box((0.1, 0, 1.0), (0.9, 0.6, 0.1), "grey")
for k in range(6): box((0.56, -0.2 + 0.08 * k, 0.55), (0.02, 0.05, 0.5), "dark")
box((0.56, 0.32, 0.8), (0.02, 0.18, 0.18), "orange")
box((0.56, 0.32, 0.45), (0.02, 0.14, 0.14), "blue")
cyl((-0.35, 0.2, 1.3), 0.08, 0.6, "grey", 8)
cyl((-0.35, 0.2, 1.62), 0.1, 0.05, "dark", 8)
pipe((-0.55, -0.35, 0.3), (-0.8, -0.2, 0.2), 0.045, "dark")
pipe((-0.8, -0.2, 0.2), (-1.0, 0.2, 0.12), 0.045, "dark")
box((-0.56, -0.18, 0.55), (0.02, 0.5, 0.55), "grey")
export("SM_Prop_Generator")

reset()  # pipe run: two pipes on brackets, flanges, an elbow rising at the end (3 m along +X)
for y in (-0.1, 0.1):
    pipe((-1.5, y, 0.45), (1.2, y, 0.45), 0.06, "grey", 8)
    for x in (-1.1, -0.2, 0.7):
        cyl((x, y, 0.45), 0.08, 0.05, "orange", 8, Y90)
    pipe((1.2, y, 0.45), (1.2, y, 1.4), 0.06, "grey", 8)
    ico((1.2, y, 0.45), (0.08, 0.08, 0.08), "grey", 1)
for x in (-1.3, -0.4, 0.5, 1.2):
    box((x, 0, 0.2), (0.06, 0.34, 0.4), "dark")
box((1.2, 0, 1.45), (0.2, 0.4, 0.06), "dark")
export("SM_Prop_Pipes")

reset()  # HVAC unit: louvred box with a round duct and an orange label
box((0, 0, 0.35), (0.9, 0.9, 0.5), "grey")
for k in range(5): box((0.455, 0, 0.17 + 0.075 * k), (0.02, 0.7, 0.04), "dark")
box((0.455, 0.3, 0.55), (0.02, 0.2, 0.1), "orange")
cyl((-0.2, 0, 0.85), 0.2, 0.2, "white", 10)
pipe((-0.2, 0, 0.95), (-0.2, 0, 1.4), 0.13, "white", 10)
pipe((-0.2, 0, 1.4), (0.4, 0, 1.4), 0.13, "white", 10)
ico((-0.2, 0, 1.4), (0.15, 0.15, 0.15), "white", 1)
cyl((0.4, 0, 1.4), 0.15, 0.04, "orange", 10, Y90)
for x in (-0.38, 0.38):
    for y in (-0.38, 0.38): box((x, y, 0.05), (0.1, 0.1, 0.1), "dark")
export("SM_Prop_Vent")
