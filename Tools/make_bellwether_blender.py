# Blender: entita č. 02 – THE BELLWETHER („Něco, co slyšíš dřív, než to existuje.“) a nouzová páka základny.
#
# POPIS (podle referencí od Samuela: Beksiński, vyhublé chodící postavy, P.R.I.S.M.A)
#   Pocit: obraz Zdzisława Beksińského, který se postavil. Ne monstrum, které řve, ale věc, která tam prostě stojí
#     a nemá tam co dělat. Mrtvě bledá, suchá, rýhovaná jako stará kost nebo vyprahlá hlína. Žádná animace chůze:
#     mezi pohledy se jen objeví jinde a v jiné póze, jako figurína, se kterou někdo pohnul, když jsi nekoukal.
#   Silueta: extrémně vysoká (ve stoje asi 5,5 m, hráč jí sahá k pasu), vyhublá, s nepřirozeně dlouhýma rukama, které
#     visí až k zemi. Z dálky vypadá jako člověk. Zblízka má kolena ohnutá dozadu (jako ptačí nohy) a lokty dopředu.
#   Hlava: nemá obličej. Kde by měl být, je svislý ovál ze soustředných černých prstenců, které se propadají dovnitř
#     jako tunel, a uprostřed je díra do vesmíru (černá prázdnota, ve které se pomalu točí hvězdy). Kolem obličeje
#     svatozář z rozlámaných kostěných a černých třísek, jako rozbitá koruna nebo paprsky černého slunce.
#   Hruď: otevřená. Žebra se zezadu ohýbají dopředu, ale vpředu se nesetkají; mezi nimi je prázdno a v něm se
#     pohybuje pár malých světel jako noční obloha (stejné hvězdy jako v obličeji, točí je C++).
#   Kůže: bledě šedá, rýhovaná (prstence na končetinách jako Beksińského torza), na šlachách tmavé černé pruhy
#     (černý lesklý krunýř Snovačů: je to jejich pán). Ruce končí čtyřmi dlouhými prsty s černými drápy, nohy
#     se dole mění v dlouhé černé hroty, na kterých stojí jako na chůdách.
#   Záda a ramena: plášť z roztrhaných černých cárů (jako peří nebo spálené plátno), visí k zemi. Po páteři řada
#     kostěných trnů.
#   Barvy: kost, popel, černá. Jediné světlo jsou chladné hvězdy uvnitř (bílo-modré), ne jantar pavouků.
#
# PÓZY (každá je samostatný model, C++ mezi nimi přepíná při každém „přesunu“):
#   Stand – stojí vzpřímeně, hlava lehce nakloněná, ruce visí k zemi. Pozorovatel v dálce.
#   Crouch – přikrčená na zemi, jedna ruka opřená prsty o zem, druhá na koleni, hlava vystrčená dopředu.
#   Lean – nakloněná dopředu, hlava nízko a na stranu, jedna ruka natažená přímo k tobě. Lov a dotyk.
# NOUZOVÁ PÁKA (EMERGENCY POWER SWITCH) – velký panel na zdi haly: tmavá deska s oranžovo-černými pruhy, nahoře rudá
#   výstražná lampa, uprostřed páka s červenou rukojetí (SM_Lever_Handle zvlášť, otáčí ji C++ kolem osy Y v počátku).
#
# Modely (1 jednotka = 1 m, origin na zemi mezi chodidly, +X dopředu = směr pohledu):
#   SM_Bell_Stand, SM_Bell_Crouch, SM_Bell_Lean, SM_Bell_Stars (shluk hvězd, střed v počátku, poloměr 1),
#   SM_Lever_Panel, SM_Lever_Handle
# Sloty: Skin, Rag, Void, Star (nové materiály M_Bell*), Chitin, Bone, Prey (M_Nest*), Warn (M_BellWarn)
# Spuštění: blender -b --python make_bellwether_blender.py [-- náhledy_složka]  (nebo pip bpy; LUNAR_OUT = složka pro FBX)
import bpy, bmesh, math, os, sys, random
from mathutils import Vector, Matrix
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import blender_lib as L
from blender_lib import *

L.PREVIEW.update({"Skin": (0.56, 0.54, 0.5), "Rag": (0.025, 0.022, 0.022), "Void": (0.0, 0.0, 0.0), "Star": (0.8, 0.9, 1.0),
                  "Warn": (1.0, 0.05, 0.02)})
argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
SHOTS = argv[0] if argv else ""
R = random.Random(13)
V = lambda *a: Vector(a)

POSES = {
    "Stand": dict(pelvis=V(0, 0, 2.95), chest=V(0.22, 0, 3.9), neck=V(0.42, 0, 4.42), head=V(0.62, 0, 4.62), look=V(1, 0, -0.3), roll=-14,
                  arms=[(V(0.25, 0.4, 4.22), V(0.18, 0.62, 3.0), V(0.32, 0.66, 1.72), V(0.5, 0.7, 0.32)),
                        (V(0.25, -0.4, 4.22), V(0.2, -0.6, 2.95), V(0.36, -0.66, 1.66), V(0.48, -0.72, 0.28))],
                  legs=[(V(0, 0.2, 2.9), V(0.42, 0.26, 2.05), V(-0.32, 0.3, 1.05), V(0.08, 0.34, 0.0)),
                        (V(0, -0.2, 2.9), V(0.4, -0.27, 2.0), V(-0.34, -0.3, 1.0), V(0.1, -0.36, 0.0))]),
    "Crouch": dict(pelvis=V(-0.25, 0, 1.55), chest=V(0.42, 0, 2.2), neck=V(0.8, 0, 2.5), head=V(1.05, 0, 2.5), look=V(1, 0, -0.35), roll=10,
                   arms=[(V(0.45, 0.38, 2.45), V(0.42, 0.75, 1.7), V(0.95, 0.6, 1.35), V(1.45, 0.55, 0.45)),
                         (V(0.45, -0.38, 2.45), V(0.7, -0.75, 2.75), V(1.35, -0.7, 0.75), V(1.85, -0.75, 0.0))],
                   legs=[(V(-0.25, 0.22, 1.5), V(0.55, 0.42, 2.15), V(0.15, 0.5, 0.95), V(0.5, 0.55, 0.0)),
                         (V(-0.25, -0.22, 1.5), V(0.25, -0.45, 0.55), V(-0.75, -0.42, 1.0), V(-1.0, -0.42, 0.0))]),
    "Lean": dict(pelvis=V(-0.35, 0, 3.0), chest=V(0.45, 0, 3.75), neck=V(1.05, 0, 3.95), head=V(1.42, 0, 3.75), look=V(1, 0.12, -0.55), roll=24,
                 arms=[(V(0.5, 0.4, 3.95), V(0.62, 0.66, 2.75), V(0.8, 0.7, 1.45), V(0.95, 0.72, 0.3)),
                       (V(0.5, -0.4, 3.95), V(1.15, -0.72, 3.35), V(1.95, -0.6, 3.05), V(2.8, -0.5, 2.85))],
                 legs=[(V(-0.35, 0.2, 2.95), V(0.1, 0.32, 2.1), V(-0.62, 0.36, 1.05), V(-0.2, 0.42, 0.0)),
                       (V(-0.35, -0.2, 2.95), V(0.05, -0.34, 2.05), V(-0.66, -0.38, 1.0), V(-0.3, -0.45, 0.0))]),
}


def bez(a, b, c, n):
    """Kvadratická křivka a → b přes kontrolní bod c."""
    return [a * (1 - t) ** 2 + c * 2 * t * (1 - t) + b * t * t for t in (i / n for i in range(n + 1))]


def ribbed(pts, r0, r1, slot="Skin", ribs=0.0, k=9.0, sides=10, bulge=0.0, period=0.1):
    """Kůže s rýhami po délce (prstence jako Beksińského torza) a svalem (bulge = ztluštění uprostřed).
    Body se převzorkují podle délky, ať jsou rýhy stejně husté na krátkém i dlouhém článku."""
    pts = [Vector(q) for q in pts]
    acc = [0.0]
    for a, b in zip(pts, pts[1:]): acc.append(acc[-1] + (b - a).length)
    tot = acc[-1]; n = max(8, int(tot / (period / 3)))
    out, rad = [], []
    for i in range(n + 1):
        d = tot * i / n; j = max(0, min(len(pts) - 2, next((q for q in range(len(acc) - 1) if acc[q + 1] >= d), len(pts) - 2)))
        t = (d - acc[j]) / max(1e-6, acc[j + 1] - acc[j]); out.append(pts[j].lerp(pts[j + 1], t))
        u = i / n
        rad.append((r0 + (r1 - r0) * u) * (1 + bulge * math.sin(math.pi * u) ** 1.5) * (1 + ribs * (abs(math.sin(math.pi * d / period)) - 0.5)))
    o = tube(out, rad, slot, sides, True, True)
    return lumpy(o, (r0 + r1) * 0.05, 14.0, sum(out[0]) * 3.1, 0)


