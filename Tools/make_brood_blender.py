# Blender: pavoučí potomstvo frakce Snovačů – královna a skákač. Styl hnízd (lesklý černý krunýř, kost, jantarové světélkování,
# žluté svítící oči), stejná stavba jako noční pavouk: tělo zvlášť a tři sdílené články nohy (podél +X, počátek v kloubu,
# délky 1,3 / 1,5 / 0,75 jednotky), které C++ skládá a ohýbá (2kloubové IK, bez kostry). Ve hře je mění jen měřítko.
#
# KRÁLOVNA SNOVAČŮ (Matka zámotků) – ve hře asi 4,5 m vysoká a 11 m napříč nohama, žije v Královnině trůnu.
#   Silueta: nízko nesená obrněná hruď a za ní obrovský zadeček zdvižený dozadu jako úl. Těžká, pomalá, majestátní.
#   Zadeček: sedm překrývajících se krunýřových plátů s kostěnými lemy; ve spárách mezi nimi prosvítá jantarové jádro
#     (pruhy jako vosa, pulzují jako Úl). Po hřbetě řada zahnutých kostěných trnů, na bocích vaky s vejci opředené vlákny,
#     vzadu tři masité snovací bradavky, ze kterých se táhnou vlákna k zemi.
#   Hruď: krunýřový štít s kostěným okrajem, nahoře srostlá kostěná koruna se svítícím kamenem (jako SM_Nest_Crown).
#   Hlava: bledá kostěná hrouda jako lebka, posetá osmnácti svítícími očima různých velikostí v tmavých jamkách,
#     nad nimi krunýřové obočí s trny. Pod ní rozevřená tlama: věnec kostěných zubů, tmavě rudé maso, jazyk a chapadla
#     (připomínka obyčejných pavouků). Po stranách tlamy dva obří zahnuté kly z kosti, které se stáčejí k sobě.
#   Makadla: dvě zdvižené článkované paže s hákovitými drápy, natažené před tlamu.
#   Nohy: dlouhé kostnaté články z krunýře, v kloubech kostěné límce ježaté trny, po hřbetě článků řada trnů,
#     na konci hákovitý kostěný dráp.
#
# SKÁKAČ – malý (ve hře asi 55 cm napříč) a rychlý pavouk, který cupitá, třese se a skáče hráči na hledí.
#   Silueta: velká hranatá hlavohruď s plochým "obličejem", krátké silné nohy, oválný zadeček. Roztomile hnusný.
#   Obličej: dvě obrovské přední oči (svítí jantarově, uprostřed černá zornička), menší oči po stranách a na temeni,
#     nad očima chlupaté obočí, pod nimi bledý "knír" a chlupatá bílá makadla, krátké tlusté kly.
#   Tělo: chlupaté (chomáče krátkých bledých i tmavých chlupů), na zadečku jantarové krokve (šipky) a bledý pás vepředu.
#   Nohy: tlusté, pruhované (krunýř a kost se střídají), ježaté chlupy.
#
# Modely (1 jednotka = 1 m modelu, origin na zemi pod hrudí, +X dopředu; sloty jako u hnízd + Eye = M_SpiderEye):
#   SM_Queen_Body, SM_Queen_SegA/B/C, SM_Jumper_Body, SM_Jumper_SegA/B/C
# Spuštění: blender -b --python make_brood_blender.py [-- náhledy_složka]  (nebo pip bpy; LUNAR_OUT = složka pro FBX)
import bpy, bmesh, math, os, sys
from mathutils import Vector, noise
from mathutils.bvhtree import BVHTree
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from blender_lib import *

argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
SHOTS = argv[0] if argv else ""
LA, LB, LC = 1.3, 1.5, 0.75


