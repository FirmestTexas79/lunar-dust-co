# Blender: zbraně THE LAST SWEEP. Firma Lunar Dust Co. nemá zbraně, takže všechno jsou přestavěné úklidové a servisní nástroje:
# bílý plast, oranžové značení, ošoupaný kov, izolepa. V noci na Měsíci s nimi bojuješ proti něčemu, na co nebyly stavěné.
#
# PÁČIDLO (zbraň na blízko, vždy u sebe, nejde vyměnit) – asi 62 cm. Šestiboká ocelová tyč, zrezivělá a otlučená, na jednom
#   konci zahnutý drápák s rozštěpem (na vytrhávání panelů), na druhém plochý sekáč. Držadlo omotané oranžovou izolepou,
#   přes ni pár závitů ostnatého drátu a na provázku visí kovová visačka inventáře „LDC-07“.
# SIGNÁLKA (první pistole, leží na stole s hologramem) – asi 24 cm. Nouzová signální pistole ze záchranné sady základny:
#   tlustá krátká hlaveň s velkým ústím, bílý plastový rám s oranžovým pruhem, černá rýhovaná rukojeť, sklopný kohout.
#   Na boku malá skleněná patrona, ve které místo světlice studeně svítí hvězdný prach (to, co z ní vyletí, je Bellwetherovo).
# NÝTOVAČKA NV-2 (pozdější automatická zbraň) – asi 64 cm. Průmyslová pneumatická nýtovačka na opravy plášťů: hranaté bílé tělo,
#   bubnový zásobník nýtů dole, vzadu hadice zatočená do tlakové lahve, přední vodicí lišty s oranžovými výstražnými pruhy,
#   kovová ústí, druhá rukojeť vpředu. Na lahvi štítek a svítící tlakoměr.
#
# Modely (1 jednotka = 1 m; počátek v místě úchopu pravé ruky, +X = směr hlavně/úderu, +Z nahoru):
#   SM_Wpn_Crowbar, SM_Wpn_Pistol, SM_Wpn_Rifle. Sloty: GunWhite, GunMetal, GunRust, Prey (oranž), Chitin (černá), Star (hvězdy), Glow
# Spuštění: blender -b --python make_weapons_blender.py [-- náhledy_složka]  (nebo pip bpy; LUNAR_OUT = složka pro FBX)
import bpy, bmesh, math, os, sys, random
from mathutils import Vector, Matrix
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import blender_lib as L
from blender_lib import *

L.PREVIEW.update({"GunWhite": (0.82, 0.82, 0.8), "GunMetal": (0.16, 0.16, 0.17), "GunRust": (0.3, 0.13, 0.07), "Star": (0.8, 0.9, 1.0)})
argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
SHOTS = argv[0] if argv else ""
R = random.Random(5)


def box(c, size, slot, rot=(0, 0, 0), bevel=0.0):
    bpy.ops.mesh.primitive_cube_add(size=1, location=c, rotation=rot)
    o = bpy.context.object; o.scale = size
    bpy.ops.object.transform_apply(location=False, rotation=True, scale=True)
    if bevel:
        m = o.modifiers.new("B", 'BEVEL'); m.width = bevel; m.segments = 2
        bpy.context.view_layer.objects.active = o; bpy.ops.object.modifier_apply(modifier="B")
    return own(o, slot)


def cylx(c, r, length, slot, verts=12, axis="x"):
    rot = {"x": (0, math.pi / 2, 0), "y": (math.pi / 2, 0, 0), "z": (0, 0, 0)}[axis]
    return cyl(c, r, length, slot, verts, rot)


def save(name):
    export(name)
    L.P.clear()