def sinew(a, b, r, off, slot="Chitin"):
    """Tmavá šlacha podél končetiny (mírně odsazená do boku)."""
    a, b = Vector(a), Vector(b); x, y = frame(b - a)
    o = x * off[0] + y * off[1]
    tube(curve(a + o, b + o, o * 0.6, 6), [r * 0.6] + [r] * 5 + [r * 0.5], slot, 5, True, True)


def limb(chain, rads, end_slot, ribs=0.06, taper=True):
    """Řetěz kloubů: kůže s rýhami, šlachy, kostěné klouby; poslední článek přechází v černý hrot."""
    for i, (a, b) in enumerate(zip(chain, chain[1:])):
        last = taper and i == len(chain) - 2
        n = 14
        pts = [a.lerp(b, t / n) for t in range(n + 1)]
        if last:
            m = 8
            ribbed(pts[:m + 1], rads[i], rads[i + 1] * 1.4, "Skin", ribs * 2.0, period=0.07)
            tube(pts[m:], [rads[i + 1] * 1.4 * (1 - t / (n - m)) ** 0.9 if t < n - m else 0 for t in range(n - m + 1)], end_slot, 7, True, True)
        else:
            ribbed(pts, rads[i], rads[i + 1], "Skin", ribs * 2.0, bulge=0.45 if i == 0 else 0.2, period=0.09)
            sinew(a, b, rads[i] * 0.32, (rads[i] * 0.9, rads[i] * 0.35))
            sinew(a, b, rads[i] * 0.2, (-rads[i] * 0.7, -rads[i] * 0.6))
        if i > 0:                                                          # kloub: hrbolatá kost vystupující z kůže, ne kulička
            x, y = frame(b - a)
            blob(a, (rads[i] * 1.12, rads[i] * 1.12, rads[i] * 1.12), "Skin", 2, rads[i] * 0.18, i * 3.1)
            blob(a + x * rads[i] * 0.55, (rads[i] * 0.55, rads[i] * 0.4, rads[i] * 0.75), "Bone", 1, rads[i] * 0.1, i * 1.7)


def hand(wrist, tip, side):
    """Čtyři dlouhé prsty s černými drápy, vějířovitě rozložené ke špičce."""
    d = (tip - wrist); L_ = d.length; d.normalize(); x, y = frame(d)
    palm = wrist + d * 0.18 * L_
    blob(wrist.lerp(palm, 0.5), (0.07, 0.07, 0.07), "Skin", 1)
    for k in range(4):
        a = (k - 1.5) * 0.32
        spread = (x * math.cos(a + side * 0.4) + y * math.sin(a + side * 0.4)) * 0.35
        f_tip = palm + (d + spread * 0.5).normalized() * (L_ * (0.78 - 0.08 * abs(k - 1.5)))
        mid = palm.lerp(f_tip, 0.45) - d * 0.0 + spread * 0.15 + Vector((0, 0, 0.06))
        pts = bez(palm + spread * 0.08, f_tip, mid, 10)
        tube(pts[:7], [0.026 * (1 - 0.3 * t / 6) * (1.0 + 0.15 * math.sin(t * 2.2)) for t in range(7)], "Skin", 6, True, True)
        tube(pts[6:], [0.02 * (1 - t / 4) if t < 4 else 0 for t in range(5)], "Chitin", 6, True, True)


def rag_strip(top, length, width, drift, seed):
    """Cár černé látky / peří: visí od top dolů, zužuje se do roztřepené špičky."""
    rr = random.Random(seed)
    bm = bmesh.new(); prev = None; n = 7
    d = drift.normalized() if drift.length > 1e-6 else Vector((1, 0, 0))
    side = Vector((0, 0, 1)).cross(d).normalized() if abs(d.z) < 0.9 else Vector((0, 1, 0))
    for i in range(n + 1):
        t = i / n
        c = top + Vector((0, 0, -length * t)) + drift * (t * t) + side * rr.uniform(-0.04, 0.04) * t
        w = width * (1 - t) ** 0.7 * rr.uniform(0.7, 1.1) + 0.004
        row = [bm.verts.new(c - side * w + d * rr.uniform(-0.02, 0.02)), bm.verts.new(c + side * w + d * rr.uniform(-0.02, 0.02))]
        if prev: bm.faces.new((prev[0], prev[1], row[1], row[0]))
        prev = row
    return own(mesh_obj(bm), "Rag", True)