def ell_tube(pts, rx, rz, slot, sides=14, smooth=True, cap=True):
    """Trubka s eliptickým průřezem (rx do boku, rz nahoru) podél vodorovné křivky pts."""
    pts = [Vector(p) for p in pts]
    bm = bmesh.new(); rings = []
    for i, p in enumerate(pts):
        d = (pts[min(i + 1, len(pts) - 1)] - pts[max(i - 1, 0)]).normalized()
        side = d.cross(Vector((0, 0, 1))).normalized(); up = side.cross(d).normalized()
        rings.append([bm.verts.new(p + side * math.cos(a) * rx[i] + up * math.sin(a) * rz[i]) for a in (2 * math.pi * k / sides for k in range(sides))])
    for a, b in zip(rings, rings[1:]):
        for k in range(sides): bm.faces.new((a[k], a[(k + 1) % sides], b[(k + 1) % sides], b[k]))
    if cap:
        bm.faces.new(list(reversed(rings[0]))); bm.faces.new(rings[-1])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)                     # normály ven (Unreal kreslí jen přední stranu)
    return own(mesh_obj(bm), slot, smooth)


def ring(center, axis, rx, rz, r, slot, n=16, sides=5):
    """Prstenec (lem) kolem osy axis v bodě center."""
    c, d = Vector(center), Vector(axis).normalized()
    side = d.cross(Vector((0, 0, 1))).normalized(); up = side.cross(d).normalized()
    pts = [c + side * math.cos(a) * rx + up * math.sin(a) * rz for a in (2 * math.pi * k / n for k in range(n + 1))]
    return tube(pts, r, slot, sides, False, True)


def eyes_on(target, eyes, socket=True, pupil=False, lens=False):
    """Oči na povrchu target: [(směr od středu (az°, elev°), poloměr)]. Paprsek zvenku na střed najde povrch, oko se trochu zapustí."""
    dg = bpy.context.evaluated_depsgraph_get()
    tree = BVHTree.FromObject(target, dg)
    c = target.location + Vector(target.get("center", (0, 0, 0)))
    for (az, el), r in eyes:
        a, e = math.radians(az), math.radians(el)
        d = Vector((math.cos(e) * math.cos(a), math.cos(e) * math.sin(a), math.sin(e)))
        hit = tree.ray_cast(c + d * 5.0 - target.location, -d)
        if hit[0] is None: print("EYE_MISS", az, el); continue
        p, n = hit[0] + target.location, hit[1]
        if lens:                                                         # skákavec: černá lesklá čočka, svítící kroužek a odlesk
            blob(p - n * r * 0.25, (r, r, r), "Chitin", 3)
            ring(p + n * r * 0.42, n, r * 0.9, r * 0.9, r * 0.07, "Eye", 20, 5)
            x, y = frame(n)
            blob(p + n * r * 0.72 + (x + y) * r * 0.32, (r * 0.13, r * 0.13, r * 0.13), "Eye", 1)
            ring(p + n * r * 0.1, n, r * 1.05, r * 1.05, r * 0.16, "Chitin", 16, 5)
            continue
        blob(p - n * r * 0.25, (r, r, r), "Eye", 2)
        if socket: ring(p + n * r * 0.1, n, r * 1.08, r * 1.08, r * 0.22, "Chitin", 12, 5)
        if pupil: blob(p + n * r * 0.68, (r * 0.42, r * 0.42, r * 0.42), "Chitin", 2)


