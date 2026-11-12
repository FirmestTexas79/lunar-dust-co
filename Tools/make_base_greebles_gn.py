# Blender (geometry nodes): technopunkový obal základny jako jeden model SM_BaseGreebles (origin = střed základny, jako ALunarStation).
#   1) zjednodušené plochy zdí (bez oken a dveří) -> Distribute Points on Faces (Poisson) -> Instance on Points z kolekce GR_WALL
#      (serepetičky natočené osou X podle normály zdi, náhodný výběr a velikost)
#   2) prstence střech šestiúhelníků -> body -> GR_ROOF (nádrže, klimatizace, stožáry z make_greebles_blender.py, bedny) s náhodným otočením
#   3) prověšené kabely (řetězovky mezi střechami, po fasádě a ke kůlům v prachu) -> Curve to Mesh (náhodná tloušťka přes Scale)
#   Vše Realize Instances a UV do palety M_Palette. Souřadnice: půdorys z LunarBase (cm), v Blenderu y = -y (FBX import do UE zrcadlí Y).
# Spuštění: LUNAR_OUT=<složka> LUNAR_GR=<složka s SM_Gr*.fbx> python3 make_base_greebles_gn.py
import os, math, random
_src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "make_models_v3_blender.py"), encoding="utf-8").read().split("Y90 =")[0]
exec(compile(_src, "v3_helpers", "exec"))
import bmesh
Y90 = (0, rad(90), 0)
GR = os.environ.get("LUNAR_GR", OUT)
random.seed(212)
HexR, HexAp, HexX, HallX, HallY = 1200.0, 1039.2, 1839.2, 800.0, 560.0
def V(x, y, z): return Vector((x / 100.0, -y / 100.0, z / 100.0))           # UE cm -> Blender m (zrcadlení Y)

reset()
scene = bpy.context.scene

def collect(name, coll):
    """Spojí rozpracované díly P do jednoho objektu a přesune ho do kolekce."""
    bpy.ops.object.select_all(action='DESELECT')
    for o in P: o.select_set(True)
    bpy.context.view_layer.objects.active = P[0]
    bpy.ops.object.join(); o = bpy.context.object; o.name = name
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    for c in o.users_collection: c.objects.unlink(o)
    coll.objects.link(o); P.clear(); o.location = (1000, 1000, -1000)   # knihovna mimo záběr
    return o

def lib(name):
    c = bpy.data.collections.new(name); scene.collection.children.link(c); return c

# ---------- knihovna na zdi (předek +X = od zdi, origin = líc zdi) ----------
CW = lib("GR_WALL")
box((0.1, 0, 0), (0.2, 0.35, 0.3), "grey"); pipe((0.1, 0.1, 0.15), (0.1, 0.1, 0.7), 0.03, "dark"); pipe((0.1, -0.1, -0.15), (0.1, -0.1, -0.6), 0.03, "orange")
collect("w_conduit", CW)
box((0.04, 0, 0), (0.08, 0.6, 0.42), "dark")
for k in range(5): box((0.085, 0, -0.16 + k * 0.08), (0.02, 0.54, 0.03), "grey", (rad(25), 0, 0))
collect("w_vent", CW)
box((0.06, 0, 0), (0.12, 0.5, 0.3), "grey")
for y in (-0.13, 0.13): cyl((0.13, y, 0.03), 0.07, 0.03, "white", 12, Y90)
box((0.13, 0, -0.1), (0.02, 0.4, 0.04), "orange")
collect("w_gauges", CW)
pipe((0.0, 0, 0), (0.35, 0, 0), 0.06, "grey"); pipe((0.35, 0, 0), (0.35, 0, -0.8), 0.06, "grey"); cyl((0.2, 0, 0), 0.1, 0.05, "dark", 10, Y90)
cyl((0.35, 0, -0.3), 0.09, 0.04, "orange", 10)
collect("w_elbow", CW)
box((0.08, 0, 0), (0.16, 0.3, 0.3), "dark")
for k, y in enumerate((-0.1, 0.0, 0.1)):
    pts = [(0.16, y, -0.1)] + [(0.18 + 0.02 * k, y + 0.04 * math.sin(t), -0.1 - 0.25 * t - 0.1 * k) for t in (1, 2, 3)]
    for a, b in zip(pts, pts[1:]): pipe(a, b, 0.012, "dark", 6)