def head_frame(p):
    f = p["look"].normalized(); up0 = Vector((0, 0, 1))
    side = up0.cross(f).normalized(); up = f.cross(side).normalized()
    rot = Matrix.Rotation(math.radians(p["roll"]), 3, f)
    return f, rot @ side, rot @ up


def build(name, p):
    pel, chest, neck, head = p["pelvis"], p["chest"], p["neck"], p["head"]
    # --- páteř, pánev, žebra kolem otevřené hrudi ---
    spine = bez(pel, neck, chest + (chest - (pel + neck) * 0.5) * 0.6, 16)
    ribbed(spine, 0.12, 0.075, "Skin", 0.1, 2.6, 9)
    blob(pel + Vector((0, 0, -0.05)), (0.24, 0.3, 0.16), "Bone", 2, 0.03, 2.0)
    fw = (neck - pel); fw = Vector((fw.x, fw.y, 0)).normalized() if Vector((fw.x, fw.y, 0)).length > 0.05 else Vector((1, 0, 0))
    up_s = (neck - pel).normalized(); side_s = up_s.cross(fw).normalized(); fw_s = side_s.cross(up_s).normalized()
    for i, sp in enumerate(spine[2:-2]):                                   # trny po páteři (vzadu)
        if i % 2 == 0: spike(sp - fw_s * 0.08, -fw_s + up_s * 0.6, 0.12 + 0.1 * math.sin(math.pi * i / 12), 0.025, up_s * 0.3, "Bone", 5, 4)
    cavity = spine[11] + fw_s * 0.07
    blob(cavity, (0.12, 0.15, 0.22), "Void", 2)
    belly = bez(pel + up_s * 0.1, spine[8], (pel + spine[8]) * 0.5 - fw_s * 0.05, 8)   # vpadlé břicho a bedra
    ribbed(belly, 0.17, 0.12, "Skin", 0.1, bulge=-0.35, period=0.06)
    ribbed([p["arms"][0][0], spine[14] - fw_s * 0.04 + up_s * 0.03, p["arms"][1][0]], 0.07, 0.07, "Skin", 0.05, bulge=0.6, period=0.08)  # ramena                              # prázdno uvnitř hrudi (hvězdy dodá C++)
    for k in range(7):                                                     # žebra: zezadu kolem boků dopředu, vpředu mezera
        sp = spine[7 + k]; w = 0.26 * math.sin(math.pi * (k + 1.2) / 8.4) + 0.06
        for s in (1, -1):
            back = sp - fw_s * 0.06
            mid = sp + side_s * s * w * 1.25 + fw_s * 0.02 - up_s * 0.05
            front = sp + side_s * s * (0.09 + 0.03 * k / 6) + fw_s * (w * 1.1 + 0.05) - up_s * 0.16
            tube(bez(back, front, mid, 8), [0.026, 0.03, 0.03, 0.028, 0.026, 0.024, 0.02, 0.016, 0.0], "Bone", 6, True, True)
    for s in (1, -1):                                                      # lopatky a klíční kosti
        blob(spine[13] - fw_s * 0.08 + side_s * s * 0.22, (0.06, 0.18, 0.2), "Bone", 1, 0.02, 4 + s)
        tube(bez(spine[14] + fw_s * 0.05, p["arms"][0 if s == 1 else 1][0], spine[14] + side_s * s * 0.2 + fw_s * 0.1, 6), 0.035, "Bone", 6, True, True)
    # --- hlava: zátylek, tunel prstenců místo obličeje, prázdnota, svatozář z třísek ---
    f, sx, up = head_frame(p)
    tube(bez(neck, head - f * 0.3, (neck + head) * 0.5 - f * 0.1, 6), [0.06, 0.055, 0.05, 0.055, 0.06, 0.07, 0.08], "Skin", 8, True, True)
    skull = blob(head - f * 0.28, (1, 1, 1), "Skin", 2, 0.0)              # zátylek: mesh kolem počátku objektu, natočit a protáhnout
    skull.data.transform(Matrix((sx * 0.25, up * 0.33, f * 0.2)).transposed().to_4x4()); lumpy(skull, 0.02, 9.0, 5.0, 0)
    face = head + f * 0.04
    for i in range(6):                                                     # soustředné prstence propadající se dovnitř
        rr = 0.3 * (1 - i * 0.15); c = face - f * i * 0.017
        tube([c + sx * math.cos(a) * rr * 0.82 + up * math.sin(a) * rr for a in (2 * math.pi * k / 28 for k in range(29))], 0.017 - i * 0.0012, "Chitin", 6, False, True)
    disc = blob(face - f * 0.11, (1, 1, 1), "Void", 3)                     # dno tunelu: černá prázdnota (hvězdy před ní dodá C++)
    disc.data.transform(Matrix((sx * 0.2, up * 0.25, f * 0.03)).transposed().to_4x4())
    rim = tube([face + f * 0.01 + sx * math.cos(a) * 0.31 + up * math.sin(a) * 0.38 for a in (2 * math.pi * k / 40 for k in range(41))],
               [0.03 + 0.012 * math.sin(k * 1.9) for k in range(41)], "Skin", 7, False, True)
    lumpy(rim, 0.01, 22.0, 3.3, 0)
    for k in range(64):                                                    # svatozář: hustá koruna rozlámaných třísek (dvě vrstvy)
        a = 2 * math.pi * k / 64 + R.uniform(-0.06, 0.06)
        layer = k % 2
        dirv = (sx * math.cos(a) * 0.95 + up * math.sin(a)) + (sx * R.uniform(-0.15, 0.15) + up * R.uniform(-0.15, 0.15))
        dirv.normalize()
        r0 = 0.36 + R.uniform(0, 0.06); ln = R.uniform(0.18, 0.75) * (1.3 if math.sin(a) > 0.1 else 0.7) * (0.75 if layer else 1.0)
        base = face - f * (0.05 + 0.05 * layer) + dirv * r0; tipp = base + (dirv + f * R.uniform(-0.1, 0.3)).normalized() * ln
        slot = "Bone" if R.random() < 0.6 else "Chitin"
        w = R.uniform(0.012, 0.03); th = w * 0.35
        def slat(a_, b_, w0, w1):                                          # plochá tříska (obdélníkový průřez)
            d = (b_ - a_).normalized(); x = d.cross(f).normalized(); z = d.cross(x)
            bm = bmesh.new(); rings = []
            for c, ww in ((a_, w0), (b_, w1)):
                rings.append([bm.verts.new(c + x * ww * sx_ + z * th * sz_) for sx_, sz_ in ((1, 1), (-1, 1), (-1, -1), (1, -1))])
            for q in range(4): bm.faces.new((rings[0][q], rings[0][(q + 1) % 4], rings[1][(q + 1) % 4], rings[1][q]))
            bm.faces.new(list(reversed(rings[0]))); bm.faces.new(rings[1])
            bmesh.ops.recalc_face_normals(bm, faces=bm.faces); own(mesh_obj(bm), slot)
        if R.random() < 0.35:                                              # zlomená tříska: dva kusy s ohybem
            mid = base.lerp(tipp, R.uniform(0.35, 0.7)); kink = (sx * R.uniform(-1, 1) + up * R.uniform(-1, 1) + f * R.uniform(0, 1)) * 0.06
            slat(base, mid, w, w * 0.9); slat(mid, tipp + kink, w * 0.9, w * R.uniform(0.0, 0.5))
        else:
            slat(base, tipp, w, w * R.uniform(0.0, 0.6))
    # --- ruce (loket ohnutý dopředu), dlaně s dlouhými prsty ---
    for side, (sh, el, wr, tip) in zip((1, -1), p["arms"]):
        limb([sh, el, wr], [0.075, 0.055, 0.042], "Skin", 0.07, False)
        blob(sh, (0.1, 0.1, 0.1), "Bone", 1, 0.02, 7 + side)
        hand(wr, tip, side)
    # --- nohy: stehno, dozadu ohnuté „koleno“, dlouhá holeň do černého hrotu ---
    for hip, kn, heel, toe in p["legs"]:
        limb([hip, kn, heel, toe], [0.11, 0.075, 0.06, 0.035], "Chitin", 0.08)
        for k in range(3):                                                 # pár kostěných ostnů na patě (jako ostruhy)
            spike(heel + Vector((0, 0, -0.03 * k)), (heel - kn).normalized() + Vector((0, 0, 0.3)), 0.12 - 0.03 * k, 0.018, (0, 0, 0.1), "Bone", 4, 3)
    # --- plášť z černých cárů na ramenou a zádech ---
    shoulders = [p["arms"][0][0], p["arms"][1][0]]
    for k in range(34):
        t = k / 33
        top = shoulders[0].lerp(shoulders[1], t) - fw_s * (0.14 + 0.12 * math.sin(math.pi * t)) + up_s * 0.04
        top += Vector((R.uniform(-0.05, 0.05), R.uniform(-0.05, 0.05), R.uniform(-0.08, 0.04)))
        ln = R.uniform(0.9, 2.2) * (0.7 + 0.5 * math.sin(math.pi * t)) * min(1.0, (top.z - 0.15) / 2.6)
        rag_strip(top, max(0.3, ln), R.uniform(0.05, 0.11), -fw_s * R.uniform(0.1, 0.4) + side_s * (t - 0.5) * 0.6, k * 7 + 3)
    for k in range(8):                                                     # pár cárů visí i z pasu a z loktů
        src = [pel - fw_s * 0.2 + side_s * R.uniform(-0.25, 0.25), p["arms"][k % 2][1]][k % 3 == 0]
        rag_strip(src, R.uniform(0.4, 1.0) * min(1.0, src.z / 2.0 + 0.2), R.uniform(0.03, 0.07), -fw_s * 0.2, 100 + k)
    o = save(name)
    sock = lambda v: tuple(round(c * 100, 1) for c in v)
    print("BELL_SOCKETS", name, "chest", sock(cavity), "face", sock(face - f * 0.05), "look", tuple(round(c, 3) for c in f))
    return o


