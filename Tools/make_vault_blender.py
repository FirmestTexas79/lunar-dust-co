# Blender: TRHLINA a KOSTKA pod Obrazcem (ALunarVault). PS1 textury zapečené jako vrak (špinavé barvy + AO). Metry, +X = Unreal dopředu.
#   SM_Vault_Hole     černá trhlina v povrchu s rozlámaným okrajem a úlomkem prastarého bronzu (origin = povrch)
#   SM_Vault_Cave     jeskyně: světlík nahoru, točitá chodba dolů (1,25 otáčky), klikatá chodba a dóm s kostkou; tři výklenky
#                     s krystaly. Souřadnice v rámu vstupu (Z = svislice v místě trhliny), dóm je naklopený ke středu Měsíce
#                     (střed planety předpokládán v (0, 0, -150 m), stejně počítá LunarVault.cpp). Kolize = mesh, normály dovnitř.
#   SM_Vault_Shell    kostka proříznutá koulí (krychle 10 m ∩ koule R 6,6 m), dutá, soustředné kruhy na stěnách,
#                     dveře na +X, venkovní schody, uvnitř podesta a točité schody dolů, podstavec. Origin = podlaha dómu.
#   SM_Vault_Ring0..3 výstředné obruče dveří (vnější kruh soustředný, otvor posunutý), normála +X;  SM_Vault_Core střed se 3 lůžky
#   SM_Vault_Crystal  modrý krystal;  SM_Vault_Book / SM_Vault_BookCover  mechanický Kodex (deska s pantem v originu)
#   SM_Vault_Rift     slizová trhlina v realitě;  SM_Vault_TentSeg  článek chapadla (1 m nahoru, špička 0,8);  SM_Vault_Eye / Socket
import os, math, random
_src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "make_crew_blender.py"), encoding="utf-8").read().split("PREV = os.environ")[0]
exec(compile(_src, "crew_helpers", "exec"))
_dig = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "make_dig_blender.py"), encoding="utf-8").read().split("# ---------------- MAGNET")[0]
exec(compile(_dig.split("random.seed(211)")[1], "dig_helpers", "exec"))
import bmesh
from mathutils import Matrix

NEW = {"rock": ((0.11, 0.07), (0.2, 0.19, 0.18)), "bronze": ((0.13, 0.07), (0.55, 0.36, 0.14)), "dbronze": ((0.15, 0.07), (0.28, 0.18, 0.08)),
       "stone": ((0.17, 0.07), (0.19, 0.2, 0.19)), "black": ((0.19, 0.07), (0.004, 0.004, 0.004)), "crystal": ((0.21, 0.07), (0.15, 0.55, 1.0)),
       "paper": ((0.23, 0.07), (0.7, 0.62, 0.45)), "teal": ((0.27, 0.07), (0.15, 0.55, 0.48)), "ruby": ((0.29, 0.07), (0.6, 0.06, 0.05)),
       "slime": ((0.31, 0.07), (0.012, 0.022, 0.014)), "eye": ((0.33, 0.07), (0.8, 0.74, 0.42)), "iris": ((0.35, 0.07), (0.35, 0.75, 0.15)),
       "sucker": ((0.37, 0.07), (0.45, 0.4, 0.33))}
for k, (uv, c) in NEW.items(): CELL[k] = uv; COLS[k] = c
_dirty = dirty
def dirty(cn):  # pod zemí je všechno „dole“: bez ztmavení podle výšky, jen skvrny
    m = _dirty(cn); N = m.node_tree.nodes
    for n in N:
        if n.type == 'MAP_RANGE': n.inputs["To Min"].default_value = 1.0
    return m
_bake = bake_export
def bake_export(name, res=256, save=True, ao=0.8):
    w = bpy.context.scene.world or bpy.data.worlds.new("W"); bpy.context.scene.world = w; w.light_settings.distance = ao
    return _bake(name, res, save)