def seg_mesh(length, rads, slot="Chitin", bands=None, collar=None, top_spikes=0, claw=False, hair=0, sides=7):
    """Článek nohy podél +X od počátku: rads = [(podíl délky, poloměr)]. bands = střídání slotů po pásech (skákač),
    collar = kostěný límec s trny na konci (královna), top_spikes = trny po hřbetě, claw = hákovitý dráp, hair = chlupy."""
    pts = [Vector((f * length, 0, 0)) for f, _ in rads]; rr = [r for _, r in rads]
    if bands:
        n = len(bands)
        for k, s in enumerate(bands):
            x0, x1 = length * k / n, length * (k + 1) / n
            sub = [(f, r) for f, r in rads if x0 / length - 1e-6 <= f <= x1 / length + 1e-6]
            def rad_at(x):
                for (fa, ra), (fb, rb) in zip(rads, rads[1:]):
                    if fa * length <= x <= fb * length: return ra + (rb - ra) * (x - fa * length) / max(1e-6, (fb - fa) * length)
                return rads[-1][1]
            xs = [x0] + [f * length for f, _ in sub if x0 < f * length < x1] + [x1]
            tube([Vector((x, 0, 0)) for x in xs], [max(rad_at(x), 0.004) for x in xs], s, sides, True, True)
    else:
        tube(pts, rr, slot, sides, True, True)
    if collar:
        cr = collar
        ring((length * 0.93, 0, 0), (1, 0, 0), cr, cr, cr * 0.32, "Bone", 14, 6)
        for k in range(7):
            a = 2 * math.pi * k / 7 + 0.3
            d = Vector((-0.35, math.cos(a), math.sin(a)))
            spike((length * 0.93, math.cos(a) * cr, math.sin(a) * cr), d, cr * 1.5, cr * 0.28, (-0.4, 0, 0), "Bone", 5, 4)
    for k in range(top_spikes):
        x = length * (0.2 + 0.6 * k / max(1, top_spikes - 1))
        r = max(rr) * 0.9
        spike((x, 0, r * 0.85), (-0.5, 0, 1), r * 1.6, r * 0.3, (-0.6, 0, 0), "Bone", 5, 4)
    if claw:
        spike((length, 0, 0), (1, 0, -0.2), length * 0.32, max(rr) * 0.45, (0, 0, -0.7), "Bone", 6, 6)
    for k in range(hair):
        f = 0.08 + 0.84 * k / max(1, hair - 1)
        a = k * 2.39996
        r = 0
        for (fa, ra), (fb, rb) in zip(rads, rads[1:]):
            if fa <= f <= fb: r = ra + (rb - ra) * (f - fa) / max(1e-6, fb - fa)
        d = Vector((0.45, math.cos(a), math.sin(a) + 0.25)).normalized()
        spike((f * length, math.cos(a) * r * 0.9, math.sin(a) * r * 0.9), d, r * 1.4, r * 0.14, (0.3, 0, 0), "Bone" if k % 3 else "Chitin", 3, 2)


def save(name):
    export(name)
    o = bpy.data.objects[name]
    P.clear()
    return o


# ======================= KRÁLOVNA =======================
reset()
# --- zadeček: plátovaný, jantarové jádro prosvítá spárami ---
A0, A1 = Vector((-0.42, 0, 1.22)), Vector((-3.05, 0, 1.78))
def ab_pt(u): return A0.lerp(A1, u) + Vector((0, 0, 0.18 * math.sin(math.pi * u)))
def ab_r(u): return math.sin(math.pi * (0.06 + 0.9 * u)) ** 0.62
WX, WZ = 1.08, 0.98
core_u = [i / 20 for i in range(21)]
ell_tube([ab_pt(u) for u in core_u], [WX * 0.93 * ab_r(u) + 0.02 for u in core_u], [WZ * 0.93 * ab_r(u) + 0.02 for u in core_u], "Chitin", 14)  # tmavé jádro
N = 7
for i in range(1, N):                                                     # jantarové světlo ve spárách mezi pláty
    us = i / N
    ring(ab_pt(us), ab_pt(us + 0.01) - ab_pt(us - 0.01), WX * ab_r(us) * 0.95, WZ * ab_r(us) * 0.95, 0.045, "Glow", 22, 5)