def save(name):
    export(name)
    o = bpy.data.objects[name]
    L.P.clear()
    return o


def stars():
    for k in range(70):
        d = Vector((R.gauss(0, 1), R.gauss(0, 1), R.gauss(0, 1))).normalized() * (R.random() ** 0.5)
        s = 0.025 + 0.06 * R.random() ** 4
        blob(d, (s, s, s), "Star", 1)
    return save("SM_Bell_Stars")


def lever():
    """Nouzová páka: deska na zeď (zadní strana v rovině X=0, panel míří do +X), rukojeť zvlášť."""
    bpy.ops.mesh.primitive_cube_add(size=1, location=(0.04, 0, 1.45)); o = bpy.context.object; o.scale = (0.08, 0.9, 1.3)
    bpy.ops.object.transform_apply(scale=True); own(o, "Chitin")
    for k in range(9):                                                     # oranžovo-černé výstražné pruhy kolem okraje
        for zc in (0.86, 2.04):
            bpy.ops.mesh.primitive_cube_add(size=1, location=(0.085, -0.4 + k * 0.1, zc), rotation=(0.7, 0, 0))
            c = bpy.context.object; c.scale = (0.01, 0.05, 0.13); bpy.ops.object.transform_apply(scale=True, rotation=True)
            own(c, "Prey" if k % 2 == 0 else "Chitin")
    for y in (-0.45, 0.45):
        bpy.ops.mesh.primitive_cube_add(size=1, location=(0.09, y, 1.45)); c = bpy.context.object; c.scale = (0.03, 0.04, 1.3)
        bpy.ops.object.transform_apply(scale=True); own(c, "Prey")
    bpy.ops.mesh.primitive_cube_add(size=1, location=(0.12, 0, 1.25)); c = bpy.context.object; c.scale = (0.08, 0.28, 0.5)
    bpy.ops.object.transform_apply(scale=True); own(c, "Bone")                    # vodítko páky
    cyl((0.1, 0, 2.2), 0.09, 0.12, "Warn", 12, (0, math.pi / 2, 0))               # výstražná lampa
    cyl((0.06, 0, 2.2), 0.12, 0.06, "Chitin", 12, (0, math.pi / 2, 0))
    save("SM_Lever_Panel")
                                                                           # rukojeť: osa otáčení = počátek, nahoře = zapnuto
    tube([(0, 0, 0), (0.05, 0, 0.25), (0.09, 0, 0.45)], 0.03, "Bone", 8)
    cyl((0.09, 0, 0.48), 0.05, 0.36, "Warn", 10, (math.pi / 2, 0, 0))
    cyl((0, 0, 0), 0.07, 0.2, "Chitin", 10, (math.pi / 2, 0, 0))
    save("SM_Lever_Handle")


