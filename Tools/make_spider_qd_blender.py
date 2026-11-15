# Blender: pavouci ve stylu Queen's Domain (malované stíny v textuře: tvrdá tma v záhybech, světlé hrany, tahy štětcem, skvrny).
# Stejné rozhraní jako dřív, takže C++ (EnemyUnit, IK nohou) se nemění:
#   SM_<Druh>_Body  tělo, origin na zemi pod hrudí, kouká k +X;  SM_Spider_Eyes  svítící oči obyčejného pavouka (stejné souřadnice)
#   SM_<Druh>_SegA/B/C  články nohy podél +X s počátkem v kloubu, délky 1,3 / 1,5 / 0,75 m (SpLA/SpLB/SpLC v EnemyUnit)
#   Druhy: Spider (kovově šedý, tyrkysové oči), Queen (rezavě rudohnědá, korunka bodců), Jumper (bledý skákač s velkýma očima)
# Textura se peče jako EMIT z „malovacího“ shaderu (AO s tvrdými stupni, AO zevnitř = světlé hrany, světlo shora, tahy, skvrny).
# Spuštění: LUNAR_OUT=<složka> [SPQ_ONLY=Spider,Queen] python3 make_spider_qd_blender.py   (pip bpy)
import bpy, bmesh, math, os, random
from mathutils import Vector
OUT = os.environ.get("LUNAR_OUT", "."); ONLY = os.environ.get("SPQ_ONLY", "")
LA, LB, LC = 1.3, 1.5, 0.75
R = random.Random(7)

def reset():
    bpy.ops.wm.read_factory_settings(use_empty=True)

def bezier(a, c, b, n):
    a, c, b = Vector(a), Vector(c), Vector(b)
    return [a * (1 - t) ** 2 + c * 2 * t * (1 - t) + b * t * t for t in (i / (n - 1) for i in range(n))]

def loft(pts, radii, sides=12, sx=1.0, sz=1.0, up=Vector((0, 0, 1)), roll=0.0, cap0=True, cap1=True, bump=None):
    """Potažený tvar: kroužek v každém bodu. bump(i, k) -> násobek poloměru (žebra, hrbolky)."""
    me = bpy.data.meshes.new("p"); bm = bmesh.new(); rings = []
    n = len(pts)
    for i, p in enumerate(pts):
        p = Vector(p); t = (Vector(pts[min(i + 1, n - 1)]) - Vector(pts[max(i - 1, 0)])).normalized()
        side = t.cross(up)
        if side.length < 1e-4: side = Vector((0, 1, 0))
        side.normalize(); nrm = side.cross(t).normalized()
        ring = []
        for k in range(sides):
            a = roll + 2 * math.pi * k / sides; r = radii[i] * (bump(i, k) if bump else 1.0)
            ring.append(bm.verts.new(p + side * math.cos(a) * r * sx + nrm * math.sin(a) * r * sz))
        rings.append(ring)
    for i in range(n - 1):
        for k in range(sides): bm.faces.new((rings[i][k], rings[i][(k + 1) % sides], rings[i + 1][(k + 1) % sides], rings[i + 1][k]))
    for cap, ring, last in ((cap0, rings[0], False), (cap1, rings[-1], True)):
        if not cap: continue
        c = bm.verts.new(sum((v.co for v in ring), Vector()) / sides)
        for k in range(sides): bm.faces.new((ring[k], ring[(k + 1) % sides], c) if last else (ring[(k + 1) % sides], ring[k], c))
    bm.normal_update(); bm.to_mesh(me); bm.free()
    for poly in me.polygons: poly.use_smooth = True
    o = bpy.data.objects.new("p", me); bpy.context.scene.collection.objects.link(o)
    return o

def prof(n, f): return [f(i / (n - 1)) for i in range(n)]
def ell(u, r, a=0.6): return r * max(math.sin(math.pi * min(max(u, 0.02), 0.98)), 0.02) ** a