for i in range(N):
    u0, u1 = i / N + 0.008, (i + 1) / N - 0.006
    us = [u0 + (u1 - u0) * t for t in (0, 0.2, 0.55, 0.85, 1.0)]
    k = [0.95, 0.99, 1.02, 1.04, 1.03]                                    # vpředu zasunutý pod předchozí plát, vzadu přečnívá
    o = ell_tube([ab_pt(u) for u in us], [WX * ab_r(u) * f for u, f in zip(us, k)], [WZ * ab_r(u) * f for u, f in zip(us, k)], "Chitin", 18, True, i == N - 1)
    lumpy(o, 0.035, 2.2, 3.1 + i, 1)
    ue = u1 - 0.004                                                       # kostěný lem zadní hrany plátu
    ring(ab_pt(ue), ab_pt(ue + 0.01) - ab_pt(ue - 0.01), WX * ab_r(ue) * 1.05, WZ * ab_r(ue) * 1.05, 0.03, "Bone", 22, 5)
    if 0 < i < N - 1:                                                     # trny po hřbetě, zahnuté dozadu
        top = ab_pt((u0 + u1) / 2) + Vector((0, 0, WZ * ab_r((u0 + u1) / 2) * 1.02))
        spike(top, (-0.35, 0, 1), 0.42 + 0.12 * (i % 2), 0.075, (-0.55, 0, 0), "Bone", 6, 6)
        for s in (1, -1):
            sd = ab_pt((u0 + u1) / 2) + Vector((0, s * WX * ab_r((u0 + u1) / 2) * 0.72, WZ * ab_r((u0 + u1) / 2) * 0.72))
            spike(sd, (-0.3, s * 0.6, 0.8), 0.22, 0.045, (-0.4, 0, 0), "Bone", 5, 4)
# vaky s vejci na bocích, opředené
for s in (1, -1):
    for j, (u, dz, r) in enumerate(((0.52, -0.25, 0.2), (0.64, -0.05, 0.17), (0.72, -0.35, 0.15))):
        p = ab_pt(u) + Vector((0, s * WX * ab_r(u) * 0.98, dz))
        blob(p, (r, r * 0.9, r * 1.15), "Egg", 2, 0.02, 4.0 + j)
        for q in range(3):
            a = q * 2.1 + j
            strand(p + Vector((0.2 * math.cos(a), s * 0.05, r * math.sin(a))), p + Vector((-0.25 * math.cos(a), s * 0.12, -r * math.sin(a) * 0.8)), 0.1, 0.009)
# snovací bradavky a vlákna k zemi
rear = ab_pt(1.0)
for j, (dy, dz) in enumerate(((0, 0), (0.13, 0.08), (-0.13, 0.08))):
    b = rear + Vector((0.12, dy, dz - 0.12))
    spike(b, (-1, dy * 2, -0.35), 0.32, 0.09, (0, 0, -0.2), "Flesh", 7, 4)
    tip = b + Vector((-0.34, dy * 0.7, -0.2))
    strand(tip, Vector((tip.x - 0.9 - 0.4 * j, dy * 3.0, 0.02)), 0.08, 0.012)
# stopka (pedicel)
tube([(-0.25, 0, 1.12), (-0.5, 0, 1.2)], [0.26, 0.3], "Flesh", 10, True, True)

# --- hlavohruď: štít s kostěným okrajem, srostlá koruna ---
ct = blob((0.18, 0, 1.13), (0.88, 0.66, 0.36), "Chitin", 2, 0.04, 2.0)
pts = [Vector((0.18 + 0.87 * math.cos(a), 0.65 * math.sin(a), 1.04)) for a in (2 * math.pi * k / 24 for k in range(25))]
tube(pts, 0.05, "Bone", 5, False, True)
blob((0.2, 0, 0.92), (0.62, 0.5, 0.18), "Flesh", 1)                       # spodek (sternum)
for k in range(7):                                                         # koruna: kostěné trny dozadu, uprostřed svítící kámen
    a = math.radians(-60 + 20 * k)
    base = Vector((0.35 + 0.18 * math.cos(a), 0.36 * math.sin(a), 1.42))
    spike(base, (-0.2 + 0.3 * math.cos(a), 0.45 * math.sin(a), 1), 0.5 + 0.22 * (k % 2 == 1) + 0.25 * (k == 3), 0.07, (-0.6, 0, 0.1), "Bone", 6, 6)
blob((0.62, 0, 1.47), (0.11, 0.09, 0.13), "Glow", 2)
ring((0.62, 0, 1.47), (0.6, 0, 0.8), 0.13, 0.15, 0.03, "Bone", 12, 5)

