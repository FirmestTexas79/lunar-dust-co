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

def person(name, ox=0.0):
    c = CREW[name]; k = c["h"] / 1.8; sh = c["sh"] * 0.82; suit = c["suit"]
    hip, neck = 0.95 * k, 1.50 * k
    # nohy a boty
    for s in (-1, 1):
        y = s * 0.11 * k
        rbox((ox, y, hip * 0.52), (0.16, 0.15, hip * 0.98), suit, 0.25, 1, smooth=False)
        rbox((ox + 0.04, y, 0.05), (0.27, 0.15, 0.1), "dark", 0.3, 1, smooth=False)
    # trup (užší pas), pruh přes prsa, jmenovka
    rbox((ox, 0, (hip + neck) / 2), (0.26, sh, neck - hip + 0.08), suit, 0.3, 2, taper=0.82, smooth=False)
    box((ox + 0.13, 0, neck - 0.17 * k), (0.01, sh * 0.98, 0.05), "orange" if suit != "orange" else "dark")
    box((ox + 0.135, -0.1, neck - 0.27 * k), (0.01, 0.09, 0.03), "white")
    rbox((ox, 0, neck + 0.02), (0.11, 0.11, 0.1), "sand", 0.3, 2)                     # krk
    # paže a dlaně, mírně od těla
    for s in (-1, 1):
        a = (ox, s * (sh / 2 + 0.03), neck - 0.05); e = (ox + 0.02, s * (sh / 2 + 0.07), neck - 0.33 * k); w = (ox + 0.06, s * (sh / 2 + 0.08), hip - 0.02)
        limb(a, e, 0.1, suit); limb(e, w, 0.09, suit)
        rbox((w[0] + 0.01, w[1], w[2] - 0.07), (0.07, 0.05, 0.11), "sand", 0.35, 2)
    # hlava: zaoblená krabice, obličej do +X
    k = k * 1.18; hz = neck + 0.17 * k; H = 0.27 * k
    rbox((ox, 0, hz), (0.25 * k, 0.22 * k, H), "sand", 0.32, 3, taper=0.86)
    for s in (-1, 1):
        rbox((ox + 0.115 * k, s * 0.05 * k, hz + 0.02), (0.03, 0.055, 0.03), "dark", 0.4, 2)   # oční důlky
        box((ox + 0.128 * k, s * 0.05 * k, hz + 0.02), (0.006, 0.012, 0.012), "white")          # zornička
        rbox((ox, s * 0.112 * k, hz), (0.05, 0.02, 0.06), "sand", 0.4, 2)                       # uši
    rbox((ox + 0.13 * k, 0, hz - 0.03), (0.04, 0.035, 0.06), "sand", 0.4, 2)                   # nos
    box((ox + 0.118 * k, 0, hz - 0.085 * k), (0.01, 0.06, 0.008), "dark")                       # ústa
    # vlasy / čepice: stejná zaoblená krabice jen o kousek větší, posazená výš a dozadu
    st = c["style"]; hc = c["hair"]
    if st in ("short", "long"):
        rbox((ox - 0.015, 0, hz + 0.07 * k), (0.25 * k, 0.235 * k, 0.16 * k), hc, 0.4, 3)
        if st == "long":
            rbox((ox - 0.08, 0, hz - 0.09 * k), (0.1, 0.24 * k, 0.32 * k), hc, 0.4, 2)           # vlasy přes záda
            for s in (-1, 1): rbox((ox + 0.02, s * 0.11 * k, hz - 0.03), (0.12, 0.035, 0.16), hc, 0.4, 2)
    else:
        rbox((ox - 0.005, 0, hz + 0.085 * k), (0.26 * k, 0.24 * k, 0.12 * k), "orange", 0.35, 3)   # čepice
        rbox((ox + 0.14 * k, 0, hz + 0.06 * k), (0.1, 0.2 * k, 0.025), "orange", 0.4, 2)          # kšilt
        rbox((ox + 0.1 * k, 0, hz - 0.1 * k), (0.03, 0.1 * k, 0.025), "dark", 0.45, 2)               # knír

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
    cam.location = (4.2, 0.9, 1.3); cam.rotation_euler = (Vector((0, 0, 1.05)) - cam.location).to_track_quat('-Z', 'Y').to_euler(); cam.data.lens = 40
    for e, rot in ((3.5, (rad(55), 0, rad(20))), (1.0, (rad(70), 0, rad(160)))):
        l = bpy.data.objects.new("s", bpy.data.lights.new("s", 'SUN')); l.data.energy = e; l.rotation_euler = rot; sc.collection.objects.link(l)
    w = bpy.data.worlds.new("w"); sc.world = w; w.use_nodes = True; w.node_tree.nodes["Background"].inputs[0].default_value = (0.05, 0.05, 0.06, 1)
    sc.render.filepath = PREV; bpy.ops.render.render(write_still=True); print("PREVIEW_OK")
else:
    for n in CREW:
        reset(); person(n); export("SM_Crew_" + n)