def paint_mat(name, col, dark, stroke_axis="X", stroke_scale=6.0, spots=0.5, glow=False, aod=0.35):
    """Malovací shader: barva * tvrdě stupňovaný AO (tma v záhybech) * světlo shora + světlé hrany + tahy štětcem + skvrny."""
    m = bpy.data.materials.new(name); m.use_nodes = True; nt = m.node_tree; N, Lk = nt.nodes, nt.links
    for x in list(N): N.remove(x)
    out = N.new("ShaderNodeOutputMaterial"); em = N.new("ShaderNodeEmission"); Lk.new(em.outputs[0], out.inputs["Surface"])
    if glow:
        em.inputs["Color"].default_value = (*col, 1); return m
    tc = N.new("ShaderNodeTexCoord")
    ao = N.new("ShaderNodeAmbientOcclusion"); ao.inputs["Distance"].default_value = aod; ao.samples = 16
    ramp = N.new("ShaderNodeValToRGB"); cr = ramp.color_ramp; cr.interpolation = 'CONSTANT'   # tvrdé stupně stínu
    cr.elements[0].position = 0.0; cr.elements[0].color = (0.10, 0.10, 0.10, 1); cr.elements[1].position = 0.62; cr.elements[1].color = (1, 1, 1, 1)
    e2 = cr.elements.new(0.42); e2.color = (0.45, 0.45, 0.45, 1)
    Lk.new(ao.outputs["AO"], ramp.inputs["Fac"])
    edge = N.new("ShaderNodeAmbientOcclusion"); edge.inside = True; edge.inputs["Distance"].default_value = 0.05; edge.samples = 16   # zevnitř: vystouplé hrany
    er = N.new("ShaderNodeMapRange"); er.inputs["From Min"].default_value = 0.6; er.inputs["From Max"].default_value = 0.95; er.inputs["To Min"].default_value = 0.7; er.inputs["To Max"].default_value = 0.0
    Lk.new(edge.outputs["AO"], er.inputs["Value"])
    geo = N.new("ShaderNodeNewGeometry"); sn = N.new("ShaderNodeSeparateXYZ"); Lk.new(geo.outputs["Normal"], sn.inputs[0])
    top = N.new("ShaderNodeMapRange"); top.inputs["From Min"].default_value = -1; top.inputs["From Max"].default_value = 1; top.inputs["To Min"].default_value = 0.62; top.inputs["To Max"].default_value = 1.18
    Lk.new(sn.outputs["Z"], top.inputs["Value"])
    wv = N.new("ShaderNodeTexWave"); wv.bands_direction = stroke_axis; wv.inputs["Scale"].default_value = stroke_scale; wv.inputs["Distortion"].default_value = 3.0; wv.inputs["Detail"].default_value = 3.0
    Lk.new(tc.outputs["Object"], wv.inputs["Vector"])
    wr = N.new("ShaderNodeMapRange"); wr.inputs["To Min"].default_value = 0.7; wr.inputs["To Max"].default_value = 1.15; Lk.new(wv.outputs["Fac"], wr.inputs["Value"])
    nz = N.new("ShaderNodeTexNoise"); nz.inputs["Scale"].default_value = 3.5; nz.inputs["Detail"].default_value = 2.0; Lk.new(tc.outputs["Object"], nz.inputs["Vector"])
    nr = N.new("ShaderNodeValToRGB"); nr.color_ramp.elements[0].position = 0.5 - 0.15 * spots; nr.color_ramp.elements[0].color = (*[0.5 * a + 0.5 * b for a, b in zip(dark, col)], 1); nr.color_ramp.elements[1].position = 0.62; nr.color_ramp.elements[1].color = (*col, 1)
    Lk.new(nz.outputs["Fac"], nr.inputs["Fac"])
    def mul(a, b):
        x = N.new("ShaderNodeMix"); x.data_type = 'RGBA'; x.blend_type = 'MULTIPLY'; x.inputs["Factor"].default_value = 1.0
        Lk.new(a, x.inputs[6]); Lk.new(b, x.inputs[7]); return x.outputs[2]
    c = mul(nr.outputs["Color"], ramp.outputs["Color"]); c = mul(c, top.outputs["Result"]); c = mul(c, wr.outputs["Result"])
    ad = N.new("ShaderNodeMix"); ad.data_type = 'RGBA'; ad.blend_type = 'ADD'; ad.inputs["Factor"].default_value = 1.0
    hl = N.new("ShaderNodeMix"); hl.data_type = 'RGBA'; hl.blend_type = 'MULTIPLY'; hl.inputs["Factor"].default_value = 1.0
    hl.inputs[6].default_value = (min(1, col[0] * 1.6 + 0.25), min(1, col[1] * 1.6 + 0.25), min(1, col[2] * 1.6 + 0.25), 1); Lk.new(er.outputs["Result"], hl.inputs[7])
    Lk.new(c, ad.inputs[6]); Lk.new(hl.outputs[2], ad.inputs[7])
    Lk.new(ad.outputs[2], em.inputs["Color"])
    return m

