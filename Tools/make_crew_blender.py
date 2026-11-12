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

def seg(a, b, r1, r2, col, depth=0.75, verts=6):
    """PS1 článek: zkosený hranol (6 až 8 hran) z bodu a (poloměr r1) do b (r2), hloubka = depth × šířka, ploché stínování."""
    a, b = Vector(a), Vector(b); v = b - a
    bpy.ops.mesh.primitive_cone_add(vertices=verts, radius1=r1, radius2=r2, depth=v.length, location=(a + b) / 2, rotation=(0, 0, math.pi / verts))
    o = bpy.context.object; o.scale = (depth, 1, 1)
    bpy.ops.object.transform_apply(location=False, rotation=True, scale=True)
    o.rotation_mode = 'QUATERNION'; o.rotation_quaternion = Vector((0, 0, 1)).rotation_difference(v)
    return paint(o, col)

def person(name, ox=0.0):
    c = CREW[name]; k = c["h"] / 1.8; sh = c["sh"] * 0.5 * 0.9; suit = c["suit"]
    hip, waist, chest, neck = 0.93 * k, 1.08 * k, 1.3 * k, 1.48 * k
    trim = "dark" if suit != "dark" else "grey"
    # nohy: stehno a lýtko jako zkosené hranoly, bota z kvádrů
    for s in (-1, 1):
        y = s * 0.1 * k; kn = (ox + 0.02, y * 1.05, hip * 0.5)
        seg((ox, y, hip), kn, 0.1, 0.07, suit, 0.95)
        seg(kn, (ox - 0.01, y * 1.1, 0.1), 0.068, 0.05, suit, 0.95)
        box((ox + 0.045, y * 1.1, 0.05), (0.26, 0.11, 0.1), "dark")
        box((ox + 0.06, y * 1.1, 0.012), (0.28, 0.12, 0.025), "grey")
    # trup: pánev, pas, hrudník (široký v ramenou), kombinéza s opaskem a zipem
    seg((ox, 0, hip - 0.04), (ox, 0, waist), sh * 0.68, sh * 0.62, suit, 0.7, 8)
    seg((ox, 0, waist), (ox, 0, chest), sh * 0.62, sh * 0.9, suit, 0.68, 8)
    seg((ox, 0, chest), (ox, 0, neck), sh * 0.9, sh * 0.5, suit, 0.62, 8)
    seg((ox, 0, hip + 0.02), (ox, 0, hip + 0.07), sh * 0.71, sh * 0.71, "dark", 0.72, 8)                   # opasek
    box((ox + sh * 0.5 * 0.9, 0, (hip + neck) / 2 + 0.05), (0.01, 0.012, neck - hip - 0.12), trim)        # zip
    box((ox + sh * 0.56, -sh * 0.45, chest - 0.02), (0.01, 0.1, 0.035), "white")                          # jmenovka
    box((ox + sh * 0.58, 0, chest + 0.03), (0.01, sh * 1.3, 0.04), "orange" if suit != "orange" else "dark")
    seg((ox + 0.01, 0, neck - 0.02), (ox + 0.02, 0, neck + 0.08), 0.06, 0.055, "sand", 0.95)                # krk
    # paže: nadloktí, předloktí, dlaň (kvádr), lehce od těla
    for s in (-1, 1):
        a = (ox, s * sh * 0.95, neck - 0.04); e = (ox - 0.01, s * (sh + 0.05), chest - 0.2 * k); w = (ox + 0.05, s * (sh + 0.06), hip + 0.02)
        seg(a, e, 0.062, 0.05, suit, 0.95); seg(e, w, 0.05, 0.042, suit, 0.95)
        box((w[0] + 0.01, w[1], w[2] - 0.07), (0.08, 0.045, 0.11), "sand")
    # hlava: zaoblená krabice (jediná vyhlazená část), obličej z plochých prvků
    k = k * 1.15; hx = ox + 0.02; hz = neck + 0.16 * k; H = 0.26 * k
    rbox((hx, 0, hz), (0.24 * k, 0.21 * k, H), "sand", 0.28, 2, taper=0.84)
    for s in (-1, 1):
        box((hx + 0.115 * k, s * 0.048 * k, hz + 0.02), (0.012, 0.045, 0.022), "dark")          # oči
        box((hx + 0.121 * k, s * 0.048 * k, hz + 0.02), (0.004, 0.012, 0.012), "white")
        box((hx + 0.115 * k, s * 0.048 * k, hz + 0.05), (0.012, 0.05, 0.012), c["hair"] if c["hair"] != "blue" else "dark")   # obočí
        box((hx, s * 0.107 * k, hz), (0.045, 0.02, 0.06), "sand")                                 # uši
    cone((hx + 0.125 * k, 0, hz - 0.015), 0.022, 0.006, 0.06, "sand", 4)                          # nos
    box((hx + 0.112 * k, 0, hz - 0.075 * k), (0.012, 0.06, 0.01), "dark")                         # ústa
    # vlasy / čepice
    st = c["style"]; hc = c["hair"]
    if st in ("short", "long"):
        rbox((hx - 0.03, 0, hz + 0.08 * k), (0.24 * k, 0.225 * k, 0.14 * k), hc, 0.3, 2)
        if st == "long":
            box((hx - 0.08, 0, hz - 0.08 * k), (0.09, 0.22 * k, 0.3 * k), hc)
            for s in (-1, 1): box((hx + 0.01, s * 0.105 * k, hz - 0.03), (0.13, 0.03, 0.16), hc)
    else:
        rbox((hx - 0.005, 0, hz + 0.085 * k), (0.25 * k, 0.23 * k, 0.11 * k), "orange", 0.3, 2)    # čepice
        box((hx + 0.15 * k, 0, hz + 0.05 * k), (0.1, 0.19 * k, 0.02), "orange")                     # kšilt
        box((hx + 0.115 * k, 0, hz - 0.045 * k), (0.015, 0.09 * k, 0.022), "dark")                  # knír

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
