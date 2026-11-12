# Blender: posádka ve stylu Puppet Combo (PS1) - SM_Crew_Petr/Mirek/Lenka/Tomas (paleta M_Palette), ozvěny a kapitola DEN 1.
#   Hlava = zaoblená krabice: kvádr se zkosenými hranami (bevel 3 segmenty, „obloukové“ rohy), vyhlazené stínování,
#   takže čelo plynule přechází do boků hlavy; spodek hlavy se zužuje do čelisti. Tělo nízkopolygonové, ploché stínování.
# Metry, origin na zemi mezi chodidly, obličej k +X. LUNAR_PREVIEW=<png> vyrenderuje náhled všech čtyř vedle sebe.
import os, math
_src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "make_models_v3_blender.py"), encoding="utf-8").read().split("Y90 =")[0]
exec(compile(_src, "v3_helpers", "exec"))

def rbox(loc, size, col, bev=0.3, seg=3, taper=1.0, smooth=True):
    """Zaoblená krabice: bevel relativně k nejmenšímu rozměru, taper zužuje spodní polovinu (čelist)."""
    bpy.ops.mesh.primitive_cube_add(size=1, location=loc); o = bpy.context.object; o.scale = size
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    for v in o.data.vertices:
        if v.co.z < 0: v.co.x *= taper; v.co.y *= taper
    m = o.modifiers.new("b", 'BEVEL'); m.width = min(size) * bev; m.segments = seg; m.limit_method = 'NONE'
    bpy.ops.object.modifier_apply(modifier="b")
    paint(o, col)
    for p in o.data.polygons: p.use_smooth = smooth
    return o

CREW = {  # výška, šířka ramen, kombinéza, vlasy, styl účesu
    "Petr":  dict(h=1.86, sh=0.50, suit="grey",  hair="dark",   style="short"),
    "Mirek": dict(h=1.78, sh=0.56, suit="orange", hair="grey",  style="cap"),
    "Lenka": dict(h=1.68, sh=0.42, suit="grey",  hair="blue",   style="long"),
    "Tomas": dict(h=1.82, sh=0.48, suit="white", hair="grey",   style="short"),
}

def rlimb(a, b, w, d, col, bev=0.4, seg=2):
    """Zaoblený článek končetiny z bodu a do b (šířka w, hloubka d), vyhlazený."""
    a, b = Vector(a), Vector(b); v = b - a
    o = rbox((a + b) / 2, (d, w, v.length + w * 0.3), col, bev, seg)
    o.rotation_mode = 'QUATERNION'; o.rotation_quaternion = Vector((0, 0, 1)).rotation_difference(v); return o