def finish(name, objs, res, mats_by_obj):
    """Spojí díly, nový UV, zapeče EMIT do T_<name> (res), přepojí na texturu a vyexportuje SM_<name>."""
    for o, mt in zip(objs, mats_by_obj): o.data.materials.clear(); o.data.materials.append(mt)
    bpy.ops.object.select_all(action='DESELECT')
    for o in objs: o.select_set(True)
    bpy.context.view_layer.objects.active = objs[0]; bpy.ops.object.join(); o = bpy.context.object; o.name = "SM_" + name
    bpy.ops.object.transform_apply(location=False, rotation=True, scale=True)
    for u in list(o.data.uv_layers): o.data.uv_layers.remove(u)   # oči (koule) nesou vlastní UV, lofty žádné: jen nový atlas
    o.data.uv_layers.active = o.data.uv_layers.new(name="T")
    bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT'); bpy.ops.uv.smart_project(angle_limit=math.radians(55), island_margin=0.015); bpy.ops.object.mode_set(mode='OBJECT')
    img = bpy.data.images.new("T_" + name, res, res)
    for m in o.data.materials:
        t = m.node_tree.nodes.new("ShaderNodeTexImage"); t.image = img; m.node_tree.nodes.active = t
    sc = bpy.context.scene; sc.render.engine = 'CYCLES'; sc.cycles.device = 'CPU'; sc.cycles.samples = 32; sc.render.bake.margin = 3
    bpy.ops.object.select_all(action='DESELECT'); o.select_set(True); bpy.context.view_layer.objects.active = o
    bpy.ops.object.bake(type='EMIT')
    img.filepath_raw = os.path.join(OUT, "T_%s.png" % name); img.file_format = 'PNG'; img.save()
    tm = bpy.data.materials.new("M_" + name); tm.use_nodes = True; tn = tm.node_tree
    ti = tn.nodes.new("ShaderNodeTexImage"); ti.image = img; ti.interpolation = 'Closest'
    tn.links.new(ti.outputs["Color"], tn.nodes["Principled BSDF"].inputs["Base Color"])
    o.data.materials.clear(); o.data.materials.append(tm)
    bpy.ops.object.select_all(action='DESELECT'); o.select_set(True)
    bpy.ops.export_scene.fbx(filepath=os.path.join(OUT, "SM_%s.fbx" % name), use_selection=True, mesh_smooth_type='FACE')
    print("MODEL_OK", o.name, len(o.data.polygons), [round(v, 2) for v in o.dimensions])
    return o

def cone(base, tip, r, sides=6):
    return loft([base, tip], [r, 0.002], sides=sides, cap1=False)

def ring_bump(n, every, amp):
    return lambda i, k: 1.0 + (amp if i % every == 0 and 0 < i < n - 1 else 0.0)