def mk(name, bm, col, smooth=False):
    me = bpy.data.meshes.new(name); bm.to_mesh(me); bm.free()
    o = bpy.data.objects.new(name, me); bpy.context.collection.objects.link(o); bpy.context.view_layer.objects.active = o
    paint(o, col)
    for p in o.data.polygons: p.use_smooth = smooth
    return o

def boolean(a, b, op):
    m = a.modifiers.new("b", 'BOOLEAN'); m.object = b; m.operation = op; m.solver = 'EXACT'
    bpy.context.view_layer.objects.active = a; bpy.ops.object.modifier_apply(modifier="b")
    bpy.data.objects.remove(b, do_unlink=True)
    if b in P: P.remove(b)
    return a

def catmull(pts, n):
    out = []
    for i in range(len(pts) - 1):
        p0, p1, p2, p3 = pts[max(i - 1, 0)], pts[i], pts[i + 1], pts[min(i + 2, len(pts) - 1)]
        for k in range(n):
            t = k / n
            out.append(0.5 * ((2 * p1) + (-p0 + p2) * t + (2 * p0 - 5 * p1 + 4 * p2 - p3) * t * t + (-p0 + 3 * p1 - 3 * p2 + p3) * t ** 3))
    out.append(pts[-1]); return out

# ---------------- JESKYNĚ ----------------
RS = 150.0                              # předpokládaný poloměr Měsíce (střed v (0, 0, -RS))
CF = Vector((-24.0, 0.0, -21.6))        # střed podlahy dómu
UPC = (CF - Vector((0, 0, -RS))).normalized()
QC = Vector((0, 0, 1)).rotation_difference(UPC)
def cfr(v): return CF + QC @ Vector(v)  # z rámu dómu do rámu vstupu

def helix_path():
    pts = []
    for k in range(91):
        th = k / 90 * 2.5 * math.pi; r = 5.5 + 0.7 * math.sin(2 * th)
        pts.append(Vector((-5.5 + r * math.cos(th), r * math.sin(th), -2.3 - 12.7 * th / (2.5 * math.pi))))
    tail = [pts[-1], Vector((-8.5, 5.8, -16.1)), Vector((-11.0, 3.6, -18.5)), Vector((-12.8, 1.0, -19.6)), Vector((-15.0, 0.0, -20.2)), Vector((-17.5, 0.0, -20.6))]
    return pts + catmull(tail, 8)[1:]

def tube(path, hw=2.0, hh=1.55, seed=3):
    """Uzavřené těleso chodby: elipsa nad bodem podlahy, spodek rovný, okraje pomačkané."""
    r = random.Random(seed); bm = bmesh.new(); rings = []; N = 14
    for i, p in enumerate(path):
        t = (path[min(i + 1, len(path) - 1)] - path[max(i - 1, 0)]).normalized()
        side = t.cross(Vector((0, 0, 1))).normalized(); up = side.cross(t).normalized()
        c = p + Vector((0, 0, hh * 0.85)); ring = []
        for k in range(N):
            a = 2 * math.pi * k / N; s, cs = math.sin(a), math.cos(a)
            if s < -0.45: q = p + side * cs * hw * 0.95 + Vector((0, 0, r.uniform(-0.04, 0.04)))
            else: q = c + side * cs * hw * r.uniform(0.85, 1.15) + up * s * hh * r.uniform(0.85, 1.2) + t * r.uniform(-0.15, 0.15)
            ring.append(bm.verts.new(q))
        rings.append(ring)
    for i in range(len(rings) - 1):
        for k in range(N): bm.faces.new((rings[i][k], rings[i][(k + 1) % N], rings[i + 1][(k + 1) % N], rings[i + 1][k]))
    bm.faces.new(rings[0][::-1]); bm.faces.new(rings[-1])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return mk("tube", bm, "rock")