# --- hlava: bledá kostěná hrouda s očima ---
head = blob((1.05, 0, 1.27), (0.52, 0.5, 0.5), "Bone", 3, 0.045, 7.0)
eyes_on(head, [((0, 38), 0.085), ((-22, 34), 0.07), ((22, 34), 0.07), ((-42, 26), 0.06), ((42, 26), 0.06),
               ((-12, 16), 0.1), ((12, 16), 0.1), ((-32, 10), 0.075), ((32, 10), 0.075), ((-55, 12), 0.05), ((55, 12), 0.05),
               ((0, 56), 0.05), ((-18, 54), 0.045), ((18, 54), 0.045), ((-24, -4), 0.055), ((24, -4), 0.055),
               ((-62, 34), 0.04), ((62, 34), 0.04)])
tube([(0.9, -0.5, 1.48), (1.25, -0.32, 1.72), (1.42, 0, 1.76), (1.25, 0.32, 1.72), (0.9, 0.5, 1.48)], [0.05, 0.08, 0.07, 0.08, 0.05], "Chitin", 6, True, True)
for s in (1, -1):
    spike((1.2, s * 0.36, 1.72), (0.1, s * 0.5, 1), 0.3, 0.05, (-0.3, 0, 0), "Chitin", 5, 4)
# tlama: maso, věnec zubů, jazyk, chapadla
M = Vector((1.38, 0, 0.92))
blob(M, (0.16, 0.3, 0.22), "Flesh", 2)
for k in range(14):
    a = 2 * math.pi * k / 14
    p = M + Vector((0.1, math.cos(a) * 0.3, math.sin(a) * 0.22))
    spike(p, (0.35, -math.cos(a), -math.sin(a)), 0.12 + 0.05 * (k % 2), 0.028, (0.1, 0, 0), "Bone", 4, 3)
tube([M + Vector((0.08, 0, -0.05)), M + Vector((0.3, 0.02, -0.25)), M + Vector((0.36, -0.04, -0.55)), M + Vector((0.3, 0.02, -0.75))], [0.07, 0.06, 0.04, 0.0], "Flesh", 7, True, True)
for j, (y, l, ph) in enumerate(((-0.2, 0.55, 0.0), (-0.1, 0.7, 1.3), (0.1, 0.68, 0.7), (0.2, 0.5, 2.6), (0.0, 0.45, 1.9))):
    tube([M + Vector((0.05 + 0.08 * t + 0.05 * math.sin(ph + 6 * t), y * (1 + 0.5 * t), -0.12 - l * t)) for t in (i / 7 for i in range(8))],
         [0.03 * (1 - t) + 0.006 for t in (i / 7 for i in range(8))], "Flesh", 5, True, True)
# obří kly
for s in (1, -1):
    spike((1.3, s * 0.33, 1.02), (0.7, s * 0.55, -0.45), 0.85, 0.1, (0.05, -s * 0.75, -0.25), "Bone", 8, 8)
# makadla s drápy
for s in (1, -1):
    pts = [Vector((0.95, s * 0.42, 0.98)), Vector((1.4, s * 0.72, 1.28)), Vector((1.85, s * 0.7, 0.95)), Vector((2.1, s * 0.55, 0.45))]
    seg_limb(curve(pts[0], pts[3], Vector((0, s * 0.15, 0.55)), 9), 0.085, 0.05, 3, "Chitin", True)
    for q in (-1, 1):
        spike(pts[3], (0.5, q * 0.4, -1), 0.3, 0.04, (0.3, -s * 0.2, 0.4), "Bone", 5, 5)
save("SM_Queen_Body")

# --- nohy královny ---
seg_mesh(LA, [(0, 0.1), (0.05, 0.15), (0.3, 0.17), (0.7, 0.13), (0.95, 0.11), (1.0, 0.09)], collar=0.13, top_spikes=3); save("SM_Queen_SegA")
seg_mesh(LB, [(0, 0.08), (0.05, 0.12), (0.3, 0.12), (0.8, 0.085), (1.0, 0.07)], collar=0.095, top_spikes=4); save("SM_Queen_SegB")
seg_mesh(LC, [(0, 0.06), (0.1, 0.08), (0.5, 0.06), (0.9, 0.03), (1.0, 0.02)], top_spikes=2, claw=True); save("SM_Queen_SegC")