# ---------- nohy (společné pro druhy, jiná barva a hrubost) ----------
def legs(kind, pal, spiky):
    for seg, L, r0, r1 in (("SegA", LA, 0.105, 0.085), ("SegB", LB, 0.085, 0.055), ("SegC", LC, 0.055, 0.0)):
        reset(); objs, ms = [], []
        mats = (paint_mat("L_" + kind, pal["leg"], pal["dark"], "Z", 9.0, aod=0.08), paint_mat("J_" + kind, pal["joint"], pal["dark"], "Z", 9.0, aod=0.08))
        n = 16
        xs = [L * i / (n - 1) for i in range(n)]
        if seg == "SegC":   # dráp: zužuje se do ostré zahnuté špičky
            pts = [(x, 0, -0.06 * (x / L) ** 2.5) for x in xs]
            rad = prof(n, lambda u: max(0.003, r0 * (1 - u) ** 0.8 * (1.12 if 0.05 < u < 0.15 else 1.0)))
        else:
            pts = [(x, 0, 0) for x in xs]
            rad = prof(n, lambda u: (r0 + (r1 - r0) * u) * (0.75 if u < 0.04 else 1.0) * (1.18 if 0.88 < u < 0.97 else 1.0))  # kloubní bulva na konci
        o = loft(pts, rad, sides=8, sx=0.8, sz=1.25, roll=math.pi / 8, bump=lambda i, k: 1.0 + (0.12 if i % 4 == 2 and k in (2, 3) else 0.0))   # hřbetní hrbolky
        objs.append(o); ms.append(mats[0])
        if seg != "SegC":
            j = loft([(L - 0.04, 0, 0), (L + 0.02, 0, 0)], [r1 * 1.05, r1 * 0.9], sides=8, sx=0.85, sz=1.2)   # tmavá kloubní blána
            objs.append(j); ms.append(mats[1])
            for s in range(spiky):   # bodliny na hřbetu článku
                x = L * (0.25 + 0.5 * s / max(1, spiky - 1)); rr = r0 + (r1 - r0) * x / L
                objs.append(cone((x, 0, rr * 1.1), (x + 0.07, 0, rr * 1.1 + 0.09), 0.018)); ms.append(mats[1])
        finish("%s_%s" % (kind, seg), objs, 256, ms)