def blob(center, radii, seed, sub=3, amp=0.35, floor=None, rot=None):
    bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=sub, radius=1, location=(0, 0, 0)); o = bpy.context.object
    r = random.Random(seed)
    for v in o.data.vertices:
        d = v.co.normalized(); v.co = Vector((v.co.x * radii[0], v.co.y * radii[1], v.co.z * radii[2])) + d * r.uniform(-amp, amp)
        if floor is not None and v.co.z + center[2] < floor: v.co.z = floor - center[2] + r.uniform(-0.03, 0.03)
    o.data.update()
    M = Matrix.Translation(Vector(center)) @ (rot.to_matrix().to_4x4() if rot else Matrix.Identity(4))
    o.data.transform(M); o.data.update()
    return paint(o, "rock")

ALCOVES = []
def cave():
    path = helix_path()
    o = tube(path)
    bpy.ops.mesh.primitive_cylinder_add(vertices=12, radius=1.7, depth=3.3, location=(0, 0, -1.95)); sh = bpy.context.object   # vršek pod povrchem: zevnitř je vidět nebe; jag(sh, 0.2, 5); paint(sh, "rock")
    boolean(o, sh, 'UNION')
    for th, side, lift in ((0.8 * math.pi, 1, 0.3), (1.9 * math.pi, -1, 1.4)):   # výklenky v točité chodbě (ven a vysoko dovnitř)
        r = 5.5 + 0.7 * math.sin(2 * th); p = Vector((-5.5 + r * math.cos(th), r * math.sin(th), -2.3 - 12.7 * th / (2.5 * math.pi)))
        out = Vector((math.cos(th), math.sin(th), 0)) * side
        c = p + out * 2.3 + Vector((0, 0, lift + 0.9))
        boolean(o, blob(c, (1.3, 1.3, 1.1), int(th * 10), 2, 0.2, floor=c.z - 0.85), 'UNION')
        ALCOVES.append(p + out * 2.6 + Vector((0, 0, lift + 0.05)))
    dome = blob((0, 0, 4.0), (14.0, 12.0, 9.0), 77, 4, 0.55, floor=0.0)
    dome.data.transform(Matrix.Translation(CF) @ QC.to_matrix().to_4x4()); dome.data.update()
    boolean(o, dome, 'UNION')
    c3 = cfr((-9.5, -6.5, 1.0)); boolean(o, blob(c3, (1.6, 1.6, 1.3), 91, 2, 0.25, floor=c3.z - 0.95), 'UNION')
    ALCOVES.append(cfr((-10.2, -7.0, 0.05)))
    for p in o.data.polygons: p.flip()                                  # dovnitř
    o.data.update()
    for i, a in enumerate(ALCOVES): print("CRYSTAL", i, round(a.x, 2), round(a.y, 2), round(a.z, 2))
    print("CHAMBER", [round(x, 3) for x in CF], [round(x, 4) for x in UPC])

def hole():
    r = random.Random(4)
    cyl((0, 0, 0.08), 2.25, 0.04, "black", 24)
    for k in range(16):
        a = k / 16 * 2 * math.pi + r.uniform(-0.1, 0.1); d = r.uniform(2.2, 2.7)
        jag(ico((math.cos(a) * d, math.sin(a) * d, 0.1), (r.uniform(0.4, 0.8), r.uniform(0.3, 0.6), r.uniform(0.25, 0.55)), "rock", 1), 0.08, k)
    for k in range(6):   # pukliny do stran
        a = r.uniform(0, 2 * math.pi); box((math.cos(a) * 3.3, math.sin(a) * 3.3, 0.01), (1.6, 0.12, 0.03), "black", (0, 0, a))
    cyl((2.1, 1.0, 0.35), 1.0, 0.18, "bronze", 20, (rad(70), 0, rad(30)))   # úlomek obruče
    cyl((2.1, 1.0, 0.35), 0.8, 0.2, "dbronze", 20, (rad(70), 0, rad(30)))

