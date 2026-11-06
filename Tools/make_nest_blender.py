# Blender: frakce Snovačů - stavby pavoučích hnízd (styl frakcí z Heroes of Might and Magic, temný Puppet Combo vzhled).
# Každá stavba má materiálové sloty podle jména (import_nest.py k nim přiřadí materiály):
#   Chitin (tmavý lesklý krunýř), Bone (kosti), Web (pavučina), Glow (jantarové světélkování), Flesh (tmavě rudé maso),
#   Egg (vejce, svítí zevnitř), Prey (oranžový skafandr kořisti v kokonu).
# Modely (1 jednotka = 1 m, origin dole uprostřed, +X dopředu):
#   SM_Nest_Hive     Úl            srdce hnízda: kupole z krunýře, kostěná žebra, otvory, korunka z trnů
#   SM_Nest_Eggs     Líheň         snůška svítících vajec v kolébce z pavučiny, pár rozbitých skořápek
#   SM_Nest_Spire    Snovací věž   kroucená věž s pavučinovými plachtami a snovací hlavou (plive pavučinu, hlava ve 6,3 m)
#   SM_Nest_Cocoon   Kokon         zapředená kořist zavěšená na kostěné trojnožce (zpod kokonu kouká bota skafandru)
#   SM_Nest_Totem    Oční totem    obratlový sloup s hlavou plnou očí (hlídá hnízdo)
#   SM_Nest_Gate     Brána         dvě obří pavoučí nohy zkřížené v oblouk, v něm kruhová pavučina
#   SM_Nest_Web      Pavučina      kruhová síť mezi dvěma kostěnými kůly
#   SM_Nest_Carpet   Zapředená zem placka pavučiny (6 m) na zem, pod ní nejde vysávat
#   SM_Nest_Throne   Královnin trůn citadela uprostřed nejvzdálenějšího hnízda: věž, čtyři nohy-pilíře, baldachýn, svítící srdce
#   SM_Nest_Crown    koruna královny (kosti + svítící kámen), sedí na hřbetě královny
#   Zapředené krátery (čím dál od základny, tím víc zapředené):
#   SM_NestCrater_A  Opředený      3,5 m: pár vláken přes okraj, chuchvalce, kokon na dně
#   SM_NestCrater_B  Zapředený     5 m: kruhová síť napnutá přes kráter, prověšená, vaky s vejci pod ní
#   SM_NestCrater_C  Zakuklený     6 m: stan z pavučinových plachet přes celý kráter, trychtýřový vchod, světlo zevnitř
#   SM_NestCrater_D  Kokonová jáma 7 m: kráter zarostlý pavučinovou kupou, z ní trčí kokony a kosti, uvnitř svítí
#   Materiály navíc: Rock (měsíční kámen) a Sheet (průsvitná pavučinová blána).
# Spuštění: blender -b --python make_nest_blender.py   (nebo pip bpy; LUNAR_OUT = složka pro FBX, výchozí ../Art)
import bpy, bmesh, math, os, random
from mathutils import Vector, Matrix, noise