# ---------- tělo ----------
def body(kind, pal, S, hipx, crown=False, big_eyes=False):
    """S = šířka (poloměr kyčlí / 0,3). Hruď v z ~ 1,0, kyčle kolem ní."""
    reset(); objs, ms = [], []
    mc = paint_mat("C_" + kind, pal["shell"], pal["dark"], "X", 5.0, 0.4)
    ma = paint_mat("A_" + kind, pal["abd"], pal["dark"], "X", 3.0, 0.5)
    mj = paint_mat("J_" + kind, pal["joint"], pal["dark"], "X", 8.0)
    mf = paint_mat("F_" + kind, pal["fang"], pal["dark"], "Z", 10.0)
    def add(o, m): objs.append(o); ms.append(m); return o
    cx = hipx
    # hruď: plochý ovál s hřbetním kýlem a rýhami k nohám
    add(loft(bezier((cx + 0.42 * S, 0, 1.0), (cx, 0, 1.12), (cx - 0.36 * S, 0, 1.0), 14), prof(14, lambda u: ell(u, 0.36 * S, 0.55)), 16, 1.05, 0.62,
             bump=lambda i, k: 1.0 + (0.08 if k in (3, 4, 5) else 0.0) - (0.05 if k % 4 == 0 else 0.0)), mc)
    add(loft(bezier((cx + 0.32 * S, 0, 1.17), (cx, 0, 1.25), (cx - 0.28 * S, 0, 1.15), 8), prof(8, lambda u: ell(u, 0.05 * S, 0.8)), 6, 0.6, 1.6), mc)   # kýl
    # hlava: zaoblený štít vpředu, mírně skloněný
    hx = cx + 0.5 * S
    add(loft(bezier((hx - 0.12 * S, 0, 1.05), (hx + 0.12 * S, 0, 1.12), (hx + 0.26 * S, 0, 0.98), 10), prof(10, lambda u: ell(u, 0.24 * S, 0.5)), 14, 1.0, 0.7), mc)
    # klepeta (chelicery): masivní, dolů, ostrý hák
    for s in (1, -1):
        add(loft(bezier((hx + 0.18 * S, 0.09 * S * s, 0.98), (hx + 0.34 * S, 0.12 * S * s, 0.78), (hx + 0.3 * S, 0.06 * S * s, 0.58), 9), prof(9, lambda u: 0.085 * S * (1 - 0.45 * u)), 8, 1.0, 1.1), mc)
        add(loft(bezier((hx + 0.3 * S, 0.06 * S * s, 0.6), (hx + 0.3 * S, 0.02 * S * s, 0.44), (hx + 0.2 * S, 0.0, 0.42), 7), prof(7, lambda u: 0.03 * S * (1 - u) + 0.003), 6), mf)
        # makadla: krátká článkovaná ručka
        add(loft(bezier((hx + 0.1 * S, 0.2 * S * s, 0.95), (hx + 0.42 * S, 0.3 * S * s, 0.98), (hx + 0.55 * S, 0.26 * S * s, 0.62), 10), prof(10, lambda u: 0.035 * S * (1.15 if i_in(u) else 1.0)), 6), mc)
    # zadeček: velké vejce s prstencovými pláty, hřbetní vzor a snovací bradavky
    ax0 = cx - 0.25 * S
    pts = bezier((ax0, 0, 1.02), (ax0 - 0.7 * S, 0, 1.08), (ax0 - 1.25 * S, 0, 1.32), 20)
    add(loft(pts, prof(20, lambda u: ell(u, 0.58 * S, 0.62) + 0.02), 18, 1.05, 0.88, bump=lambda i, k: 1.0 + (0.045 if i % 3 == 0 else 0.0)), ma)
    add(cone(pts[-2] + Vector((-0.05, 0, -0.04)), pts[-1] + Vector((-0.18 * S, 0, -0.1)), 0.06 * S), mj)
    for k in range(5):   # hřbetní bodce / hrbolky
        u = 0.25 + 0.13 * k; p = pts[int(u * 19)]; r = ell(u, 0.58 * S, 0.62) * 0.88
        add(cone(p + Vector((0, 0, r - 0.02)), p + Vector((-0.05, 0, r + (0.14 if crown else 0.07) * S)), 0.035 * S), mj)
    if kind == "Lantern":   # světluška: prohnutá stopka z hlavy dopředu a svítící baňka (jako ďas), visí před klepety
        add(loft(bezier((hx - 0.05 * S, 0, 1.2), (hx + 0.1 * S, 0, 2.3), (hx + 0.75 * S, 0, 1.75), 14), prof(14, lambda u: 0.04 * S * (1 - 0.6 * u) + 0.008), 6), mj)
        bpy.ops.mesh.primitive_uv_sphere_add(segments=12, ring_count=8, radius=0.13 * S, location=(hx + 0.78 * S, 0, 1.62))
        lb = bpy.context.object
        for poly in lb.data.polygons: poly.use_smooth = True
        add(lb, paint_mat("B_" + kind, (1.0, 0.85, 0.35), (1.0, 0.85, 0.35), glow=True))
    if crown:   # královna: korunka bodců na hlavě a hrudi
        for k in range(7):
            a = math.radians(-60 + 20 * k)
            b = Vector((hx - 0.05 * S, math.sin(a) * 0.18 * S, 1.12 + math.cos(a) * 0.05))
            add(cone(b, b + Vector((-0.12, math.sin(a) * 0.1, 0.32 + 0.1 * math.cos(a))) * S * 0.7, 0.04 * S), mj)
    # stopka mezi hrudí a zadečkem a kyčelní kroužky
    add(loft([(cx - 0.3 * S, 0, 1.0), (ax0 + 0.02, 0, 1.03)], [0.1 * S, 0.12 * S], 10), mj)
    hip_r = 0.3 * S
    for i, yaw in enumerate((38, 72, 108, 145)):
        for s in (1, -1):
            a = math.radians(yaw * s); p = Vector((cx + math.cos(a) * hip_r, math.sin(a) * hip_r, 1.0))
            add(loft([p - Vector((math.cos(a), math.sin(a), 0)) * 0.06, p + Vector((math.cos(a), math.sin(a), 0)) * 0.05], [0.11, 0.1], 8), mj)
    # oči: čelní pár velký, šest malých na štítu (Queen/Jumper mají oči v těle, Spider zvlášť jako SM_Spider_Eyes)
    eyes = [(0.06, 0.07, 1.1, 0.06), (-0.06, 0.07, 1.1, 0.06)] if True else []
    for (y, dx, z, r) in ((0.15, 0.0, 1.15, 0.035), (-0.15, 0.0, 1.15, 0.035), (0.1, -0.05, 1.2, 0.03), (-0.1, -0.05, 1.2, 0.03), (0.2, -0.1, 1.1, 0.025), (-0.2, -0.1, 1.1, 0.025)):
        eyes.append((y, dx, z, r))
    eyes = [(y * S, hx + 0.2 * S + dx * S, z, r * S * (1.6 if big_eyes else 1.0)) for (y, dx, z, r) in eyes]
    eo, em = [], paint_mat("E_" + kind, pal["eye"], pal["eye"], glow=True)
    for (y, x, z, r) in eyes:
        bpy.ops.mesh.primitive_uv_sphere_add(segments=10, ring_count=6, radius=r, location=(x, y, z)); e = bpy.context.object
        for poly in e.data.polygons: poly.use_smooth = True
        eo.append(e)
    if kind == "Spider":   # obyčejný: oči zvlášť (svítí silněji, EnemyUnit je připojí)
        b = finish("Spider_Body", objs, 512, ms)
        for e in eo: e.data.materials.append(em)
        bpy.ops.object.select_all(action='DESELECT')
        for e in eo: e.select_set(True)
        bpy.context.view_layer.objects.active = eo[0]; bpy.ops.object.join(); e = bpy.context.object; e.name = "SM_Spider_Eyes"
        bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
        img = bpy.data.images.new("T_Spider_Eyes", 16, 16); img.pixels[:] = [*pal["eye"], 1.0] * 256
        img.filepath_raw = os.path.join(OUT, "T_Spider_Eyes.png"); img.file_format = 'PNG'; img.save()
        bpy.ops.object.select_all(action='DESELECT'); e.select_set(True)
        bpy.ops.export_scene.fbx(filepath=os.path.join(OUT, "SM_Spider_Eyes.fbx"), use_selection=True, mesh_smooth_type='FACE')
        print("MODEL_OK SM_Spider_Eyes", len(e.data.polygons)); return b
    for e in eo: objs.append(e); ms.append(em)
    return finish(kind + "_Body", objs, 512, ms)

