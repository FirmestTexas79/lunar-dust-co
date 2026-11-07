# Blender: sdílené pomůcky pro modely frakce Snovačů (make_nest_blender.py, make_brood_blender.py).
# Tvary jsou objekty s materiálovým slotem podle jména (Chitin, Bone, Web, Glow, Flesh, Egg, Prey, Rock, Sheet, Eye),
# export() je spojí do jednoho modelu a uloží FBX do LUNAR_OUT (výchozí ../Art).
import bpy, bmesh, math, os, random
from mathutils import Vector, Matrix, noise

OUT = os.environ.get("LUNAR_OUT", os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Art"))
SLOTS = ["Chitin", "Bone", "Web", "Glow", "Flesh", "Egg", "Prey", "Rock", "Sheet"]
PREVIEW = {"Chitin": (0.05, 0.045, 0.06), "Bone": (0.62, 0.57, 0.47), "Web": (0.85, 0.85, 0.88), "Glow": (1.0, 0.6, 0.12),
           "Flesh": (0.25, 0.03, 0.04), "Egg": (0.75, 0.55, 0.18), "Prey": (1.0, 0.38, 0.04),
           "Rock": (0.3, 0.29, 0.28), "Regolith": (0.6, 0.58, 0.55), "Sheet": (0.8, 0.8, 0.84), "Eye": (1.0, 0.75, 0.2)}
P = []
rnd = random.Random(7)


def reset():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    P.clear()


def mat(name):
    m = bpy.data.materials.get(name)
    if not m:
        m = bpy.data.materials.new(name)
        m.diffuse_color = PREVIEW[name] + (1,)
    return m


def own(o, slot, smooth=False):
    o.data.materials.clear()
    o.data.materials.append(mat(slot))
    for p in o.data.polygons: p.use_smooth = smooth
    P.append(o)
    return o


def mesh_obj(bm, name="m"):
    me = bpy.data.meshes.new(name); bm.to_mesh(me); bm.free()
    o = bpy.data.objects.new(name, me); bpy.context.collection.objects.link(o)
    return o


def frame(d):
    d = d.normalized()
    a = Vector((0, 0, 1)) if abs(d.z) < 0.9 else Vector((1, 0, 0))
    x = d.cross(a).normalized(); y = d.cross(x).normalized()
    return x, y


def tube(pts, radii, slot, sides=5, cap=True, smooth=False):
    """Trubka po lomené čáře pts; radii = poloměr v každém bodě (nebo jedno číslo). Poloměr 0 = špička."""
    pts = [Vector(p) for p in pts]
    if not isinstance(radii, (list, tuple)): radii = [radii] * len(pts)
    bm = bmesh.new(); rings = []
    prevx = None
    for i, p in enumerate(pts):
        d = (pts[min(i + 1, len(pts) - 1)] - pts[max(i - 1, 0)])
        x, y = frame(d)
        if prevx is not None:                       # paralelní transport, ať se trubka nekroutí
            x = (prevx - d.normalized() * prevx.dot(d.normalized())).normalized(); y = d.normalized().cross(x)
        prevx = x
        r = radii[i]
        if r <= 1e-5: rings.append(bm.verts.new(p)); continue
        rings.append([bm.verts.new(p + (x * math.cos(a) + y * math.sin(a)) * r) for a in (2 * math.pi * k / sides for k in range(sides))])
    for a, b in zip(rings, rings[1:]):
        if isinstance(a, list) and isinstance(b, list):
            for k in range(sides): bm.faces.new((a[k], a[(k + 1) % sides], b[(k + 1) % sides], b[k]))
        elif isinstance(a, list): [bm.faces.new((a[k], a[(k + 1) % sides], b)) for k in range(sides)]
        elif isinstance(b, list): [bm.faces.new((a, b[(k + 1) % sides], b[k])) for k in range(sides)]
    if cap and isinstance(rings[0], list): bm.faces.new(list(reversed(rings[0])))
    if cap and isinstance(rings[-1], list): bm.faces.new(rings[-1])
    return own(mesh_obj(bm), slot, smooth)


def curve(a, b, bend, n=8):
    """Body oblouku z a do b, prohnutého o vektor bend uprostřed."""
    a, b, bend = Vector(a), Vector(b), Vector(bend)
    return [a.lerp(b, t) + bend * (4 * t * (1 - t)) for t in (i / n for i in range(n + 1))]


def strand(a, b, sag=0.15, r=0.018, n=8):
    """Vlákno pavučiny mezi a a b, prověšené dolů."""
    L = (Vector(b) - Vector(a)).length
    return tube(curve(a, b, (0, 0, -sag * L), n), r, "Web", 4, False)


def spike(base, d, length, r, curl=(0, 0, 0), slot="Chitin", sides=6, n=6):
    """Zahnutý trn: od base směrem d, zužuje se do špičky."""
    base, d, curl = Vector(base), Vector(d).normalized(), Vector(curl)
    pts = [base + d * length * t + curl * length * t * t for t in (i / n for i in range(n + 1))]
    return tube(pts, [r * (1 - t) ** 0.8 if i < n else 0 for i, t in enumerate(i / n for i in range(n + 1))], slot, sides)


def lathe(profile, segs, slot, smooth=True, z0=0.0):
    bm = bmesh.new(); rings = []
    for r, z in profile:
        if r == 0.0: rings.append(bm.verts.new((0, 0, z + z0)))
        else: rings.append([bm.verts.new((r * math.cos(a), r * math.sin(a), z + z0)) for a in (2 * math.pi * i / segs for i in range(segs))])
    for a, b in zip(rings, rings[1:]):
        for i in range(segs):
            j = (i + 1) % segs
            if isinstance(a, list) and isinstance(b, list): bm.faces.new((a[i], a[j], b[j], b[i]))
            elif isinstance(b, list): bm.faces.new((a, b[j], b[i]))
            else: bm.faces.new((a[i], a[j], b))
    if isinstance(rings[0], list): bm.faces.new(list(reversed(rings[0])))
    if isinstance(rings[-1], list): bm.faces.new(rings[-1])
    return own(mesh_obj(bm), slot, smooth)


def lumpy(o, amp, scale, seed, level=1):
    """Hrbolatý organický povrch (posun vrcholů šumem podél normály)."""
    if level:
        m = o.modifiers.new("Sub", 'SUBSURF'); m.levels = level
        bpy.context.view_layer.objects.active = o; bpy.ops.object.modifier_apply(modifier="Sub")
    o.data.update()
    for v in o.data.vertices:
        p = v.co * scale + Vector((seed, seed * 0.7, seed * 1.3))
        v.co += v.normal * (noise.noise(p) * 0.7 + noise.noise(p * 2.7) * 0.3) * amp
    for p in o.data.polygons: p.use_smooth = True
    return o


def blob(loc, size, slot, sub=2, amp=0.0, seed=1.0, rot=(0, 0, 0)):
    bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=sub, radius=1, location=loc, rotation=rot)
    o = bpy.context.object; o.scale = size
    bpy.ops.object.transform_apply(location=False, rotation=True, scale=True)
    own(o, slot, True)
    if amp: lumpy(o, amp, 2.0 / max(size), seed, 0)
    return o