# ======================= SKÁKAČ =======================
ceph = blob((0.32, 0, 1.28), (0.95, 0.8, 0.62), "Chitin", 3, 0.03, 11.0)
ceph["center"] = (0.35, 0, 0.1)
face = blob((1.05, 0, 1.22), (0.32, 0.72, 0.6), "Chitin", 2, 0.02, 12.0)  # plochý obličej
face["center"] = (-0.3, 0, 0.05)
eyes_on(face, [((-24, 6), 0.3), ((24, 6), 0.3)], lens=True)
eyes_on(face, [((-58, 18), 0.13), ((58, 18), 0.13), ((-8, -22), 0.07), ((8, -22), 0.07)], socket=True)
eyes_on(ceph, [((-75, 38), 0.11), ((75, 38), 0.11), ((-110, 40), 0.08), ((110, 40), 0.08)], socket=True)
# chlupy: obočí nad velkýma očima, bledý knír, chomáče po hlavohrudi
for s in (1, -1):
    for k in range(9):
        a = math.radians(-70 + 140 * k / 8)
        b = Vector((1.18, s * 0.33, 1.38)) + Vector((0.02, math.sin(a) * 0.36, math.cos(a) * 0.36))
        spike(b, (0.6, math.sin(a) * 0.5, 0.8), 0.17, 0.03, (0.1, 0, 0.2), "Bone" if k % 2 else "Chitin", 3, 2)
for k in range(16):
    y = -0.5 + k / 15.0
    spike((1.33, y, 0.88 + 0.06 * abs(y)), (0.7, y * 0.5, -0.7), 0.22, 0.03, (0.1, 0, -0.1), "Bone", 3, 2)
for k in range(46):
    a = k * 2.39996; e = math.radians(10 + 70 * ((k * 0.618) % 1.0))
    d = Vector((math.cos(e) * math.cos(a) * 0.95, math.cos(e) * math.sin(a) * 0.8, math.sin(e) * 0.62))
    if d.x > 0.62: continue
    p = Vector((0.32, 0, 1.28)) + d
    spike(p, d + Vector((-0.4, 0, 0.3)), 0.16 + 0.05 * (k % 3), 0.028, (-0.2, 0, 0), "Bone" if k % 3 == 0 else "Chitin", 3, 2)
# kly a chlupatá makadla
for s in (1, -1):
    spike((1.25, s * 0.17, 0.95), (0.4, s * 0.1, -1), 0.38, 0.11, (0.15, -s * 0.1, 0), "Chitin", 6, 5)
    seg_limb([Vector((1.15, s * 0.42, 0.95)), Vector((1.5, s * 0.5, 0.95)), Vector((1.62, s * 0.45, 0.62)), Vector((1.68, s * 0.42, 0.42))], 0.1, 0.11, 2, "Bone", True)
    blob((1.7, s * 0.42, 0.42), (0.14, 0.13, 0.12), "Bone", 1, 0.03, 2.0 + s)
# zadeček: krokve, bledý pás, chlupy
abd = blob((-1.0, 0, 1.3), (1.05, 0.78, 0.66), "Chitin", 3, 0.035, 21.0)
ring((-0.2, 0, 1.33), (1, 0, -0.1), 0.6, 0.55, 0.07, "Bone", 18, 6)
for k in range(4):                                                         # jantarové krokve (šipky) po hřbetě
    x = -0.55 - 0.32 * k; w = 0.5 - 0.08 * k
    pts = [Vector((x - 0.22, -w, 0)), Vector((x, 0, 0)), Vector((x - 0.22, w, 0))]
    surf = []
    for p in [pts[0].lerp(pts[1], t / 4) for t in range(4)] + [pts[1].lerp(pts[2], t / 4) for t in range(5)]:
        dx, dy = (p.x + 1.0) / 1.05, p.y / 0.78
        z = 1.3 + 0.66 * math.sqrt(max(0.0, 1 - dx * dx - dy * dy)) + 0.015
        surf.append(Vector((p.x, p.y, z)))
    tube(surf, 0.045, "Glow", 5, True, True)