def person(name, ox=0.0):
    c = CREW[name]; k = c["h"] / 1.8; sh = c["sh"] * 0.82; suit = c["suit"]
    hip, neck = 0.95 * k, 1.50 * k
    trim = "dark" if suit != "dark" else "grey"
    # nohy: stehno, lýtko (lehce pokrčené koleno), chránič kolena, bota s podrážkou a špičkou
    for s in (-1, 1):
        y = s * 0.11 * k; kn = (ox + 0.025, y, hip * 0.5)
        rlimb((ox, y, hip - 0.02), kn, 0.16, 0.18, suit)
        rlimb(kn, (ox - 0.01, y, 0.12), 0.14, 0.15, suit)
        rbox((kn[0] + 0.075, y, kn[2]), (0.04, 0.11, 0.1), trim, 0.4, 2)
        rbox((ox + 0.04, y, 0.075), (0.29, 0.15, 0.11), "dark", 0.4, 2)
        rbox((ox + 0.04, y, 0.015), (0.31, 0.16, 0.03), "grey", 0.3, 1, smooth=False)
    # trup: pánev, břicho, hrudník (hlubší, vyhlazený), ramena, límec, zip, opasek, kapsy
    rbox((ox, 0, hip), (0.22, sh * 0.78, 0.16), suit, 0.35, 2)
    rbox((ox + 0.005, 0, hip + 0.17 * k), (0.22, sh * 0.8, 0.24 * k), suit, 0.4, 3)
    rbox((ox + 0.01, 0, neck - 0.16 * k), (0.28, sh, 0.32 * k), suit, 0.38, 3, taper=0.9)
    for s in (-1, 1): rbox((ox - 0.005, s * (sh / 2 - 0.02), neck - 0.06), (0.2, 0.15, 0.13), suit, 0.45, 3)   # ramena
    rbox((ox + 0.005, 0, neck - 0.005), (0.18, 0.2, 0.06), suit, 0.45, 2)                                   # límec
    box((ox + 0.152, 0, hip + 0.28 * k), (0.012, 0.012, 0.5 * k), trim)                                     # zip
    rbox((ox + 0.01, 0, hip + 0.06), (0.25, sh * 0.82, 0.05), "dark", 0.3, 1)                                # opasek
    box((ox + 0.126, 0, hip + 0.06), (0.012, 0.06, 0.04), "grey")                                            # přezka
    for s in (-1, 1): rbox((ox + 0.14, s * 0.11 * k, neck - 0.2 * k), (0.035, 0.1, 0.11), suit, 0.35, 2)   # náprsní kapsy
    box((ox + 0.16, -0.11 * k, neck - 0.13 * k), (0.01, 0.08, 0.025), "white")                              # jmenovka
    for s in (-1, 1): box((ox + 0.002, s * (sh / 2 + 0.07), neck - 0.1), (0.1, 0.012, 0.035), "orange" if suit != "orange" else "dark")   # pruh na rukávu
    rbox((ox + 0.02, 0, neck + 0.04), (0.11, 0.11, 0.1), "sand", 0.35, 2)                                    # krk
    # paže: nadloktí, předloktí (pokrčené), manžeta, dlaň s palcem
    for s in (-1, 1):
        a = (ox, s * (sh / 2 + 0.035), neck - 0.07); e = (ox + 0.0, s * (sh / 2 + 0.07), neck - 0.34 * k); w = (ox + 0.08, s * (sh / 2 + 0.07), hip - 0.04)
        rlimb(a, e, 0.11, 0.12, suit); rlimb(e, w, 0.095, 0.1, suit)
        rbox(w, (0.1, 0.1, 0.04), trim, 0.4, 2)
        rbox((w[0] + 0.015, w[1], w[2] - 0.08), (0.08, 0.05, 0.11), "sand", 0.4, 2)
        rbox((w[0] + 0.05, w[1] - s * 0.025, w[2] - 0.05), (0.03, 0.025, 0.06), "sand", 0.45, 2)
    # hlava (předsunutá, jako loutka): zaoblená krabice, nadočnicový oblouk, zapadlé oči, lícní kosti, brada
    k = k * 1.18; hx = ox + 0.025; hz = neck + 0.17 * k; H = 0.27 * k
    rbox((hx, 0, hz), (0.25 * k, 0.22 * k, H), "sand", 0.32, 3, taper=0.86)
    rbox((hx + 0.1 * k, 0, hz + 0.04), (0.055, 0.19 * k, 0.035), "sand", 0.45, 2)                   # nadočnicový oblouk
    for s in (-1, 1):
        rbox((hx + 0.1 * k, s * 0.05 * k, hz + 0.015), (0.05, 0.06, 0.04), "dark", 0.45, 2)          # zapadlé oční důlky
        box((hx + 0.123 * k, s * 0.05 * k, hz + 0.015), (0.006, 0.014, 0.012), "white")              # zornička
        rbox((hx + 0.095 * k, s * 0.07 * k, hz - 0.035 * k), (0.06, 0.05, 0.04), "sand", 0.45, 2)    # lícní kost
        rbox((hx - 0.005, s * 0.112 * k, hz), (0.05, 0.025, 0.065), "sand", 0.45, 2)                 # uši
    rbox((hx + 0.13 * k, 0, hz - 0.025), (0.05, 0.038, 0.07), "sand", 0.45, 2)                      # nos
    rbox((hx + 0.085 * k, 0, hz - 0.115 * k), (0.07, 0.1 * k, 0.05), "sand", 0.45, 2)               # brada
    box((hx + 0.12 * k, 0, hz - 0.075 * k), (0.012, 0.065, 0.009), "dark")                          # ústa
    # vlasy / čepice: stejná zaoblená krabice jen o kousek větší, posazená výš a dozadu
    st = c["style"]; hc = c["hair"]
    if st in ("short", "long"):
        rbox((hx - 0.035, 0, hz + 0.08 * k), (0.25 * k, 0.235 * k, 0.15 * k), hc, 0.4, 3)
        if st == "long":
            rbox((hx - 0.08, 0, hz - 0.09 * k), (0.1, 0.24 * k, 0.32 * k), hc, 0.4, 2)           # vlasy přes záda
            for s in (-1, 1): rbox((hx + 0.02, s * 0.11 * k, hz - 0.03), (0.12, 0.035, 0.16), hc, 0.4, 2)
    else:
        rbox((hx - 0.005, 0, hz + 0.085 * k), (0.26 * k, 0.24 * k, 0.12 * k), "orange", 0.35, 3)   # čepice
        rbox((hx + 0.14 * k, 0, hz + 0.06 * k), (0.1, 0.2 * k, 0.025), "orange", 0.4, 2)          # kšilt
        rbox((hx + 0.11 * k, 0, hz - 0.06 * k), (0.03, 0.1 * k, 0.025), "dark", 0.45, 2)          # knír