def cyl(loc, r, h, slot, verts=8, rot=(0, 0, 0)):
    bpy.ops.mesh.primitive_cylinder_add(vertices=verts, radius=r, depth=h, location=loc, rotation=rot)
    return own(bpy.context.object, slot)


def orb_web(center, rx, rz, spokes=12, turns=7, axis="y", r=0.014, sag=0.06):
    """Kruhová pavučina (paprsky + spirála) v rovině kolmé na osu axis, střed center, poloosy rx (vodorovně) a rz (svisle)."""
    c = Vector(center)
    def P2(a, f): return c + (Vector((math.cos(a) * rx * f, 0, math.sin(a) * rz * f)) if axis == "y" else Vector((0, math.cos(a) * rx * f, math.sin(a) * rz * f)))
    for k in range(spokes):
        a = 2 * math.pi * k / spokes + rnd.uniform(-0.08, 0.08)
        tube([P2(a, 0.04), P2(a, 1.0)], r, "Web", 4, False)
    pts = []
    for i in range(turns * spokes + 1):
        a = 2 * math.pi * i / spokes; f = 0.12 + 0.86 * i / (turns * spokes)
        pts.append(P2(a, f) + Vector((0, 0, -sag * f * math.sin(math.pi * (i % spokes) / spokes))))
    tube(pts, r * 0.8, "Web", 4, False)