def crowbar():
    # tyč: šestiboká, lehce prohnutá, zrezivělá s otlučenými místy (malé hrbolky)
    pts = [Vector((x, 0, 0.01 * math.sin(math.pi * (x + 0.14) / 0.56))) for x in [i * 0.028 - 0.14 for i in range(21)]]
    bar = tube(pts, 0.015, "GunRust", 6, True)
    lumpy(bar, 0.0015, 120.0, 3.0, 0)
    # drápák: zahnutý hák na konci (+X), rozštěp ze dvou zubů
    end = pts[-1]
    for s in (-1, 1):
        hook = [end + Vector((0.03 * math.sin(t * 2.6), s * 0.004, 0.04 * (1 - math.cos(t * 2.6)))) for t in (i / 8 for i in range(9))]
        tube(hook, [0.014 * (1 - 0.6 * i / 8) for i in range(9)], "GunMetal", 6, True)
    # sekáč na druhém konci: zploštělý a zkosený
    box(pts[0] - Vector((0.03, 0, 0)), (0.06, 0.036, 0.012), "GunMetal", (0, 0.2, 0))
    # držadlo: oranžová izolepa (několik návinů), ostnatý drát přes ni
    for k in range(9):
        x = -0.06 + k * 0.016
        cylx((x, 0, 0.01 * math.sin(math.pi * (x + 0.14) / 0.56)), 0.019, 0.015, "Prey", 10)
    wire = []
    for i in range(80):
        t = i / 79; x = -0.07 + 0.2 * t
        wire.append(Vector((x, math.cos(t * 40) * 0.021, 0.01 * math.sin(math.pi * (x + 0.14) / 0.56) + math.sin(t * 40) * 0.021)))
    tube(wire, 0.0012, "GunMetal", 4, False)
    for i in range(0, 80, 9):
        p = wire[i]; d = (p - Vector((p.x, 0, p.z))).normalized()
        spike(p, d + Vector((0.3, 0, 0.3)), 0.012, 0.0015, (0, 0, 0), "GunMetal", 4, 2)
    # visačka na provázku
    tube([Vector((-0.08, 0, -0.012)), Vector((-0.085, 0.005, -0.05))], 0.0008, "Chitin", 4, False)
    box((-0.085, 0.005, -0.065), (0.028, 0.002, 0.018), "GunMetal", (0, 0, 0.3))
    save("SM_Wpn_Crowbar")


def pistol():
    # rám: bílý plast se zaoblenými hranami, oranžový pruh, černá rýhovaná rukojeť dolů a lehce dozadu
    box((0.055, 0, 0.035), (0.13, 0.034, 0.05), "GunWhite", bevel=0.006)
    box((0.055, 0.0175, 0.035), (0.12, 0.001, 0.012), "Prey")
    box((0.055, -0.0175, 0.035), (0.12, 0.001, 0.012), "Prey")
    grip = box((-0.005, 0, -0.035), (0.034, 0.03, 0.095), "Chitin", rot=(0, -0.28, 0), bevel=0.005)
    # lučík a spoušť
    tube([Vector((0.0, 0, 0.008)), Vector((0.02, 0, -0.025)), Vector((0.05, 0, -0.022)), Vector((0.055, 0, 0.008))], 0.0035, "GunMetal", 6, False)
    box((0.03, 0, -0.005), (0.006, 0.006, 0.02), "Prey", rot=(0, 0.3, 0))
    # tlustá krátká hlaveň s velkým ústím, kovový lem
    cylx((0.14, 0, 0.042), 0.021, 0.09, "GunWhite", 16)
    cylx((0.19, 0, 0.042), 0.024, 0.014, "GunMetal", 16)
    cylx((0.196, 0, 0.042), 0.015, 0.004, "Chitin", 16)
    # kohout a pant
    box((-0.012, 0, 0.068), (0.012, 0.01, 0.02), "GunMetal", rot=(0, -0.5, 0))
    cylx((0.09, 0, 0.018), 0.006, 0.04, "GunMetal", 10, "y")
    # skleněná patrona na boku se studeným hvězdným prachem
    cylx((0.06, 0.024, 0.04), 0.008, 0.05, "GunMetal", 10)
    for k in range(7):
        blob((0.04 + k * 0.007, 0.031, 0.04 + R.uniform(-0.004, 0.004)), (0.0022,) * 3, "Star", 1)
    save("SM_Wpn_Pistol")