collect("w_junction", CW)
pipe((0.0, 0, 0), (0.6, 0, 0.25), 0.03, "dark"); cone((0.62, 0, 0.15), 0.18, 0.05, 0.18, "grey", 10); box((0.05, 0, 0), (0.1, 0.16, 0.2), "dark")
collect("w_lamp", CW)
cyl((0.3, 0, 0.0), 0.25, 1.2, "white", 12, (rad(90), 0, 0)); cyl((0.3, 0, 0), 0.27, 0.06, "orange", 12, (rad(90), 0, 0))
for y in (-0.4, 0.4): box((0.12, y, -0.2), (0.24, 0.06, 0.12), "dark")
pipe((0.3, 0.6, 0.0), (0.3, 0.8, 0.0), 0.05, "dark")
collect("w_tank", CW)
box((0.12, 0, 0), (0.24, 0.8, 0.5), "grey"); box((0.25, 0, 0.05), (0.02, 0.6, 0.3), "dark")
for k in range(4): cyl((0.26, -0.24 + k * 0.16, -0.17), 0.025, 0.02, "orange" if k == 0 else "white", 8, Y90)
pipe((0.12, -0.3, 0.25), (0.12, -0.3, 0.9), 0.04, "dark"); pipe((0.12, 0.3, -0.25), (0.12, 0.3, -1.0), 0.04, "dark")
collect("w_panel", CW)

# ---------- knihovna na střechu (z make_greebles_blender.py + bedny) ----------
CR = lib("GR_ROOF")
for n in ("SM_GrTank", "SM_GrFan", "SM_GrMast", "SM_GrFan"):
    f = os.path.join(GR, n + ".fbx")
    if not os.path.exists(f): continue
    bpy.ops.import_scene.fbx(filepath=f); o = bpy.context.selected_objects[0]
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    for c in o.users_collection: c.objects.unlink(o)
    CR.objects.link(o)
box((0, 0, 0.3), (1.2, 0.8, 0.6), "orange"); box((0, 0, 0.62), (1.24, 0.84, 0.04), "dark"); box((0.5, 0.1, 0.9), (0.6, 0.6, 0.6), "grey", (0, 0, rad(20)))
collect("r_crates", CR)

# ---------- plochy zdí a střech ----------
def hexpts(cx): return [(cx + HexR * math.cos(math.radians(90 - 60 * k)), HexR * math.sin(math.radians(90 - 60 * k))) for k in range(6)]
walls = []          # (A, B, výška, maska oken, středy oken)
for cx in (-HexX, HexX):
    p = hexpts(cx); skip = 4 if cx > 0 else 1
    for k in range(6):
        if k == skip: continue
        mask = 2 if (cx < 0 and k in (4, 5)) or (cx > 0 and k == 1) else 3
        walls.append((p[k], p[(k + 1) % 6], 700.0, mask, [600.0], (cx, 0), (700.0, 1200.0, 330.0) if cx > 0 and k == 2 else None))   # průchod do kapsle
walls.append(((-HallX, HallY), (-100, HallY), 640.0, 1, [280.0], None, None))
walls.append(((100, HallY), (HallX, HallY), 640.0, 1, [420.0], None, None))
walls.append(((-HallX, -HallY), (350, -HallY), 640.0, 0, [], None, (410.0, 630.0, 0.0)))   # zadní servisní vchod (x = -280)

def outward(A, B, hexc):
    ax, ay = A; bx, by = B; dx, dy = bx - ax, by - ay; L = math.hypot(dx, dy); nx, ny = dy / L, -dx / L
    mx, my = (ax + bx) / 2, (ay + by) / 2
    ref = hexc if hexc else (0.0, 0.0)
    if (mx - ref[0]) * nx + (my - ref[1]) * ny < 0: nx, ny = -nx, -ny
    return nx, ny, L, dx / L, dy / L

bmw = bmesh.new()
cable_pts = []      # seznam polylinií (UE cm)
def rect(A, n, d, u0, u1, z0, z1):
    if u1 - u0 < 20 or z1 - z0 < 20: return
    ax, ay = A; nx, ny = n; dx, dy = d
    q = [(ax + dx * u + nx * 11, ay + dy * u + ny * 11, z) for (u, z) in ((u0, z0), (u1, z0), (u1, z1), (u0, z1))]
    f = bmw.faces.new([bmw.verts.new(V(*c)) for c in q])
    f.normal_update()
    if f.normal.dot(V(nx, ny, 0)) < 0: f.normal_flip()

def catenary(a, b, sag, n=18):
    return [tuple(a[i] + (b[i] - a[i]) * t for i in range(3)) for t in [k / n for k in range(n + 1)]] and \
        [(a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t, a[2] + (b[2] - a[2]) * t - sag * 4 * t * (1 - t)) for t in [k / n for k in range(n + 1)]]