# ---------------- KOSTKA ----------------
H0, R0, H1, R1, ZC = 5.0, 6.6, 4.55, 6.05, 5.2
DOOR_R = 2.02
def cubesphere(h, r, col):
    bpy.ops.mesh.primitive_cube_add(size=2 * h, location=(0, 0, ZC)); c = bpy.context.object; paint(c, col)
    bpy.ops.mesh.primitive_uv_sphere_add(segments=64, ring_count=32, radius=r, location=(0, 0, ZC)); s = bpy.context.object; paint(s, col)
    return boolean(c, s, 'INTERSECT')

def annulus(r_out, r_in, depth, col, seg=64):
    bm = bmesh.new(); a = [bm.verts.new((math.cos(2 * math.pi * k / seg) * r_out, math.sin(2 * math.pi * k / seg) * r_out, 0)) for k in range(seg)]
    b = [bm.verts.new((math.cos(2 * math.pi * k / seg) * r_in, math.sin(2 * math.pi * k / seg) * r_in, 0)) for k in range(seg)]
    for k in range(seg): bm.faces.new((a[k], a[(k + 1) % seg], b[(k + 1) % seg], b[k]))
    bmesh.ops.solidify(bm, geom=bm.faces[:], thickness=depth); bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    return mk("ann", bm, col)

def face_rings(o_center, normal, radii, depth, col):
    q = Vector((0, 0, 1)).rotation_difference(Vector(normal))
    for i, rr in enumerate(radii):
        a = annulus(rr + 0.07, rr - 0.07, depth, col if i % 2 else "stone")
        a.data.transform(Matrix.Translation(Vector(o_center)) @ q.to_matrix().to_4x4()); a.data.update()

def shell():
    o = cubesphere(H0, R0, "stone"); inner = cubesphere(H1, R1, "stone"); boolean(o, inner, 'DIFFERENCE')
    bpy.ops.mesh.primitive_cylinder_add(vertices=48, radius=DOOR_R, depth=2.0, location=(H0, 0, ZC), rotation=(0, rad(90), 0)); d = bpy.context.object; paint(d, "stone")
    boolean(o, d, 'DIFFERENCE')
    for n in ((1, 0, 0), (-1, 0, 0), (0, 1, 0), (0, -1, 0), (0, 0, 1)):            # soustředné kruhy venku
        nv = Vector(n); radii = (2.5, 3.1, 3.7) if n == (1, 0, 0) else (0.9, 1.7, 2.5, 3.3, 4.0)
        face_rings(Vector((0, 0, ZC)) + nv * H0, nv, radii, 0.06, "dbronze")
    for n in ((1, 0, 0), (-1, 0, 0), (0, 1, 0), (0, -1, 0), (0, 0, 1), (0, 0, -1)):  # a uvnitř (do místnosti)
        nv = Vector(n); radii = (2.5, 3.2) if n == (1, 0, 0) else ((1.0, 1.8, 2.6, 3.4) if n != (0, 0, -1) else (1.3, 2.2, 3.1))
        face_rings(Vector((0, 0, ZC)) + nv * (H1 - 0.04), -nv, radii, 0.05 if n != (0, 0, -1) else 0.03, "dbronze")
    face_rings((H0 + 0.02, 0, ZC), (1, 0, 0), (DOOR_R + 0.18,), 0.16, "bronze")        # rám dveří
    for sx in (-1, 1):
        for sy in (-1, 1):
            for sz in (-1, 1):   # ozdobné štíty na zaoblených rozích
                v = Vector((sx, sy, sz)).normalized(); c = Vector((0, 0, ZC)) + v * (R0 - 0.05)
                p = box(c, (1.1, 1.1, 0.12), "dbronze"); p.rotation_mode = 'QUATERNION'; p.rotation_quaternion = Vector((0, 0, 1)).rotation_difference(v)
                q = box(c + v * 0.07, (0.6, 0.6, 0.1), "bronze"); q.rotation_mode = 'QUATERNION'; q.rotation_quaternion = p.rotation_quaternion
    zdoor = ZC - DOOR_R + 0.02                                                      # práh dveří
    n = 12; hstep = zdoor / n                                                       # venkovní schody
    for k in range(n):
        top = hstep * (k + 1); x0 = H0 + 0.45 * (n - k)
        box((x0 - 0.225 + 0.25, 0, top / 2), (0.45 + 0.5, 2.6, top), "stone")
        box((x0 - 0.2, 0, top - 0.02), (0.08, 2.62, 0.05), "dbronze")
    box((H0 + 0.25, 0, zdoor / 2), (0.6, 2.6, zdoor), "stone")
    floor_in = ZC - H1
    box((3.55, 0.2, (zdoor + floor_in) / 2), (2.0, 2.6, zdoor - floor_in), "stone")  # podesta za dveřmi
    m = 10; dh = (zdoor - floor_in) / (m + 1)
    for k in range(1, m + 1):                                                       # točité schody podél stěny dolů
        a = rad(-12 * k - 4); top = zdoor - dh * k; rr = 3.3
        b = box((math.cos(a) * rr, math.sin(a) * rr, (top + floor_in) / 2), (1.6, 0.75, top - floor_in), "stone", (0, 0, a))
        box((math.cos(a) * rr, math.sin(a) * rr, top), (1.62, 0.06, 0.04), "dbronze", (0, 0, a))
    cyl((0, 0, floor_in + 0.1), 0.62, 0.2, "dbronze", 8)                            # podstavec
    cyl((0, 0, floor_in + 0.6), 0.38, 0.9, "stone", 8)
    for z in (0.35, 0.8): cyl((0, 0, floor_in + z), 0.41, 0.06, "bronze", 8)
    cyl((0, 0, floor_in + 1.08), 0.55, 0.08, "bronze", 8); cyl((0, 0, floor_in + 1.14), 0.5, 0.05, "stone", 8)
    print("BOOKTOP", round(floor_in + 1.165, 3), "DOOR", H0, ZC, "FLOOR", floor_in)