for s in (1, -1):
    for k in range(3):
        blob((-0.7 - 0.45 * k, s * 0.5, 1.75 - 0.05 * k), (0.07, 0.07, 0.04), "Glow", 1)
for k in range(60):
    a = k * 2.39996; e = math.radians(-20 + 100 * ((k * 0.618) % 1.0))
    d = Vector((math.cos(e) * math.cos(a) * 1.05, math.cos(e) * math.sin(a) * 0.78, math.sin(e) * 0.66))
    if d.x > 0.85: continue
    spike(Vector((-1.0, 0, 1.3)) + d, d + Vector((-0.5, 0, 0.2)), 0.15 + 0.05 * (k % 3), 0.026, (-0.15, 0, 0), "Bone" if k % 4 == 0 else "Chitin", 3, 2)
spike((-2.0, 0, 1.25), (-1, 0, -0.3), 0.2, 0.08, (0, 0, -0.1), "Flesh", 6, 3)  # snovací bradavka
tube([(-0.05, 0, 1.2), (-0.25, 0, 1.25)], [0.3, 0.33], "Chitin", 10, True, True)
save("SM_Jumper_Body")

BAND = ["Chitin", "Bone", "Chitin", "Bone", "Chitin"]
seg_mesh(LA, [(0, 0.09), (0.08, 0.13), (0.4, 0.14), (0.9, 0.11), (1.0, 0.1)], bands=BAND, hair=16); save("SM_Jumper_SegA")
seg_mesh(LB, [(0, 0.085), (0.1, 0.115), (0.5, 0.11), (0.9, 0.085), (1.0, 0.075)], bands=BAND, hair=16); save("SM_Jumper_SegB")
seg_mesh(LC, [(0, 0.07), (0.15, 0.08), (0.6, 0.06), (0.95, 0.03), (1.0, 0.02)], bands=["Bone", "Chitin", "Chitin"], hair=8, claw=True); save("SM_Jumper_SegC")