def rifle():
    # hranaté bílé tělo, kovová horní lišta, oranžové výstražné pruhy na předních vodítkách
    box((0.12, 0, 0.05), (0.3, 0.05, 0.075), "GunWhite", bevel=0.008)
    box((0.12, 0, 0.092), (0.28, 0.02, 0.01), "GunMetal")
    for s in (-1, 1):
        box((0.33, s * 0.018, 0.045), (0.16, 0.008, 0.016), "GunMetal")
        for k in range(4):
            box((0.28 + k * 0.03, s * 0.0225, 0.045), (0.012, 0.002, 0.017), "Prey" if k % 2 == 0 else "Chitin")
    cylx((0.38, 0, 0.06), 0.012, 0.1, "GunMetal", 12)
    cylx((0.43, 0, 0.06), 0.017, 0.012, "Chitin", 12)
    # rukojeti: zadní (úchop) a přední
    box((0.0, 0, -0.02), (0.036, 0.032, 0.1), "Chitin", rot=(0, -0.25, 0), bevel=0.005)
    box((0.2, 0, -0.01), (0.03, 0.03, 0.075), "Chitin", rot=(0, 0.1, 0), bevel=0.005)
    tube([Vector((0.0, 0, 0.012)), Vector((0.03, 0, -0.025)), Vector((0.06, 0, 0.012))], 0.0035, "GunMetal", 6, False)
    # bubnový zásobník nýtů pod tělem
    cylx((0.12, 0, -0.01), 0.04, 0.035, "GunMetal", 18, "y")
    cylx((0.12, 0, -0.01), 0.032, 0.037, "Prey", 18, "y")
    for k in range(10):
        a = 2 * math.pi * k / 10
        cylx((0.12 + math.cos(a) * 0.026, 0.02, -0.01 + math.sin(a) * 0.026), 0.003, 0.004, "GunWhite", 6, "y")
    # tlaková lahev vzadu pod pažbou, hadice ve smyčce, svítící tlakoměr
    cylx((-0.12, 0, 0.0), 0.028, 0.16, "GunWhite", 16)
    cylx((-0.2, 0, 0.0), 0.022, 0.012, "Prey", 16)
    hose = [Vector((-0.06 + 0.1 * t, -0.03, -0.035 * math.sin(math.pi * t) + 0.01)) for t in (i / 20 for i in range(21))]
    hose[0] = Vector((-0.05, -0.02, 0.0)); hose[-1] = Vector((0.03, -0.02, 0.03))
    tube(hose, 0.006, "Chitin", 6, False, True)
    cylx((-0.08, 0.03, 0.02), 0.012, 0.008, "GunMetal", 14, "y")
    blob((-0.08, 0.035, 0.02), (0.008, 0.002, 0.008), "Glow", 1)
    save("SM_Wpn_Rifle")


reset()
crowbar(); pistol(); rifle()

if SHOTS:
    os.makedirs(SHOTS, exist_ok=True)
    COL = {"GunWhite": ((0.8, 0.8, 0.78), 0, 0.45), "GunMetal": ((0.15, 0.15, 0.16), 0, 0.35), "GunRust": ((0.28, 0.12, 0.06), 0, 0.9),
           "Prey": ((1.0, 0.38, 0.04), 0, 0.6), "Chitin": ((0.03, 0.026, 0.035), 0, 0.3), "Star": ((0.75, 0.88, 1.0), 30, 0.3), "Glow": ((1.0, 0.6, 0.12), 8, 0.5)}
    for m in bpy.data.materials:
        key = next((x for x in COL if x in m.name), "GunWhite"); c, e, r = COL[key]
        m.use_nodes = True; b = m.node_tree.nodes["Principled BSDF"]
        b.inputs["Base Color"].default_value = c + (1,); b.inputs["Roughness"].default_value = r
        if e: b.inputs["Emission Color"].default_value = c + (1,); b.inputs["Emission Strength"].default_value = e
    sc = bpy.context.scene
    sc.render.engine = 'CYCLES'; sc.cycles.samples = 32; sc.view_settings.view_transform = 'Standard'
    w = bpy.data.worlds.new("w"); sc.world = w; w.use_nodes = True; w.node_tree.nodes["Background"].inputs[0].default_value = (0.05, 0.05, 0.065, 1)
    for nm, en, rot in (("s", 3.0, (0.9, 0.2, 0.7)), ("f", 0.8, (1.2, 0, 3.0))):
        l = bpy.data.lights.new(nm, "SUN"); l.energy = en; lo = bpy.data.objects.new(nm, l); sc.collection.objects.link(lo); lo.rotation_euler = rot
    cam = bpy.data.objects.new("c", bpy.data.cameras.new("c")); sc.collection.objects.link(cam); sc.camera = cam; cam.data.lens = 50
    for o in bpy.data.objects: o.hide_render = o.type == 'MESH'
    for i, nm in enumerate(("SM_Wpn_Crowbar", "SM_Wpn_Pistol", "SM_Wpn_Rifle")):
        o = bpy.data.objects[nm]; o.hide_render = False
        c = o.matrix_world @ (sum((Vector(v) for v in o.bound_box), Vector()) / 8); size = max(o.dimensions)
        for tag, res, dist in (("", (900, 600), 1.6), ("_icon", (192, 192), 1.25)):
            sc.render.resolution_x, sc.render.resolution_y = res
            cam.location = c + Vector((0.25, -1.0, 0.35)).normalized() * size * dist * 1.4
            cam.rotation_euler = (c - cam.location).to_track_quat('-Z', 'Y').to_euler()
            sc.render.filepath = os.path.join(SHOTS, nm + tag + ".png"); bpy.ops.render.render(write_still=True); print("SHOT_OK", nm + tag)
        o.hide_render = True