def ring(i):
    """Obruč: vnější kruh soustředný, otvor posunutý (výstřednost); leží v rovině YZ, normála +X."""
    RO = [1.05, 1.4, 1.72, 2.0]; ro = RO[i]; prev = 0.68 if i == 0 else RO[i - 1]; e = 0.1; phi = [0.4, 2.3, 4.1, 5.6][i]
    ri = prev + e + 0.02; off = (math.cos(phi) * e, math.sin(phi) * e); seg = 72
    bm = bmesh.new(); a = []; b = []
    for k in range(seg):
        t = 2 * math.pi * k / seg
        a.append(bm.verts.new((0, math.cos(t) * ro, math.sin(t) * ro)))
        b.append(bm.verts.new((0, off[0] + math.cos(t) * ri, off[1] + math.sin(t) * ri)))
    for k in range(seg): bm.faces.new((a[k], a[(k + 1) % seg], b[(k + 1) % seg], b[k]))
    bmesh.ops.solidify(bm, geom=bm.faces[:], thickness=0.22); bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    mk("ring", bm, "bronze" if i % 2 == 0 else "dbronze")
    r = random.Random(i); teeth = 10 + i * 4
    for k in range(teeth):   # zuby, nýty a vyryté znaky po obvodu
        t = 2 * math.pi * k / teeth; rr = ro - 0.06
        box((0.03, math.cos(t) * rr, math.sin(t) * rr), (0.08, 0.07, 0.07), "dbronze" if i % 2 == 0 else "bronze", (t, 0, 0))
        if k % 2: box((0.12, math.cos(t + 0.15) * (rr - 0.08), math.sin(t + 0.15) * (rr - 0.08)), (0.03, 0.12 * r.uniform(0.5, 1.2), 0.02), "black", (t + r.uniform(-1, 1), 0, 0))
    for k in range(3):
        t = 2 * math.pi * k / 3 + phi
        cyl((0.06, math.cos(t) * (ro - 0.15), math.sin(t) * (ro - 0.15)), 0.05, 0.12, "teal", 6, (0, rad(90), 0))