reset()                                                                    # modely zůstávají ve scéně (export spojí jen nové díly)
for nm, pz in POSES.items(): build("SM_Bell_" + nm, pz)
stars()
lever()

if SHOTS:
    os.makedirs(SHOTS, exist_ok=True)
    COL = {"Skin": ((0.5, 0.48, 0.44), 0, 0.85), "Rag": ((0.02, 0.018, 0.018), 0, 0.95), "Void": ((0, 0, 0), 0, 1.0), "Star": ((0.75, 0.88, 1.0), 25, 0.3),
           "Chitin": ((0.03, 0.026, 0.035), 0, 0.25), "Bone": ((0.55, 0.5, 0.4), 0, 0.7), "Prey": ((1.0, 0.38, 0.04), 0, 0.6), "Warn": ((1.0, 0.05, 0.02), 8, 0.4)}
    for o in list(bpy.data.objects): o.hide_render = True
    for m in bpy.data.materials:
        key = next((x for x in COL if x in m.name), "Skin"); c, e, r = COL[key]
        m.use_nodes = True; b = m.node_tree.nodes["Principled BSDF"]
        b.inputs["Base Color"].default_value = c + (1,); b.inputs["Roughness"].default_value = r
        if e: b.inputs["Emission Color"].default_value = c + (1,); b.inputs["Emission Strength"].default_value = e
    sc = bpy.context.scene
    sc.render.engine = 'CYCLES'; sc.cycles.samples = 32; sc.view_settings.view_transform = 'Standard'
    w = bpy.data.worlds.new("w"); sc.world = w; w.use_nodes = True; w.node_tree.nodes["Background"].inputs[0].default_value = (0.32, 0.07, 0.03, 1)
    for nm, en, rot in (("s", 2.2, (0.9, 0.2, 0.7)), ("f", 0.6, (1.2, 0, 3.0))):
        l = bpy.data.lights.new(nm, "SUN"); l.energy = en; lo = bpy.data.objects.new(nm, l); sc.collection.objects.link(lo); lo.rotation_euler = rot
    bpy.ops.mesh.primitive_plane_add(size=80); g = bpy.context.object
    gm = bpy.data.materials.new("g"); gm.use_nodes = True; gm.node_tree.nodes["Principled BSDF"].inputs[0].default_value = (0.25, 0.22, 0.2, 1); g.data.materials.append(gm)
    cam = bpy.data.objects.new("c", bpy.data.cameras.new("c")); sc.collection.objects.link(cam); sc.camera = cam; cam.data.lens = 35
    st = bpy.data.objects["SM_Bell_Stars"]
    def show(name, at):
        o = bpy.data.objects[name]; o.hide_render = False; o.location = at
        return o
    def shoot(name, target, dist, elev, yaw, res=(900, 1100)):
        sc.render.resolution_x, sc.render.resolution_y = res
        t = Vector(target); e, y = math.radians(elev), math.radians(yaw)
        cam.location = t + Vector((math.cos(e) * math.cos(y), math.cos(e) * math.sin(y), math.sin(e))) * dist
        cam.rotation_euler = (t - cam.location).to_track_quat('-Z', 'Y').to_euler()
        sc.render.filepath = os.path.join(SHOTS, name + ".png"); bpy.ops.render.render(write_still=True); print("SHOT_OK", name)
    for i, nm in enumerate(POSES):
        show("SM_Bell_" + nm, (i * 12, 0, 0))
    shoot("bell_stand", (0, 0, 2.8), 9.5, 8, 25)
    shoot("bell_face", (0.2, 0, 4.85), 2.2, 2, 8, (900, 900))
    shoot("bell_crouch", (12.5, 0, 1.4), 6.5, 10, 35)
    shoot("bell_lean", (24.8, 0, 2.6), 7.5, 6, 20)
    show("SM_Lever_Panel", (40, 0, 0)); h = show("SM_Lever_Handle", (40.12, 0, 1.25))
    shoot("lever", (40, 0, 1.5), 3.2, 8, 20, (900, 900))