# ======================= náhledy =======================
KINDS = {  # stejné jako LunarSpiders v EnemyUnit.cpp: střed kyčlí, poloměr kruhu kyčlí, výška, úhly a dosahy nohou
    "Queen": dict(hc=(0.15, 0, 1.0), hr=0.55, yaw=(38, 72, 108, 145), reach=(2.6, 2.35, 2.3, 2.55)),
    "Jumper": dict(hc=(0.3, 0, 0.95), hr=0.5, yaw=(32, 70, 112, 150), reach=(1.95, 1.8, 1.8, 2.0)),
}
if SHOTS:
    os.makedirs(SHOTS, exist_ok=True)
    COL = {"Chitin": ((0.05, 0.045, 0.06), 0, 0.3), "Bone": ((0.62, 0.57, 0.47), 0, 0.7), "Web": ((0.85, 0.85, 0.88), 0.15, 0.9),
           "Glow": ((1.0, 0.6, 0.12), 6, 0.5), "Flesh": ((0.25, 0.03, 0.04), 0, 0.35), "Egg": ((0.75, 0.55, 0.18), 1.5, 0.2),
           "Eye": ((1.0, 0.75, 0.2), 9, 0.3)}
    def pose(kind, at):
        k = KINDS[kind]; ANK = math.radians(-60)
        body = bpy.data.objects["SM_%s_Body" % kind].copy(); bpy.context.collection.objects.link(body); body.location = at; body.hide_render = False
        segs = [bpy.data.objects["SM_%s_Seg%s" % (kind, s)] for s in "ABC"]
        for side in (1, -1):
            for yaw_d, reach in zip(k["yaw"], k["reach"]):
                yaw = math.radians(yaw_d * side)
                hip = bpy.data.objects.new("hip", None); bpy.context.collection.objects.link(hip); hip.parent = body
                hip.location = Vector(k["hc"]) + Vector((math.cos(yaw), math.sin(yaw), 0)) * k["hr"]; hip.rotation_euler = (0, 0, yaw)
                hz = k["hc"][2]
                ar, az = reach - LC * math.cos(ANK), -LC * math.sin(ANK) - hz
                d = min(math.hypot(ar, az), LA + LB - 1e-3)
                th_a = math.atan2(az, ar) + math.acos((LA * LA + d * d - LB * LB) / (2 * LA * d))
                kr, kz = LA * math.cos(th_a), LA * math.sin(th_a); th_b = math.atan2(az - kz, ar - kr)
                par = hip
                for src, loc, ang in ((segs[0], (0, 0, 0), th_a), (segs[1], (LA, 0, 0), th_b - th_a), (segs[2], (LB, 0, 0), ANK - th_b)):
                    o = bpy.data.objects.new("seg", src.data); bpy.context.collection.objects.link(o)
                    o.parent = par; o.location = loc; o.rotation_euler = (0, -ang, 0); par = o
    for o in list(bpy.data.objects): o.hide_render = True
    for m in bpy.data.materials:
        key = next((x for x in COL if x in m.name), "Chitin"); c, e, r = COL[key]
        m.use_nodes = True; b = m.node_tree.nodes["Principled BSDF"]
        b.inputs["Base Color"].default_value = c + (1,); b.inputs["Roughness"].default_value = r
        if e: b.inputs["Emission Color"].default_value = c + (1,); b.inputs["Emission Strength"].default_value = e
    sc = bpy.context.scene
    sc.render.engine = 'CYCLES'; sc.cycles.samples = 32; sc.view_settings.view_transform = 'Standard'
    w = bpy.data.worlds.new("w"); sc.world = w; w.use_nodes = True; w.node_tree.nodes["Background"].inputs[0].default_value = (0.03, 0.03, 0.045, 1)
    for nm, en, rot in (("s", 2.4, (0.9, 0.2, 0.7)), ("f", 0.5, (1.2, 0, 3.0))):
        l = bpy.data.lights.new(nm, "SUN"); l.energy = en; lo = bpy.data.objects.new(nm, l); sc.collection.objects.link(lo); lo.rotation_euler = rot
    bpy.ops.mesh.primitive_plane_add(size=80); g = bpy.context.object
    gm = bpy.data.materials.new("g"); gm.use_nodes = True; gm.node_tree.nodes["Principled BSDF"].inputs[0].default_value = (0.2, 0.19, 0.18, 1); g.data.materials.append(gm)
    cam = bpy.data.objects.new("c", bpy.data.cameras.new("c")); sc.collection.objects.link(cam); sc.camera = cam; cam.data.lens = 35
    def shoot(name, target, dist, elev, yaw, res=(1200, 800)):
        sc.render.resolution_x, sc.render.resolution_y = res
        t = Vector(target); e, y = math.radians(elev), math.radians(yaw)
        cam.location = t + Vector((math.cos(e) * math.cos(y), math.cos(e) * math.sin(y), math.sin(e))) * dist
        cam.rotation_euler = (t - cam.location).to_track_quat('-Z', 'Y').to_euler()
        sc.render.filepath = os.path.join(SHOTS, name + ".png"); bpy.ops.render.render(write_still=True); print("SHOT_OK", name)
    which = os.environ.get("ONLY", "QJ")
    if "Q" in which:
        pose("Queen", (0, 0, 0))
        shoot("queen_front", (0.0, 0, 1.3), 9.0, 14, 30)
        shoot("queen_side", (-0.8, 0, 1.4), 10.5, 18, 100)
        shoot("queen_face", (1.2, 0, 1.25), 3.6, 10, 12)
        shoot("queen_back", (-1.2, 0, 1.5), 10.0, 30, 215)
    if "J" in which:
        pose("Jumper", (30, 0, 0))
        shoot("jumper_front", (30.5, 0, 1.1), 6.5, 15, 25)
        shoot("jumper_face", (31.1, 0, 1.2), 3.4, 6, 4)
        shoot("jumper_top", (29.8, 0, 1.0), 8.0, 50, 140)