def core():
    cyl((0, 0, 0), 0.68, 0.3, "bronze", 24, (0, rad(90), 0))
    cyl((0.16, 0, 0), 0.5, 0.06, "dbronze", 24, (0, rad(90), 0))
    for k in range(3):
        t = rad(90 + 120 * k)
        cyl((0.18, math.cos(t) * 0.36, math.sin(t) * 0.36), 0.11, 0.08, "black", 8, (0, rad(90), 0))
        cyl((0.17, math.cos(t) * 0.36, math.sin(t) * 0.36), 0.15, 0.04, "bronze", 8, (0, rad(90), 0))
    cyl((0.22, 0, 0), 0.12, 0.1, "teal", 8, (0, rad(90), 0))
    for k in range(12):
        t = 2 * math.pi * k / 12; box((0.0, math.cos(t) * 0.7, math.sin(t) * 0.7), (0.22, 0.08, 0.06), "dbronze", (t, 0, 0))

def crystal():
    cyl((0, 0, 0.14), 0.07, 0.24, "crystal", 6); cone((0, 0, 0.32), 0.07, 0.0, 0.12, "crystal", 6)
    cone((0, 0, 0.01), 0.04, 0.07, 0.04, "crystal", 6)
    o = cyl((0.06, 0.03, 0.07), 0.035, 0.12, "crystal", 6, (rad(25), rad(20), 0))

def gear(loc, r, teeth, depth, col, rot=(0, 0, 0)):
    cyl(loc, r, depth, col, max(teeth, 8), rot)
    q = Euler(rot).to_quaternion() if rot != (0, 0, 0) else None
    for k in range(teeth):
        t = 2 * math.pi * k / teeth; v = Vector((math.cos(t) * (r + 0.008), math.sin(t) * (r + 0.008), 0))
        if q: v = q @ v
        b = box(Vector(loc) + v, (0.016, 0.016, depth * 0.9), col); b.rotation_mode = 'QUATERNION'
        b.rotation_quaternion = (q or Quaternion()) @ Quaternion(Vector((0, 0, 1)), t)

def book():
    box((0, 0, 0.012), (0.46, 0.34, 0.024), "dbronze")            # zadní deska
    box((0.0, 0.004, 0.06), (0.43, 0.31, 0.075), "paper")         # listy (tenké plechy)
    for k in range(6): box((0.217, 0.004, 0.03 + k * 0.012), (0.004, 0.31, 0.004), "dbronze")
    cyl((0, -0.172, 0.06), 0.05, 0.47, "bronze", 10, (0, rad(90), 0))   # hřbet = válec s kolečky
    for x in (-0.16, 0.0, 0.16): gear((x, -0.18, 0.06), 0.055, 10, 0.02, "dbronze", (0, rad(90), 0))
def cover():  # pant v originu, deska leží v +Y
    box((0, 0.17, 0.012), (0.46, 0.34, 0.024), "bronze")
    gear((0, 0.17, 0.03), 0.09, 14, 0.02, "dbronze"); gear((0, 0.17, 0.042), 0.05, 9, 0.016, "bronze")
    cyl((0, 0.17, 0.055), 0.025, 0.03, "crystal", 6)
    for (x, y, r, t) in ((-0.15, 0.06, 0.04, 8), (0.15, 0.28, 0.045, 9), (0.16, 0.07, 0.03, 7), (-0.16, 0.28, 0.03, 7)):
        gear((x, y, 0.03), r, t, 0.012, "dbronze")
    box((-0.12, 0.17, 0.027), (0.05, 0.2, 0.006), "teal"); box((0.12, 0.17, 0.027), (0.05, 0.2, 0.006), "ruby")
    for k in range(10):
        t = 2 * math.pi * k / 10; cyl((math.cos(t) * 0.13, 0.17 + math.sin(t) * 0.13, 0.027), 0.008, 0.008, "bronze", 6)
    for x in (-0.21, 0.21):
        for y in (0.02, 0.32): cyl((x, y, 0.028), 0.012, 0.012, "dbronze", 6)

