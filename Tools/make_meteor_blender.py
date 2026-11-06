# Blender: SM_MeteorCracked = velký meteorit po dopadu, rozlomený na dvě poloviny se škvírou uprostřed (do škvíry hra dává
# svítící krystaly a tajemství SM_MeteorSecret, pokud existuje). Paletová UV jako make_models_v3_blender.py:
# povrch šedý, lom uvnitř tmavý, ohořelé místo oranžové. 1 jednotka = 1 m, origin na zemi uprostřed škvíry, škvíra podél osy Y.
# Spuštění: blender -b --python make_meteor_blender.py   (LUNAR_OUT = složka pro FBX, výchozí ../Art)
import os, random
_src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "make_models_v3_blender.py"), encoding="utf-8").read().split("Y90 =")[0]
exec(compile(_src, "v3_helpers", "exec"))
import bmesh

def half(side):
    rnd = random.Random(7)
    bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=3, radius=2.2, location=(0, 0, 0.9))
    o = bpy.context.object
    for v in o.data.vertices:                                   # hrbolatý kámen: náhodné vyboulení, zploštělý spodek
        n = v.co.normalized()
        bump = 1 + 0.16 * rnd.uniform(-1, 1) + 0.12 * math.sin(n.x * 5.1 + n.y * 3.7) * math.cos(n.z * 4.3)
        v.co = Vector((v.co.x * 1.15 * bump, v.co.y * 0.95 * bump, v.co.z * 0.78 * bump))
    paint(o, "grey")
    bm = bmesh.new(); bm.from_mesh(o.data)
    geom = bm.verts[:] + bm.edges[:] + bm.faces[:]
    # rozlomení podél osy Y; tahle polovina si nechá stranu "side"
    r = bmesh.ops.bisect_plane(bm, geom=geom, plane_co=(0, 0, 0), plane_no=(1, 0, 0), clear_inner=side > 0, clear_outer=side < 0)
    edges = [e for e in r["geom_cut"] if isinstance(e, bmesh.types.BMEdge)]
    cap = bmesh.ops.edgeloop_fill(bm, edges=edges)["faces"] if edges else []
    for f in bmesh.ops.triangle_fill(bm, edges=edges, use_beauty=True)["geom"] if not cap and edges else []:
        if isinstance(f, bmesh.types.BMFace): cap.append(f)
    uv = bm.loops.layers.uv.active
    for f in bm.faces:
        dark = abs(f.normal.x) > 0.85 and f in cap
        hot = f.normal.z > 0.55 and f.calc_center_median().z > 1.7  # ohořelá špička nahoře
        col = "dark" if dark else ("orange" if hot and rnd.random() < 0.6 else "grey")
        for l in f.loops: l[uv].uv = CELL[col]
    bm.to_mesh(o.data); bm.free()
    for p in o.data.polygons: p.use_smooth = False
    o.location.x = side * 0.38                                  # škvíra 0,76 m
    o.rotation_euler = (0, rad(side * 9), rad(side * 4))        # poloviny se od sebe trochu odklání
    o.location.z = -0.35                                        # zapadlý do kráteru
    return o

reset()
half(1); half(-1)
for k in range(9):                                              # suť kolem dopadu
    a = k / 9 * 2 * math.pi
    ico((math.cos(a) * 3.2, math.sin(a) * 3.2, 0.05), (0.35 + 0.15 * (k % 3), 0.3, 0.22), "grey" if k % 2 else "dark")
export("SM_MeteorCracked")