PREV = os.environ.get("LUNAR_PREVIEW")
if PREV:
    reset()
    for i, n in enumerate(CREW):
        n0 = len(P); person(n)
        for o in P[n0:]: o.location.y += (i - 1.5) * 0.8
    sc = bpy.context.scene; sc.render.engine = 'CYCLES'; sc.cycles.samples = 32; sc.cycles.device = 'CPU'
    sc.render.resolution_x, sc.render.resolution_y = 960, 540
    cols = {"grey": (0.32, 0.33, 0.36), "dark": (0.03, 0.03, 0.035), "white": (0.8, 0.78, 0.72), "orange": (1.0, 0.38, 0.04), "blue": (0.1, 0.35, 0.9), "sand": (0.62, 0.5, 0.42)}
    inv = {v: k for k, v in CELL.items()}
    for o in P:
        cn = inv[tuple(round(x, 2) for x in o.data.uv_layers.active.data[0].uv)]
        m = bpy.data.materials.get(cn) or bpy.data.materials.new(cn); m.use_nodes = True
        m.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (*cols[cn], 1); o.data.materials.append(m)
    cam = bpy.data.objects.new("c", bpy.data.cameras.new("c")); sc.collection.objects.link(cam); sc.camera = cam
    cam.location = (3.6, 1.8, 1.45); cam.rotation_euler = (Vector((0, 0, 1.05)) - cam.location).to_track_quat('-Z', 'Y').to_euler(); cam.data.lens = 40
    for e, rot in ((3.5, (rad(55), 0, rad(20))), (1.0, (rad(70), 0, rad(160)))):
        l = bpy.data.objects.new("s", bpy.data.lights.new("s", 'SUN')); l.data.energy = e; l.rotation_euler = rot; sc.collection.objects.link(l)
    w = bpy.data.worlds.new("w"); sc.world = w; w.use_nodes = True; w.node_tree.nodes["Background"].inputs[0].default_value = (0.05, 0.05, 0.06, 1)
    sc.render.filepath = PREV; bpy.ops.render.render(write_still=True); print("PREVIEW_OK")
else:
    for n in CREW:
        reset(); person(n); export("SM_Crew_" + n)