OUT = os.environ.get("LUNAR_OUT", os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Art"))
SLOTS = ["Chitin", "Bone", "Web", "Glow", "Flesh", "Egg", "Prey", "Rock", "Sheet"]
PREVIEW = {"Chitin": (0.05, 0.045, 0.06), "Bone": (0.62, 0.57, 0.47), "Web": (0.85, 0.85, 0.88), "Glow": (1.0, 0.6, 0.12),
           "Flesh": (0.25, 0.03, 0.04), "Egg": (0.75, 0.55, 0.18), "Prey": (1.0, 0.38, 0.04),
           "Rock": (0.3, 0.29, 0.28), "Sheet": (0.8, 0.8, 0.84)}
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

# ======================= Úl (Hive) =======================
def hive(scale=1.0):
    s = scale
    bands = [(2.4 * s, 2.15 * s, 0.0, 0.9 * s), (2.2 * s, 1.85 * s, 0.75 * s, 1.65 * s), (1.95 * s, 1.5 * s, 1.5 * s, 2.35 * s),
             (1.6 * s, 1.05 * s, 2.2 * s, 2.95 * s), (1.15 * s, 0.55 * s, 2.8 * s, 3.45 * s), (0.6 * s, 0.15 * s, 3.3 * s, 3.65 * s)]
    shell(bands, 20, "Chitin", 3.0, 0.07 * s)
    for k in range(5):                                            # zapuštěné otvory s pyskem z krunýře
        a = 2 * math.pi * k / 5 + 0.3; z = (0.45 + 0.9 * (k % 2)) * s
        r = shell_r(bands, z) + 0.04 * s
        hole(Vector((math.cos(a) * r, math.sin(a) * r, z)), (math.cos(a), math.sin(a), 0.3), 0.34 * s, s)
    for k in range(7):                                            # kostěná žebra kolem kupole
        a = 2 * math.pi * k / 7 + 0.15
        out = Vector((math.cos(a), math.sin(a), 0))
        pts = [out * (2.85 - 0.25 * t * t) * s + Vector((0, 0, 0)) * 0 + Vector((0, 0, (3.0 * t) * s)) for t in (i / 7 for i in range(8))]
        pts = [Vector((p.x * (1 - 0.55 * (i / 7) ** 1.6), p.y * (1 - 0.55 * (i / 7) ** 1.6), p.z)) for i, p in enumerate(pts)]
        tube(pts, [0.14 * s * (1.0 - 0.45 * i / 7) for i in range(8)], "Bone", 6, True, True)
        spike(pts[-1], out + Vector((0, 0, 1.6)), 0.9 * s, 0.1 * s, (0, 0, -0.3), "Bone")
        for j in (2, 4):                                          # pavučina mezi žebry
            a2 = 2 * math.pi * (k + 1) / 7 + 0.15; o2 = Vector((math.cos(a2), math.sin(a2), 0))
            p2 = Vector((o2.x * (2.85 - 0.25 * (j / 7) ** 2) * s * (1 - 0.55 * (j / 7) ** 1.6), o2.y * (2.85 - 0.25 * (j / 7) ** 2) * s * (1 - 0.55 * (j / 7) ** 1.6), 3.0 * j / 7 * s))
            strand(pts[j], p2, 0.25, 0.02 * s)
        strand(pts[1] + Vector((0, 0, 0.1)), out * 4.2 * s + Vector((0, 0, 0.02)), 0.2, 0.02 * s)   # kotvy do země
    for k in range(9):                                            # korunka trnů
        a = 2 * math.pi * k / 9
        d = Vector((math.cos(a) * 0.5, math.sin(a) * 0.5, 1.0))
        spike(Vector((math.cos(a) * 0.35 * s, math.sin(a) * 0.35 * s, 3.45 * s)), d, (0.9 + 0.5 * (k % 2)) * s, 0.12 * s, (math.cos(a) * 0.3, math.sin(a) * 0.3, 0))
    blob((0, 0, 3.7 * s), (0.32 * s, 0.32 * s, 0.32 * s), "Glow", 2)
    for k in range(14):                                           # světélkující žilky
        a = rnd.uniform(0, 2 * math.pi); z0 = rnd.uniform(0.1, 1.8) * s
        pts = []
        for t in range(6):
            z = z0 + t * 0.28 * s; rr = 2.32 * s * (1 - (z / (3.62 * s)) ** 2.2) ** 0.5 + 0.02 * s
            aa = a + 0.12 * math.sin(t * 1.3 + k)
            pts.append(Vector((math.cos(aa) * rr, math.sin(aa) * rr, z)))
        tube(pts, 0.035 * s, "Glow", 4, False)
    for k in range(6):                                            # vejce u paty
        a = rnd.uniform(0, 2 * math.pi); r = 2.6 * s
        blob((math.cos(a) * r, math.sin(a) * r, 0.25 * s), (0.22 * s, 0.22 * s, 0.32 * s), "Egg", 2)


reset(); hive(1.0); export("SM_Nest_Hive")


# ======================= Líheň (Eggs) =======================
reset()
cradle = lathe([(0.0, 0.0), (0.9, 0.05), (1.25, 0.25), (1.35, 0.45), (1.25, 0.5)], 14, "Chitin")
lumpy(cradle, 0.05, 2.5, 1.0)
for k in range(10):                                               # kolébka z vláken
    a = 2 * math.pi * k / 10
    strand((math.cos(a) * 1.3, math.sin(a) * 1.3, 0.48), (math.cos(a + 2.2) * 1.3, math.sin(a + 2.2) * 1.3, 0.48), 0.12, 0.016)
    spike((math.cos(a) * 1.25, math.sin(a) * 1.25, 0.4), (math.cos(a), math.sin(a), 1.2), 0.7 + 0.3 * (k % 3), 0.07, (0, 0, -0.2), "Bone")
eggs = [(0, 0, 0.75, 1.2), (0.45, 0.2, 0.65, 1.0), (-0.4, 0.35, 0.62, 0.95), (-0.25, -0.45, 0.62, 1.0), (0.4, -0.35, 0.6, 0.9),
        (0.1, 0.55, 0.58, 0.85), (-0.65, -0.05, 0.55, 0.85), (0.72, 0.05, 0.52, 0.8), (0.0, -0.75, 0.5, 0.8)]
for i, (x, y, z, sc) in enumerate(eggs):
    tilt = (rnd.uniform(-0.3, 0.3), rnd.uniform(-0.3, 0.3), 0)
    if i == 7:                                                    # rozbité vejce: dvě skořápky z kosti
        for side in (-1, 1):
            o = lathe([(0.0, -0.3), (0.2, -0.22), (0.27, 0.0), (0.24, 0.12)], 10, "Bone", True)
            o.location = (x + side * 0.15, y, z - 0.1); o.rotation_euler = (side * 0.9, 0.3, 0)
        blob((x, y, z - 0.25), (0.25, 0.25, 0.06), "Flesh", 1)
        continue
    blob((x, y, z), (0.24 * sc, 0.24 * sc, 0.38 * sc), "Egg", 2, 0.015, i, tilt)
    tube([(x, y, z + 0.36 * sc), (x + 0.15, y + 0.1, z + 0.55 * sc), (x + 0.3, y + 0.25, 0.48)], 0.012, "Web", 4, False)
for k in range(5):
    blob((rnd.uniform(-0.6, 0.6), rnd.uniform(-0.6, 0.6), 0.4), (0.06, 0.06, 0.06), "Glow", 1)
export("SM_Nest_Eggs")


# ======================= Snovací věž (Spire) =======================
reset()
spine = [Vector((0.25 * math.sin(t * 2.2) - 0.35 * t * t, 0.2 * math.sin(t * 3.4 + 1), 6.0 * t + 0.6 * t * (1 - t))) for t in (i / 16 for i in range(17))]
spine = [p + Vector((0.9 * max(0, (p.z - 4.2) / 1.8) ** 2, 0, 0)) for p in spine]    # nahoře se ohýbá dopředu (+X) jako ocas štíra
rad = [0.95 * (1 - 0.72 * (i / 16) ** 0.8) for i in range(17)]
seg_limb(spine, rad[0], rad[-1], 6, "Chitin", False)
for i in range(1, 15):                                            # šupiny krunýře a kostěné trny v kruzích
    d = (spine[i + 1] - spine[i - 1]).normalized(); x, y = frame(d)
    for k in range(3):
        a = 2 * math.pi * k / 3 + i * 0.9
        side = x * math.cos(a) + y * math.sin(a)
        if i % 3 == 0:
            spike(spine[i] + side * rad[i] * 0.95, side * 1.0 + d * 0.35, 0.55 + 0.35 * (i < 8), 0.08, d * 0.3, "Bone", 5, 4)
        elif i % 3 == 1:
            o = blob(spine[i] + side * rad[i] * 0.85, (rad[i] * 0.55, rad[i] * 0.55, rad[i] * 0.2), "Chitin", 1)
for k in range(5):                                                # kořeny / patky
    a = 2 * math.pi * k / 5 + 0.2
    tube(curve((math.cos(a) * 0.7, math.sin(a) * 0.7, 0.6), (math.cos(a) * 1.9, math.sin(a) * 1.9, -0.05), (math.cos(a) * 0.3, math.sin(a) * 0.3, 0.55), 6), [0.32 - 0.05 * i for i in range(7)], "Chitin", 6, True, True)
top = spine[-1]
fwd = (spine[-1] - spine[-3]).normalized()
head = blob(top + fwd * 0.25, (0.62, 0.55, 0.55), "Chitin", 2, 0.06, 4.0)
mouth = top + fwd * 0.72
hole(mouth, fwd, 0.2, 1.0)
for k in range(4):                                                # kusadla kolem snovacího ústí
    a = math.pi / 4 + k * math.pi / 2
    x, y = frame(fwd); sd = x * math.cos(a) + y * math.sin(a)
    spike(mouth + sd * 0.26, fwd + sd * 0.5, 0.7, 0.07, -sd * 0.45, "Bone", 5, 6)
x, y = frame(fwd)
for k in range(8):                                                # oči na hlavě
    a = -0.9 + k * 0.26
    blob(top + fwd * 0.45 + (x * math.cos(a) + y * math.sin(a)) * 0.45 + Vector((0, 0, 0.32)), (0.055 + 0.03 * (k in (3, 4)),) * 3, "Glow", 1)
for k in range(3):                                                # plachty z vláken do země
    a = 2 * math.pi * k / 3 + 0.9
    g = Vector((math.cos(a) * 3.4, math.sin(a) * 3.4, 0.03))
    for j in range(7):
        p = spine[3 + j]
        strand(p, g + Vector((-math.sin(a), math.cos(a), 0)) * (j - 3) * 0.2, 0.04, 0.013)
    cyl(g, 0.13, 0.25, "Bone", 6)
    spike(g + Vector((0, 0, 0.1)), (0, 0, 1), 0.5, 0.08, (0, 0, 0), "Bone")
print("SPIRE_MOUTH", [round(v, 2) for v in mouth])
export("SM_Nest_Spire")


# ======================= Kokon (Cocoon) =======================
reset()
for k in range(3):                                                # kostěná trojnožka
    a = 2 * math.pi * k / 3
    foot = Vector((math.cos(a) * 1.15, math.sin(a) * 1.15, 0))
    tube(curve(foot, (0, 0, 2.55), (math.cos(a) * 0.45, math.sin(a) * 0.45, 0.2), 8), [0.09 - 0.04 * i / 8 for i in range(9)], "Bone", 6, True, True)
    spike(foot, (math.cos(a), math.sin(a), -0.2), 0.3, 0.08, (0, 0, 0), "Bone")
blob((0, 0, 2.6), (0.16, 0.16, 0.14), "Bone", 1)
co = lathe([(0.0, 0.45), (0.22, 0.52), (0.4, 0.8), (0.47, 1.2), (0.44, 1.6), (0.33, 1.95), (0.16, 2.2), (0.06, 2.35), (0.0, 2.4)], 14, "Web")
lumpy(co, 0.035, 5.0, 2.0)
pts = []
for sgn, ph in ((1, 0.0), (-1, 1.0), (1, 2.6)):                  # vlákna ovinutá křížem
    pts = []
    for i in range(90):
        t = i / 89; z = 0.5 + 1.85 * t; rr = 0.47 * math.sin(math.pi * min(1, (z - 0.42) / 2.0)) + 0.035
        pts.append(Vector((math.cos(sgn * t * 30 + ph) * rr, math.sin(sgn * t * 30 + ph) * rr, z)))
    tube(pts, 0.018, "Web", 4, False)
tube([(0, 0, 2.38), (0, 0, 2.6)], 0.03, "Web", 4)
o = blob((0.08, 0.05, 0.42), (0.11, 0.17, 0.09), "Prey", 1)        # bota skafandru kouká zespodu
blob((-0.1, -0.05, 0.47), (0.1, 0.15, 0.08), "Prey", 1)
blob((0.25, 0.2, 1.5), (0.12, 0.12, 0.12), "Glow", 1)              # svítící skvrna prosvítá vláknem
export("SM_Nest_Cocoon")


# ======================= Oční totem (Totem) =======================
reset()
for i in range(9):                                                # obratle
    z = 0.12 + i * 0.36
    o = lathe([(0.3 - 0.015 * i, 0), (0.24 - 0.012 * i, 0.12), (0.3 - 0.015 * i, 0.24)], 8, "Bone", True, z)
    for side in (-1, 1):
        spike((0, side * 0.25, z + 0.12), (0, side, 0.25), 0.35, 0.06, (0, 0, -0.1), "Bone")
    cyl((0, 0, z + 0.3), 0.15, 0.14, "Flesh", 6)
headc = Vector((0, 0, 3.75))
blob(headc, (0.75, 0.65, 0.55), "Chitin", 2, 0.06, 7.0)
eyes = [(0.62, 0, 0.1, 0.17), (0.55, 0.28, 0.25, 0.12), (0.55, -0.28, 0.25, 0.12), (0.5, 0.35, -0.05, 0.09), (0.5, -0.35, -0.05, 0.09), (0.4, 0.15, 0.4, 0.08), (0.4, -0.15, 0.4, 0.08), (0.62, 0.15, -0.15, 0.07)]
for x, y, z, r in eyes:
    blob(headc + Vector((x, y, z)), (r, r, r), "Glow", 2)
    blob(headc + Vector((x - 0.03, y, z)), (r * 1.25, r * 1.25, r * 1.25), "Flesh", 1)
for side in (-1, 1):                                              # rohy
    spike(headc + Vector((-0.2, side * 0.4, 0.3)), (-0.3, side * 0.8, 1.0), 1.4, 0.13, (-0.5, side * 0.2, -0.2), "Bone", 7, 8)
for k in range(4):                                                # cáry pavučiny z hlavy
    a = 2 * math.pi * k / 4 + 0.7
    strand(headc + Vector((math.cos(a) * 0.5, math.sin(a) * 0.5, -0.3)), (math.cos(a) * 1.8, math.sin(a) * 1.8, 0.02), 0.12, 0.016)
export("SM_Nest_Totem")


# ======================= Pavučinová brána (Gate) =======================
reset()
def giant_leg(foot, knee, tip, r):
    """Obří pavoučí noha: článkovaná (seg_limb), kostěný kloub v koleni, drápek na zemi."""
    a, b, c = Vector(foot), Vector(knee), Vector(tip)
    seg_limb(curve(a, b, (0, 0, 0.25), 8), r * 0.55, r * 0.95, 3, "Chitin", True)
    seg_limb(curve(b, c, (0, 0, 0.3), 8), r * 0.95, r * 0.6, 3, "Chitin", True)
    blob(b, (r * 1.35, r * 1.35, r * 1.35), "Bone", 1)
    spike(a, (a - b).normalized(), 0.5, r * 0.55, (0, 0, 0), "Bone")
giant_leg((0, -3.0, 0), (0, -2.1, 4.6), (0, 1.0, 5.1), 0.24)
giant_leg((0, 3.0, 0), (0, 2.1, 4.6), (0, -1.0, 5.1), 0.24)
orb_web((0, 0, 3.3), 1.95, 1.7, 14, 8, "x", 0.016, 0.03)
for k in range(5):                                                # cáry pod oblouk
    y = -1.6 + 0.8 * k
    strand((0, y, 1.9 + 0.3 * math.cos(y)), (0, y * 0.6, 1.0), -0.05, 0.012)
skull = blob((0.1, 0, 4.85), (0.35, 0.3, 0.32), "Bone", 2, 0.02, 9.0)     # lebka zavěšená v průsečíku
for side in (-1, 1): blob((0.38, side * 0.12, 4.88), (0.07, 0.07, 0.07), "Glow", 1)
tube([(0, 0, 5.25), (0.1, 0, 5.1)], 0.02, "Web", 4)
export("SM_Nest_Gate")


# ======================= Pavučina mezi kůly (Web) =======================
reset()
for y in (-2.0, 2.0):
    tube([(0, y, 0), (0.05, y * 1.02, 1.8), (-0.05, y * 1.05, 3.6)], [0.12, 0.1, 0.05], "Bone", 6, True, True)
    spike((-0.05, y * 1.05, 3.6), (0, y * 0.2, 1), 0.5, 0.05, (0, 0, 0), "Bone")
    blob((0.02, y, 2.6), (0.13, 0.13, 0.13), "Flesh", 1)
orb_web((0, 0, 2.0), 1.85, 1.6, 12, 8, "x", 0.015, 0.05)
for y in (-2.0, 2.0):
    for z in (0.4, 3.4):
        strand((0, y, z), (0, y * 0.55, 2.0 + (z - 2.0) * 0.55), 0.03, 0.014)
blob((0.03, 0.4, 2.3), (0.12, 0.12, 0.22), "Web", 1)              # zapředená moucha
export("SM_Nest_Web")


# ======================= Zapředená zem (Carpet) =======================
reset()
R = 3.0
for k in range(16):                                               # paprsky
    a = 2 * math.pi * k / 16 + rnd.uniform(-0.06, 0.06)
    pts = [Vector((math.cos(a) * R * t, math.sin(a) * R * t, 0.025 + 0.01 * math.sin(t * 7))) for t in (i / 8 for i in range(9))]
    tube(pts, 0.022, "Web", 4, False)
for ring in range(1, 9):                                          # soustředné smyčky (prověšené k středu)
    rr = R * ring / 9; pts = []
    for i in range(33):
        a = 2 * math.pi * i / 32; sag = 0.82 + 0.18 * abs(math.cos(8 * a))
        pts.append(Vector((math.cos(a) * rr * sag, math.sin(a) * rr * sag, 0.03)))
    tube(pts, 0.016, "Web", 4, False)
for k in range(6):                                                # chuchvalce
    a = rnd.uniform(0, 2 * math.pi); r = rnd.uniform(0.6, 2.4)
    blob((math.cos(a) * r, math.sin(a) * r, 0.04), (rnd.uniform(0.25, 0.45), rnd.uniform(0.25, 0.45), 0.05), "Web", 1, 0.01, k)
for k in range(4):                                                # kosti kořisti
    a = rnd.uniform(0, 2 * math.pi); r = rnd.uniform(0.8, 2.6)
    p = Vector((math.cos(a) * r, math.sin(a) * r, 0.05)); d = Vector((math.cos(a + 1.2), math.sin(a + 1.2), 0))
    tube([p - d * 0.25, p + d * 0.25], 0.035, "Bone", 5)
    blob(p - d * 0.27, (0.06, 0.06, 0.05), "Bone", 1); blob(p + d * 0.27, (0.06, 0.06, 0.05), "Bone", 1)
export("SM_Nest_Carpet")


# ======================= Královnin trůn (Throne) =======================
reset()
s = 1.7
tb = [(2.1 * s, 1.9 * s, 0.0, 1.0 * s), (1.9 * s, 1.6 * s, 0.85 * s, 1.9 * s), (1.65 * s, 1.35 * s, 1.75 * s, 2.8 * s), (1.4 * s, 1.15 * s, 2.65 * s, 3.7 * s),
      (1.2 * s, 0.9 * s, 3.55 * s, 4.6 * s), (0.95 * s, 0.55 * s, 4.45 * s, 5.4 * s), (0.6 * s, 0.2 * s, 5.25 * s, 5.95 * s)]
shell(tb, 24, "Chitin", 11.0, 0.08 * s)
for k in range(4):
    a = 2 * math.pi * k / 4 + math.pi / 4
    hole(Vector((math.cos(a) * (shell_r(tb, 3.3 * s) + 0.05 * s), math.sin(a) * (shell_r(tb, 3.3 * s) + 0.05 * s), 3.3 * s)), (math.cos(a), math.sin(a), 0.25), 0.35 * s, s)
heart = Vector((1.55 * s, 0, 1.7 * s))                            # svítící srdce za žebrovím vpředu
blob(heart, (0.7 * s, 0.9 * s, 0.9 * s), "Flesh", 2)
blob(heart + Vector((0.2 * s, 0, 0)), (0.45 * s, 0.55 * s, 0.55 * s), "Glow", 2)
for k in range(5):
    y = (-0.8 + 0.4 * k) * s
    tube(curve((1.6 * s, y, 0.5 * s), (1.5 * s, y * 0.9, 3.0 * s), (0.9 * s, 0, 0), 8), 0.1 * s, "Bone", 6, True, True)
for k in range(4):                                                # čtyři nohy-pilíře
    a = 2 * math.pi * k / 4 + math.pi / 4
    o = Vector((math.cos(a), math.sin(a), 0))
    giant_leg(o * 7.5 * s, o * 4.6 * s + Vector((0, 0, 6.2 * s)), o * 1.2 * s + Vector((0, 0, 5.4 * s)), 0.32 * s)
    for j in range(5):                                            # baldachýn: vlákna mezi nohami
        a2 = 2 * math.pi * (k + 1) / 4 + math.pi / 4; o2 = Vector((math.cos(a2), math.sin(a2), 0))
        strand(o * (4.6 - 0.5 * j) * s + Vector((0, 0, (6.2 - 0.15 * j) * s)), o2 * (4.6 - 0.5 * j) * s + Vector((0, 0, (6.2 - 0.15 * j) * s)), 0.18, 0.025 * s)
    strand(o * 4.6 * s + Vector((0, 0, 6.2 * s)), o * 9.0 * s + Vector((0, 0, 0.05)), 0.12, 0.03 * s)
for k in range(12):                                               # koruna z obřích trnů
    a = 2 * math.pi * k / 12
    spike(Vector((math.cos(a) * 0.6 * s, math.sin(a) * 0.6 * s, 5.4 * s)), (math.cos(a) * 0.6, math.sin(a) * 0.6, 1), (1.6 + 0.9 * (k % 3 == 0)) * s, 0.2 * s, (math.cos(a) * 0.6, math.sin(a) * 0.6, -0.1), "Bone" if k % 2 else "Chitin", 7, 8)
blob((0, 0, 6.1 * s), (0.5 * s, 0.5 * s, 0.5 * s), "Glow", 2)
for k in range(10):                                               # vejce kolem paty
    a = 2 * math.pi * k / 10 + 0.2
    blob((math.cos(a) * 2.5 * s, math.sin(a) * 2.5 * s, 0.35 * s), (0.25 * s, 0.25 * s, 0.38 * s), "Egg", 2, 0.01, k)
for k in range(20):                                               # žilky
    a = rnd.uniform(0, 2 * math.pi); z0 = rnd.uniform(0.3, 4.0) * s; pts = []
    for t in range(7):
        z = z0 + t * 0.3 * s; rr = (2.05 - 0.2 * z / s) * s if z < 1.6 * s else (1.3 - 0.1 * (z / s - 2.8)) * s
        pts.append(Vector((math.cos(a + 0.1 * math.sin(t + k)) * (rr + 0.03 * s), math.sin(a + 0.1 * math.sin(t + k)) * (rr + 0.03 * s), z)))
    tube(pts, 0.04 * s, "Glow", 4, False)
step = lathe([(3.4 * s, 0), (3.4 * s, 0.25 * s), (2.6 * s, 0.32 * s), (0.0, 0.32 * s)], 12, "Bone", False)   # kostěná plošina
lumpy(step, 0.03 * s, 2.0, 5.0, 0)
export("SM_Nest_Throne")


# ======================= Koruna královny (Crown) =======================
reset()
band = lathe([(0.32, 0.0), (0.34, 0.06), (0.3, 0.12)], 14, "Bone", True)
for k in range(7):
    a = 2 * math.pi * k / 7
    spike((math.cos(a) * 0.3, math.sin(a) * 0.3, 0.1), (math.cos(a) * 0.3, math.sin(a) * 0.3, 1), 0.35 + 0.15 * (k % 2), 0.05, (math.cos(a) * 0.2, math.sin(a) * 0.2, 0), "Bone")
blob((0.32, 0, 0.12), (0.08, 0.09, 0.11), "Glow", 2)
export("SM_Nest_Crown")


# ======================= Zapředené krátery =======================
def crater(R, depth=0.7, rim=0.55, seed=1.0):
    """Kráter: miska s valem (Rock), hrbolatý; vrací funkci výšky povrchu v poloměru r."""
    # dno misky leží na zemi (z = 0): koule Měsíce je pod kráterem plná, takže kráter stojí na povrchu jako val s miskou,
    # vnější svah zajede 0,3 m pod povrch (žádná mezera)
    prof = [(0.0, 0.0), (R * 0.35, depth * 0.08), (R * 0.65, depth * 0.4), (R * 0.85, depth * 0.9), (R, depth + rim), (R * 1.12, depth + rim * 0.75),
            (R * 1.3, (depth + rim) * 0.45), (R * 1.5, 0.08), (R * 1.62, -0.3)]
    o = lathe(prof, 32, "Rock", True)
    lumpy(o, 0.09, 1.3, seed, 1)
    for k in range(int(R * 2)):                                   # kameny na valu
        a = rnd.uniform(0, 2 * math.pi); r = R * rnd.uniform(1.0, 1.45)
        blob((math.cos(a) * r, math.sin(a) * r, (depth + rim) * (1.0 - (r / R - 1.0) * 1.6)), (rnd.uniform(0.15, 0.4),) * 2 + (rnd.uniform(0.1, 0.25),), "Rock", 2, 0.04, k + seed)
    def h(r):
        for (r0, z0), (r1, z1) in zip(prof, prof[1:]):
            if r0 <= r <= r1: return z0 + (z1 - z0) * (r - r0) / (r1 - r0)
        return 0.0
    return h

def rim_pt(R, a, h, up=0.05):
    return Vector((math.cos(a) * R, math.sin(a) * R, h(R) + up))

def sheet(pts_a, pts_b, sag=0.15, tear=0.0, seed=0):
    """Průsvitná blána mezi dvěma řadami bodů (stejně dlouhými), prověšená dovnitř/dolů, s náhodnými trhlinami (tear = podíl děr)."""
    rr = random.Random(seed)
    bm = bmesh.new(); rows = []
    NR = 9
    for i in range(NR):
        t = i / (NR - 1)
        row = []
        for j, (a, b) in enumerate(zip(pts_a, pts_b)):
            p = Vector(a).lerp(Vector(b), t)
            inward = -Vector((p.x, p.y, 0)).normalized() if p.xy.length > 0.01 else Vector((0, 0, 0))
            p += inward * (sag * 4 * t * (1 - t) * (0.6 + 0.4 * math.sin(math.pi * j / max(1, len(pts_a) - 1)))) - Vector((0, 0, 0.5 * sag * 4 * t * (1 - t)))
            p += Vector((rr.uniform(-1, 1), rr.uniform(-1, 1), rr.uniform(-1, 1))) * 0.04
            row.append(bm.verts.new(p))
        rows.append(row)
    for r0, r1 in zip(rows, rows[1:]):
        for k in range(len(r0) - 1):
            if rr.random() < tear: continue
            bm.faces.new((r0[k], r0[k + 1], r1[k + 1], r1[k]))
    return own(mesh_obj(bm), "Sheet", True)

# A: opředený (lehce)
reset()
h = crater(3.5, 0.6, 0.45, 2.0)
for k in range(7):
    a = rnd.uniform(0, 2 * math.pi); b = a + math.pi + rnd.uniform(-0.9, 0.9)
    strand(rim_pt(3.5, a, h), rim_pt(3.5, b, h), 0.06, 0.016)
for k in range(5):
    a = rnd.uniform(0, 2 * math.pi)
    tube([rim_pt(3.5, a, h, 0.02), rim_pt(1.8, a + 0.2, h, 0.03), rim_pt(0.6, a + 0.5, h, 0.04)], 0.014, "Web", 4, False)
for k in range(3):
    a = rnd.uniform(0, 2 * math.pi); r = rnd.uniform(1.0, 2.6)
    blob((math.cos(a) * r, math.sin(a) * r, h(r) + 0.03), (0.35, 0.3, 0.06), "Web", 1, 0.01, k)
co = lathe([(0.0, 0.0), (0.2, 0.05), (0.3, 0.3), (0.28, 0.65), (0.15, 0.9), (0.0, 0.95)], 10, "Web")
lumpy(co, 0.02, 6.0, 3.0, 1); co.rotation_euler = (1.35, 0, 0.6); co.location = (0.4, -0.3, h(0.5) + 0.25)
blob((0.15, -0.9, h(0.9) + 0.25), (0.1, 0.12, 0.08), "Prey", 1)
export("SM_NestCrater_A")

# B: zapředený (kruhová síť přes kráter)
reset()
R = 5.0
h = crater(R, 0.8, 0.55, 5.0)
sp = 16; anchors = []
for k in range(sp):
    a = 2 * math.pi * k / sp + rnd.uniform(-0.05, 0.05)
    p = rim_pt(R * 1.04, a, h, 0.25); anchors.append(p)
    tube([p - Vector((0, 0, 0.35)), p + Vector((0, 0, 0.2))], [0.07, 0.04], "Bone", 5)       # kůl na valu
c = Vector((0, 0, h(R) - 0.05))
for p in anchors: tube(curve(c, p, (0, 0, -0.35), 8), 0.017, "Web", 4, False)
pts = []
for i in range(sp * 9 + 1):
    a = 2 * math.pi * i / sp; f = 0.1 + 0.88 * i / (sp * 9)
    p = c.lerp(anchors[i % sp], f) - Vector((0, 0, 0.35 * 4 * f * (1 - f)))
    pts.append(p)
tube(pts, 0.013, "Web", 4, False)
for k in range(3):                                                # vaky s vejci pod sítí
    a = 2 * math.pi * k / 3 + 0.5; r = 1.6
    top = c.lerp(anchors[int(k * sp / 3) % sp], r / R) - Vector((0, 0, 0.3))
    tube([top, top - Vector((0, 0, 0.5))], 0.015, "Web", 4)
    blob(top - Vector((0, 0, 0.8)), (0.32, 0.32, 0.42), "Sheet", 2, 0.03, k)
    for j in range(4): blob(top - Vector((0.1 * math.cos(j * 1.6), 0.1 * math.sin(j * 1.6), 0.8 + 0.08 * (j % 2))), (0.13, 0.13, 0.17), "Egg", 1)
for k in range(4):                                                # kosti na dně
    a = rnd.uniform(0, 2 * math.pi); r = rnd.uniform(0.5, 2.5); p = Vector((math.cos(a) * r, math.sin(a) * r, h(r) + 0.05)); d = Vector((math.cos(a + 1), math.sin(a + 1), 0))
    tube([p - d * 0.3, p + d * 0.3], 0.04, "Bone", 5)
export("SM_NestCrater_B")

# C: zakuklený (stan z blan)
reset()
R = 6.0
h = crater(R, 0.9, 0.6, 8.0)
ribs = 10; apex = Vector((0.4, 0.2, 4.2)); ribpts = []
for k in range(ribs):
    a = 2 * math.pi * k / ribs
    foot = rim_pt(R * 1.02, a, h, 0.0)
    pts = curve(foot, apex, (math.cos(a) * 1.2, math.sin(a) * 1.2, 0.9), 10)
    ribpts.append(pts)
    tube(pts, 0.03, "Web", 4, False)
    tube([foot - Vector((0, 0, 0.3)), foot + Vector((0, 0, 0.3))], [0.08, 0.05], "Bone", 5)
gap = 3                                                           # mezi žebry blány, jedna mezera = vchod
for k in range(ribs):
    if k == gap: continue
    A, B = ribpts[k], ribpts[(k + 1) % ribs]
    sheet(A[:10], B[:10], 0.18, 0.04, k)
for k in range(ribs):                                             # vodorovné obruče
    for j in (3, 6):
        strand(ribpts[k][j], ribpts[(k + 1) % ribs][j], 0.08, 0.013)
for k in range(5):                                                # kokony zavěšené na stanu
    rp = ribpts[(k * 2 + 1) % ribs][5]
    tube([rp, rp + Vector((rp.x, rp.y, 0)).normalized() * 0.3 - Vector((0, 0, 0.4))], 0.015, "Web", 4)
    co = lathe([(0.0, -0.9), (0.18, -0.75), (0.26, -0.4), (0.22, -0.1), (0.0, 0.0)], 10, "Web")
    lumpy(co, 0.02, 6.0, k + 30, 1); co.location = rp + Vector((rp.x, rp.y, 0)).normalized() * 0.3 - Vector((0, 0, 0.4))
a0 = 2 * math.pi * (gap + 0.5) / ribs                             # trychtýřový vchod
m = (ribpts[gap][2] + ribpts[(gap + 1) % ribs][2]) * 0.5
out = Vector((math.cos(a0), math.sin(a0), 0))
fun = [m + out * 1.2 - Vector((0, 0, 0.6)), m + out * 0.4, m - out * 0.6, m - out * 1.6 - Vector((0, 0, 0.6))]
tube(fun, [0.9, 0.75, 0.55, 0.4], "Sheet", 10, False, True)
tube(fun[1:], [0.6, 0.45, 0.32], "Flesh", 10, True, True)
blob(m - out * 1.4 - Vector((0, 0, 0.5)), (0.35, 0.35, 0.35), "Glow", 2)
blob((0, 0, h(0) + 0.6), (0.6, 0.6, 0.5), "Glow", 2)               # světlo zevnitř prosvítá blánou
for k in range(6):
    a = rnd.uniform(0, 2 * math.pi); r = R * rnd.uniform(1.15, 1.5)
    strand(rim_pt(R, a, h, 0.3), rim_pt(r, a + 0.1, h, 0.02), 0.04, 0.014)
export("SM_NestCrater_C")

# D: kokonová jáma (kráter zarostlý pavučinovou kupou)
reset()
R = 7.0
h = crater(R, 1.0, 0.65, 13.0)
mound = lathe([(R * 1.05, h(R) - 0.1), (R * 0.95, 1.9), (R * 0.75, 2.9), (R * 0.5, 3.6), (R * 0.25, 4.0), (0.0, 4.1)], 26, "Sheet", True)
lumpy(mound, 0.55, 0.35, 21.0, 2)
for k in range(40):                                               # vlákna přes kupu
    a = rnd.uniform(0, 2 * math.pi); b = a + rnd.uniform(1.2, 2.6)
    pa = Vector((math.cos(a) * R * 0.98, math.sin(a) * R * 0.98, 1.7)); pb = Vector((math.cos(b) * R * 0.98, math.sin(b) * R * 0.98, 1.7))
    mid = (pa + pb) * 0.5; mid.z = 1.0 + 3.2 * (1 - (mid.xy.length / R) ** 2) + 0.2
    tube(curve(pa, pb, (mid - (pa + pb) * 0.5) * 1.0, 10), 0.02, "Web", 4, False)
for k in range(9):                                                # kokony trčí z kupy
    a = 2 * math.pi * k / 9 + rnd.uniform(-0.2, 0.2); r = R * rnd.uniform(0.35, 0.8)
    z = 1.0 + 3.1 * (1 - (r / R) ** 2) ** 0.8
    n = Vector((math.cos(a) * 0.6, math.sin(a) * 0.6, 1.0)).normalized()
    co = lathe([(0.0, -0.3), (0.25, -0.1), (0.33, 0.35), (0.25, 0.8), (0.1, 1.0), (0.0, 1.05)], 10, "Web")
    lumpy(co, 0.025, 6.0, k, 1)
    co.rotation_euler = n.to_track_quat('Z', 'Y').to_euler(); co.location = (math.cos(a) * r, math.sin(a) * r, z - 0.2)
    if k % 3 == 0: blob(co.location + n * 1.05, (0.1, 0.13, 0.1), "Prey", 1)
for k in range(6):                                                # trhliny se světlem
    a = rnd.uniform(0, 2 * math.pi); r = R * rnd.uniform(0.3, 0.7); z = 1.0 + 3.1 * (1 - (r / R) ** 2) ** 0.8
    blob((math.cos(a) * r, math.sin(a) * r, z + 0.05), (0.45, 0.25, 0.1), "Glow", 1, 0, 0, (0, 0, a))
    blob((math.cos(a) * r, math.sin(a) * r, z + 0.02), (0.6, 0.35, 0.12), "Flesh", 1, 0, 0, (0, 0, a))
for k in range(6):                                                # trny a kosti z kupy
    a = rnd.uniform(0, 2 * math.pi); r = R * rnd.uniform(0.2, 0.85); z = 1.0 + 3.1 * (1 - (r / R) ** 2) ** 0.8
    spike((math.cos(a) * r, math.sin(a) * r, z - 0.1), (math.cos(a) * 0.5, math.sin(a) * 0.5, 1), rnd.uniform(0.8, 1.6), 0.09, (0, 0, -0.2), "Bone", 5, 5)
for k in range(10):
    a = 2 * math.pi * k / 10
    strand(Vector((math.cos(a) * R * 1.0, math.sin(a) * R * 1.0, 1.8)), rim_pt(R * 1.45, a + 0.15, h, 0.02), 0.03, 0.016)
export("SM_NestCrater_D")