def bundle(a, b, sag, n=None):                                     # svazek 1-4 kabelů vedle sebe, každý jinak prověšený
    for j in range(n or random.choice((1, 2, 2, 3, 4))):
        o = (random.uniform(-9, 9), random.uniform(-9, 9), random.uniform(-6, 6))
        cable_pts.append(catenary(tuple(a[i] + o[i] for i in range(3)), tuple(b[i] + o[i] for i in range(3)), sag * random.uniform(0.8, 1.35)))

for (A, B, H, mask, wins, hexc, hole) in walls:
    nx, ny, L, dx, dy = outward(A, B, hexc)
    rows = [(r0, r1) for bit, r0, r1 in ((1, 105, 250), (2, 430, 575)) if mask & bit]
    lim0, lim1 = (40, L - 40) if hexc else ((40, L - 120) if A[0] < 0 and B[0] < 0 and A[1] > 0 else (120, L - 40)) if A[1] > 0 else (40, L - 40)
    cuts = [20, 105, 250, 430, 575, H - 140]
    for z0, z1 in zip(cuts, cuts[1:]):
        blocked = [(c - 160, c + 160) for c in wins for (r0, r1) in rows if r0 <= z0 and z1 <= r1 + 1]
        if hole and z0 >= hole[2]: blocked.append(hole[:2])
        u = lim0
        for (b0, b1) in sorted(blocked):
            rect(A, (nx, ny), (dx, dy), u, b0, z0, z1); u = b1
        rect(A, (nx, ny), (dx, dy), u, lim1, z0, z1)
    for k in range(int(L // 110)):           # kabely prověšené po fasádě (svazky, nahoře i dole)
        u0 = random.uniform(lim0, lim1 - 200); u1 = min(lim1, u0 + random.uniform(150, 650)); z = random.uniform(150, H - 120)
        if hole and z > hole[2] and (hole[0] - 100 < u0 < hole[1] or hole[0] - 100 < u1 < hole[1] or u0 < hole[0] < u1): continue
        off = random.uniform(16, 40)
        a = (A[0] + dx * u0 + nx * off, A[1] + dy * u0 + ny * off, z); b = (A[0] + dx * u1 + nx * off, A[1] + dy * u1 + ny * off, z + random.uniform(-60, 60))
        bundle(a, b, random.uniform(25, 140))
    for k in range(int(L // 300)):           # svislé svody ze střechy k zemi
        u = random.uniform(lim0, lim1)
        if hole and hole[0] - 60 < u < hole[1]: continue
        off = random.uniform(14, 26); x, y = A[0] + dx * u + nx * off, A[1] + dy * u + ny * off
        bundle((x, y, H + 5), (x + nx * random.uniform(20, 80), y + ny * random.uniform(20, 80), -5), random.uniform(5, 30), random.choice((1, 2, 3)))

wall_me = bpy.data.meshes.new("wall_proxy"); bmw.to_mesh(wall_me); bmw.free()
wall_ob = bpy.data.objects.new("wall_proxy", wall_me); scene.collection.objects.link(wall_ob)

bmr = bmesh.new()
existing = [(-HexX, -400), (HexX, 440), (HexX, -300)]             # anténa, stožár s majákem, menší anténa (LunarStation)
for cx in (-HexX, HexX):
    for k in range(6):
        a0, a1 = math.radians(90 - 60 * k), math.radians(90 - 60 * (k + 1))
        c = [(cx + r * math.cos(a), r * math.sin(a)) for (r, a) in ((480, a0), (980, a0), (980, a1), (480, a1))]
        mx = sum(p[0] for p in c) / 4; my = sum(p[1] for p in c) / 4
        if any(math.hypot(mx - ex, my - ey) < 450 for ex, ey in existing): continue
        f = bmr.faces.new([bmr.verts.new(V(x, y, 702)) for x, y in c]); f.normal_update()
        if f.normal.z < 0: f.normal_flip()
roof_me = bpy.data.meshes.new("roof_proxy"); bmr.to_mesh(roof_me); bmr.free()
roof_ob = bpy.data.objects.new("roof_proxy", roof_me); scene.collection.objects.link(roof_ob)

# kabely mezi střechami a ke kůlům v prachu
poles = []
for cx in (-HexX, HexX):
    p = hexpts(cx); s = 1 if cx > 0 else -1
    inner = [p[2], p[1]] if cx < 0 else [p[4], p[5]]
    for (hx, hy) in inner:                                           # šestiúhelník -> střecha haly
        for j in range(6):
            a = (hx * 0.98 + cx * 0.02, hy * 0.96 + random.uniform(-60, 60), 705)
            b = (s * (HallX - random.uniform(60, 400)), math.copysign(random.uniform(100, 500), hy), 662)
            bundle(a, b, random.uniform(40, 170))
    for k in (0, 3) + ((1, 2) if cx > 0 else (4, 5)):                 # vnější rohy -> kůly
        hx, hy = p[k]; dirx, diry = (hx - cx) / HexR, hy / HexR
        dist = random.uniform(450, 800); px, py = hx + dirx * dist + random.uniform(-150, 150), hy + diry * dist
        poles.append((px, py))
        bundle((hx, hy, 700), (px, py, 260), random.uniform(60, 180), 3)
for sx in (-1, 1):                                                   # průčelí haly dolů ke kůlům
    px, py = sx * random.uniform(250, 650), HallY + random.uniform(500, 800)
    poles.append((px, py))
    cable_pts.append(catenary((sx * 400, HallY + 5, 655), (px, py, 260), random.uniform(80, 150)))
# kapsle (LunarStation::BuildPod): pravý šestiúhelník, zeď K=2, průchod u = 960, kapsle 2,65-7,15 m od zdi, osa ve 5,6 m
pA, pB = hexpts(HexX)[2], hexpts(HexX)[3]
pdx, pdy = (pB[0] - pA[0]) / HexR, (pB[1] - pA[1]) / HexR
pox, poy = pdy, -pdx
if (pA[0] + pB[0]) / 2 * pox - HexX * pox + (pA[1] + pB[1]) / 2 * poy < 0: pox, poy = -pox, -poy
pcx, pcy = pA[0] + pdx * 960, pA[1] + pdy * 960
for t in (330, 520, 690):                                            # z boků kapsle šikmo dolů ke kůlům (pryč od ní, nic neprochází dovnitř)
    for sd in (-1, 1):
        side = (pcx + pox * t + pdx * sd * 160, pcy + poy * t + pdy * sd * 160, 600)
        gp = (side[0] + pdx * sd * random.uniform(450, 750) + pox * random.uniform(-100, 200), side[1] + pdy * sd * random.uniform(450, 750) + poy * random.uniform(-100, 200))
        poles.append(gp); bundle(side, (gp[0], gp[1], 260), random.uniform(30, 70), 2)
for j in range(4):                                                   # pravý šestiúhelník -> střecha garáže (garáž kolem (2000, 1900))
    a = (HexX + random.uniform(150, 600), HexR * random.uniform(0.55, 0.9), 705)
    bundle(a, (2000 + random.uniform(-300, 300), 1480, 592), random.uniform(80, 200), 2)
for (px, py) in poles:                                               # kůly s izolátory
    pipe(V(px, py, 0), V(px, py, 275), 0.05, "dark"); box(V(px, py, 262), (0.36, 0.08, 0.06), "grey")
    for s2 in (-1, 1): cyl(V(px + s2 * 15, py, 270), 0.03, 0.06, "orange", 8)

cd = bpy.data.curves.new("cables", 'CURVE'); cd.dimensions = '3D'
for pts in cable_pts:
    sp = cd.splines.new('POLY'); sp.points.add(len(pts) - 1)
    for i, c in enumerate(pts): v = V(*c); sp.points[i].co = (v.x, v.y, v.z, 1.0)
cab_ob = bpy.data.objects.new("cables", cd); scene.collection.objects.link(cab_ob)

# ---------- geometry nodes ----------
def gn(name):
    ng = bpy.data.node_groups.new(name, 'GeometryNodeTree')
    ng.interface.new_socket("Geometry", in_out='INPUT', socket_type='NodeSocketGeometry')
    ng.interface.new_socket("Geometry", in_out='OUTPUT', socket_type='NodeSocketGeometry')
    return ng, ng.nodes.new('NodeGroupInput'), ng.nodes.new('NodeGroupOutput')

def sock(socks, name, typ=None):
    for s in socks:
        if s.name == name and (typ is None or s.type == typ) and getattr(s, "enabled", True): return s
    raise KeyError(name)

def rnd(ng, typ, lo, hi, seed):
    r = ng.nodes.new('FunctionNodeRandomValue'); r.data_type = typ
    t = 'INT' if typ == 'INT' else 'VALUE'
    sock(r.inputs, "Min", t).default_value = lo; sock(r.inputs, "Max", t).default_value = hi; sock(r.inputs, "Seed").default_value = seed
    return sock(r.outputs, "Value", t)

def scatter(ob, coll, dist, density, seed, align):
    ng, gi, go = gn("GN_" + ob.name); L = ng.links.new
    d = ng.nodes.new('GeometryNodeDistributePointsOnFaces'); d.distribute_method = 'POISSON'
    sock(d.inputs, "Distance Min").default_value = dist; sock(d.inputs, "Density Max").default_value = density; sock(d.inputs, "Seed").default_value = seed
    L(gi.outputs[0], d.inputs["Mesh"])
    ci = ng.nodes.new('GeometryNodeCollectionInfo'); ci.inputs["Collection"].default_value = coll
    ci.inputs["Separate Children"].default_value = True; ci.inputs["Reset Children"].default_value = True
    ip = ng.nodes.new('GeometryNodeInstanceOnPoints')
    L(d.outputs["Points"], ip.inputs["Points"]); L(ci.outputs[0], ip.inputs["Instance"])
    ip.inputs["Pick Instance"].default_value = True
    L(rnd(ng, 'INT', 0, len(coll.objects) - 1, seed + 1), ip.inputs["Instance Index"])
    L(rnd(ng, 'FLOAT', 0.75, 1.3, seed + 2), ip.inputs["Scale"])
    if align:                                                        # osa X podle normály zdi, otáčí se jen kolem Z (svislice zůstává)
        al = ng.nodes.new('FunctionNodeAlignRotationToVector'); al.axis = 'X'; al.pivot_axis = 'Z'
        L(d.outputs["Normal"], al.inputs["Vector"]); L(al.outputs[0], ip.inputs["Rotation"])
    else:
        cx = ng.nodes.new('ShaderNodeCombineXYZ'); L(rnd(ng, 'FLOAT', 0.0, 6.283, seed + 3), cx.inputs["Z"])
        er = ng.nodes.new('FunctionNodeEulerToRotation'); L(cx.outputs[0], er.inputs[0]); L(er.outputs[0], ip.inputs["Rotation"])
    re = ng.nodes.new('GeometryNodeRealizeInstances'); L(ip.outputs[0], re.inputs[0]); L(re.outputs[0], go.inputs[0])
    ob.modifiers.new("GN", 'NODES').node_group = ng

scatter(wall_ob, CW, 0.75, 3.5, 7, True)
scatter(roof_ob, CR, 1.9, 1.0, 11, False)

ng, gi, go = gn("GN_cables"); L = ng.links.new
pc = ng.nodes.new('GeometryNodeCurvePrimitiveCircle'); pc.inputs["Resolution"].default_value = 6; pc.inputs["Radius"].default_value = 0.025
cm = ng.nodes.new('GeometryNodeCurveToMesh'); L(gi.outputs[0], cm.inputs["Curve"]); L(pc.outputs[0], cm.inputs["Profile Curve"])
L(rnd(ng, 'FLOAT', 0.5, 1.6, 5), cm.inputs["Scale"])                 # Blender 5: tloušťka kabelu přes Scale (poloměr křivky se už nepoužije)
st = ng.nodes.new('GeometryNodeStoreNamedAttribute'); st.data_type = 'FLOAT2'; st.domain = 'CORNER'
sock(st.inputs, "Name").default_value = "UVMap"
val = sock(st.inputs, "Value")
try: val.default_value = (0.75, 0.83)
except Exception: val.default_value = (0.75, 0.83, 0.0)
L(cm.outputs[0], st.inputs["Geometry"]); L(st.outputs[0], go.inputs[0])
cab_ob.modifiers.new("GN", 'NODES').node_group = ng

# ---------- realizace a export ----------
dg = bpy.context.evaluated_depsgraph_get()
parts = []
for ob in (wall_ob, roof_ob, cab_ob):
    me = bpy.data.meshes.new_from_object(ob.evaluated_get(dg)); o = bpy.data.objects.new(ob.name + "_real", me); scene.collection.objects.link(o)
    print("GN", ob.name, len(me.polygons), [l.name for l in me.uv_layers], list(me.attributes.keys())[:8])
    parts.append(o)
for o in P: parts.append(o)                                          # kůly
for o in parts:
    me = o.data
    if "UVMap" in me.attributes and not me.uv_layers:                # pojmenovaný atribut -> UV vrstva
        uvs = [tuple(d.vector) for d in me.attributes["UVMap"].data]; me.attributes.remove(me.attributes["UVMap"])
        uv = me.uv_layers.new(name="UVMap")
        for i, d in enumerate(uv.data): d.uv = uvs[i][:2]
for o in (wall_ob, roof_ob, cab_ob): bpy.data.objects.remove(o)
for c in (CW, CR):
    for o in list(c.objects): bpy.data.objects.remove(o)
P[:] = parts
export("SM_BaseGreebles")