def rift():
    bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=4, radius=1); o = bpy.context.object; r = random.Random(13)
    for v in o.data.vertices:
        d = v.co.copy(); ang = math.atan2(d.z, d.y)
        w = 0.55 + 0.25 * math.sin(3 * ang) + 0.12 * math.sin(7 * ang + 1)
        v.co = Vector((d.x * 0.45 * (1 + 0.35 * r.random()), d.y * w * (1 + 0.12 * r.random()), d.z * 1.9 * (1 + 0.05 * r.random())))
        if d.z < -0.6: v.co.z -= (d.z + 0.6) ** 2 * 0.8 * r.random()           # stékající sliz
    o.data.update(); paint(o, "slime")
    for k in range(9):    # kapky a provazce slizu
        z = r.uniform(-1.8, -1.2); y = r.uniform(-0.4, 0.4)
        o2 = ico((r.uniform(0.0, 0.25), y, z - 0.3), (0.08, 0.08, r.uniform(0.25, 0.6)), "slime", 2)
    for k in range(18):   # střepy reality po okraji
        t = 2 * math.pi * k / 18; ry, rz = math.cos(t), math.sin(t)
        h = r.uniform(0.3, 0.7); ax = Vector((0, ry, rz))
        cone(Vector((0, ry * 0.7, rz * 1.85)) + ax * (h / 2), 0.07, 0.0, h, "black", 4, (math.atan2(-ry, rz), 0, 0))

def tentseg():
    cone((0, 0, 0.5), 0.16, 0.128, 1.02, "slime", 10)
    for k in range(4): ico((-0.12 + 0.01 * k, 0, 0.15 + k * 0.22), (0.03, 0.05, 0.05), "sucker", 1)

def eye():
    bpy.ops.mesh.primitive_uv_sphere_add(segments=16, ring_count=10, radius=1); paint(bpy.context.object, "eye")
    cyl((0.93, 0, 0), 0.55, 0.12, "iris", 16, (0, rad(90), 0))
    box((1.0, 0, 0), (0.04, 0.12, 0.8), "black")
def socket():
    bpy.ops.mesh.primitive_torus_add(major_radius=1.05, minor_radius=0.3, major_segments=16, minor_segments=8, rotation=(0, rad(90), 0)); paint(bpy.context.object, "slime")

if __name__ == "__main__":
    from mathutils import Euler, Quaternion
    ONLY = os.environ.get("VAULT_ONLY")
    jobs = [("Vault_Hole", hole, 128, 0.8), ("Vault_Cave", cave, 1024, 0.9), ("Vault_Shell", shell, 1024, 0.8),
            ("Vault_Ring0", lambda: ring(0), 128, 0.3), ("Vault_Ring1", lambda: ring(1), 128, 0.3), ("Vault_Ring2", lambda: ring(2), 128, 0.3), ("Vault_Ring3", lambda: ring(3), 128, 0.3),
            ("Vault_Core", core, 128, 0.3), ("Vault_Crystal", crystal, 32, 0.1), ("Vault_Book", book, 128, 0.1), ("Vault_BookCover", cover, 128, 0.05),
            ("Vault_Rift", rift, 128, 0.5), ("Vault_TentSeg", tentseg, 64, 0.2), ("Vault_Eye", eye, 64, 0.3), ("Vault_Socket", socket, 32, 0.3)]
    for nm, fn, res, ao in jobs:
        if ONLY and nm not in ONLY.split(","): continue
        reset(); fn(); bake_export(nm, res, ao=ao)