def export(name):
    bpy.ops.object.select_all(action='DESELECT')
    for o in P: o.select_set(True)
    bpy.context.view_layer.objects.active = P[0]
    bpy.ops.object.join(); o = bpy.context.object; o.name = name
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)   # origin = počátek světa (dole uprostřed)
    bpy.ops.export_scene.fbx(filepath=os.path.join(OUT, name + ".fbx"), use_selection=True, mesh_smooth_type='FACE')
    print("MODEL_OK", name, len(o.data.polygons), [round(v, 2) for v in o.dimensions], [m.name for m in o.data.materials])


def ring_pts(n, r, z=0.0, jitter=0.0, phase=0.0):
    return [Vector((math.cos(phase + 2 * math.pi * k / n) * (r + rnd.uniform(-jitter, jitter)), math.sin(phase + 2 * math.pi * k / n) * (r + rnd.uniform(-jitter, jitter)), z)) for k in range(n)]




def seg_limb(pts, r0, r1, segs=4, slot="Chitin", hairs=True):
    """Článkovaná končetina: po křivce pts články krunýře, mezi nimi tenčí klouby a na článcích chlupy/trny."""
    pts = [Vector(p) for p in pts]; n = len(pts) - 1
    for k in range(segs):
        a, b = round(k * n / segs), round((k + 1) * n / segs)
        sub = pts[a:b + 1]
        rr = [(r0 + (r1 - r0) * (a + i) / n) * (0.82 if i in (0, len(sub) - 1) else 1.0 + 0.12 * math.sin(math.pi * i / max(1, len(sub) - 1))) for i in range(len(sub))]
        tube(sub, rr, slot, 7, True, True)
        j = pts[b]; rj = (r0 + (r1 - r0) * b / n) * 0.95
        if k < segs - 1: blob(j, (rj, rj, rj), "Bone", 1)
        if hairs:
            for i in range(1, len(sub) - 1, 2):
                d = (sub[i + 1] - sub[i - 1]).normalized(); x, y = frame(d)
                for side in (x, -x * 0.6 + y * 0.8):
                    spike(sub[i] + side * rr[i] * 0.9, side + d * 0.8, rr[i] * 1.6, rr[i] * 0.22, (0, 0, 0), "Bone", 4, 3)


def shell(radii_heights, segs, slot="Chitin", seed=1.0, amp=0.06):
    """Krunýř z překrývajících se pásů (jako sršní hnízdo nebo zadeček brouka): [(r_dole, r_nahore, z_dole, z_nahore), ...]."""
    for i, (rb, rt, zb, zt) in enumerate(radii_heights):
        o = lathe([(rb * 0.97, zb), (rb * 1.06, zb + (zt - zb) * 0.12), (rb, zb + (zt - zb) * 0.35), (rt, zt), (rt * 0.6, zt + 0.02), (0.0, zt + 0.03)], segs, slot)
        lumpy(o, amp, 1.6 / max(rb, 0.3), seed + i * 1.7)


def hole(center, outward, r, s=1.0):
    """Zapuštěný otvor na povrchu (center leží na povrchu): chitinový pysk, tmavě rudý vnitřek, hluboko světlo, přes něj vlákna."""
    c, n = Vector(center), Vector(outward).normalized()
    x, y = frame(n)
    ring = [c + n * 0.02 + (x * math.cos(a) * r + y * math.sin(a) * r * 1.25) for a in (2 * math.pi * k / 16 for k in range(17))]
    tube(ring, r * 0.2, "Chitin", 6, False, True)
    for k in range(4):                                                    # vnitřek: zužující se trychtýř dovnitř
        f = 1.0 - 0.22 * k
        pass
    inner = []
    for k in range(5):
        t = k / 4; rr = r * (1.0 - 0.75 * t)
        inner.append((c - n * (r * 0.9 * t), rr))
    tube([p for p, _ in inner], [q for _, q in inner], "Flesh", 10, True, True)
    blob(c - n * r * 0.55, (r * 0.28, r * 0.28, r * 0.28), "Glow", 1)
    for k in range(3):                                                    # vlákna přes otvor
        a = rnd.uniform(0, math.pi)
        tube([c + n * 0.04 + (x * math.cos(a) + y * math.sin(a) * 1.25) * r * 1.05, c + n * 0.04 - (x * math.cos(a) + y * math.sin(a) * 1.25) * r * 1.05], 0.012 * s + 0.004, "Web", 4, False)


def shell_r(bands, z):
    """Poloměr krunýře (shell) ve výšce z."""
    for rb, rt, zb, zt in reversed(bands):
        if zb <= z <= zt: return rb + (rt - rb) * (z - zb) / (zt - zb)
    return bands[0][0]