def i_in(u): return 0.3 < u < 0.38 or 0.65 < u < 0.72

PAL = {
    "Spider": dict(shell=(0.42, 0.45, 0.5), abd=(0.36, 0.4, 0.45), joint=(0.13, 0.13, 0.15), leg=(0.4, 0.43, 0.48), fang=(0.62, 0.58, 0.5), dark=(0.16, 0.18, 0.22), eye=(0.25, 1.0, 0.85)),
    "Queen": dict(shell=(0.48, 0.16, 0.08), abd=(0.55, 0.2, 0.09), joint=(0.16, 0.06, 0.04), leg=(0.5, 0.18, 0.08), fang=(0.7, 0.62, 0.45), dark=(0.22, 0.06, 0.03), eye=(1.0, 0.55, 0.15)),
    "Lantern": dict(shell=(0.95, 0.96, 0.92), abd=(1.0, 1.0, 0.95), joint=(0.45, 0.47, 0.45), leg=(0.92, 0.93, 0.88), fang=(0.35, 0.3, 0.25), dark=(0.6, 0.62, 0.6), eye=(1.0, 0.85, 0.35)),
    "Jumper": dict(shell=(0.62, 0.62, 0.55), abd=(0.66, 0.64, 0.56), joint=(0.2, 0.19, 0.17), leg=(0.58, 0.57, 0.5), fang=(0.3, 0.12, 0.1), dark=(0.3, 0.3, 0.27), eye=(0.25, 1.0, 0.85)),
}
for kind, S, hipx, crown, big, spiky in (("Spider", 1.0, 0.05, False, False, 2), ("Queen", 1.83, 0.15, True, False, 3), ("Jumper", 1.67, 0.3, False, True, 0), ("Lantern", 1.0, 0.05, False, False, 1)):
    if ONLY and kind not in ONLY.split(","): continue
    body(kind, PAL[kind], S, hipx, crown, big)
    legs(kind, PAL[kind], spiky)
