# Blender: tajný sklep v PS1 stylu. Místnost 7,2 x 5,2 x 2,6 m, origin uprostřed podlahy, +X od výtahu ke kleci, Unreal Y = -Blender y.
#   SM_Cellar_Walls  stěny a strop (T_CellarWall, dlaždice 1,5 m)    SM_Cellar_Floor  podlaha (T_CellarFloor, dlaždice 1,2 m)
#   SM_Cellar_Props  klec, postel, bedny, trubky, židle, tabule s čárkami, žárovka (T_CellarProps atlas 4x4 po 32 px)
# Pomocné funkce (tbox, B, export) z make_elon_blender.py. Spuštění: blender -b --python make_cellar_blender.py (LUNAR_OUT = složka pro FBX)
import bpy, bmesh, os
_src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "make_elon_blender.py"), encoding="utf-8").read().split("# ---------- tělo")[0]
exec(compile(_src, "elon_helpers", "exec"))

def slab(lo, hi, tile):
    """Kvádr s planárním UV po metrech (1 dlaždice na `tile` m), všechny stěny stejná textura."""
    bm = bmesh.new(); uvl = bm.loops.layers.uv.new()
    bmesh.ops.create_cube(bm, size=1.0)
    for v in bm.verts:
        v.co = tuple(lo[i] if v.co[i] < 0 else hi[i] for i in range(3))
    bm.normal_update()
    for f in bm.faces:
        n = [abs(c) for c in f.normal]; ax = n.index(max(n)); a, b = [i for i in range(3) if i != ax]
        for l in f.loops: l[uvl].uv = (l.vert.co[a] / tile, l.vert.co[b] / tile)
    me = bpy.data.meshes.new("m"); bm.to_mesh(me); bm.free()
    for p in me.polygons: p.use_smooth = False
    o = bpy.data.objects.new("o", me); bpy.context.collection.objects.link(o); P.append(o)

def cell(i): return ((i % 4) * 32, (i // 4) * 32, (i % 4) * 32 + 32, (i // 4) * 32 + 32)
WOOD, DWOOD, RUST, MATT, BLANKET, CRATE, BULB, BLACK, STEEL, PIPE, HAZARD, TALLY, LAMP = (cell(i) for i in (0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 11, 12, 14))
HX, HY, H, T = 3.6, 2.6, 2.6, 0.3

reset()
slab((-HX - T, -HY - T, 0), (-HX, HY + T, H + T), 1.5)         # zadní zeď (u výtahu)
slab((HX, -HY - T, 0), (HX + T, HY + T, H + T), 1.5)           # přední zeď (u klece)
slab((-HX, -HY - T, 0), (HX, -HY, H + T), 1.5)
slab((-HX, HY, 0), (HX, HY + T, H + T), 1.5)
slab((-HX - T, -HY - T, H), (HX + T, HY + T, H + T), 1.5)      # strop
export("SM_Cellar_Walls")
reset()
slab((-HX - T, -HY - T, -0.3), (HX + T, HY + T, 0.0), 1.2)
export("SM_Cellar_Floor")

reset()
# klec 2,0 x 2,2 x 2,2 m uprostřed vzadu: sloupky, rámy, pruty každých 0,2 m, dveře s visacím zámkem na straně k výtahu
CX0, CX1, CY, CH = 1.2, 3.2, 1.1, 2.2
for x in (CX0, CX1):
    for y in (-CY, CY): tbox(*B(x, y, CH / 2, 0.09, 0.09, CH), STEEL)
for z in (0.04, CH):
    for y in (-CY, CY): tbox(*B((CX0 + CX1) / 2, y, z, CX1 - CX0, 0.06, 0.06), STEEL)
    for x in (CX0, CX1): tbox(*B(x, 0, z, 0.06, 2 * CY, 0.06), STEEL)
for k in range(1, 10):                                          # pruty po ose x (stěny y = +-CY)
    x = CX0 + k * (CX1 - CX0) / 10
    for y in (-CY, CY): tbox(*B(x, y, CH / 2, 0.04, 0.04, CH), STEEL)
for k in range(1, 11):                                          # pruty po ose y (stěny x = CX0, CX1)
    y = -CY + k * 2 * CY / 11
    for x in (CX0, CX1): tbox(*B(x, y, CH / 2, 0.04, 0.04, CH), STEEL)
for k in range(1, 10):                                          # strop klece
    tbox(*B(CX0 + k * (CX1 - CX0) / 10, 0, CH, 0.04, 2 * CY, 0.04), STEEL)
tbox(*B(CX0 - 0.04, 0.45, 1.0, 0.1, 0.12, 0.16), RUST)         # visací zámek
tbox(*B(CX0, 0.0, 1.0, 0.05, 0.1, 0.05), STEEL)
# postel v kleci: rám, matrace, deka
for dx in (-0.35, 0.35):
    for dy in (-0.85, 0.85): tbox(*B(2.7 + dx, 0.5 + dy, 0.18, 0.06, 0.06, 0.36), DWOOD)
tbox(*B(2.7, 0.5, 0.38, 0.84, 1.9, 0.06), DWOOD)
tbox(*B(2.7, 0.5, 0.45, 0.8, 1.86, 0.1), MATT)
tbox(*B(2.7, 0.8, 0.52, 0.82, 1.1, 0.06), BLANKET)
tbox(*B(1.6, -0.75, 0.15, 0.3, 0.3, 0.3), RUST)                # kbelík
# mimo klec: židle, bedny, trubky, tabule, žárovka, lampa
tbox(*B(0.1, -0.9, 0.46, 0.45, 0.45, 0.05), DWOOD)             # sedák
for dx in (-0.2, 0.2):
    for dy in (-0.2, 0.2): tbox(*B(0.1 + dx, -0.9 + dy, 0.22, 0.05, 0.05, 0.44), DWOOD)
tbox(*B(-0.1, -0.9, 0.75, 0.05, 0.45, 0.5), DWOOD)             # opěradlo
for (x, y, z, s) in ((-1.4, 2.1, 0.3, 0.6), (-0.7, 2.15, 0.25, 0.5), (-1.4, 2.1, 0.9, 0.55), (2.6, -2.1, 0.35, 0.7)):
    tbox(*B(x, y, z, s, s, s), CRATE)
for y in (-2.4, 2.4): tbox(*B(0, y, 2.45, 7.0, 0.14, 0.14), PIPE)   # trubky pod stropem
tbox(*B(3.4, 2.4, 1.3, 0.16, 0.16, 2.6), PIPE)                  # svislá trubka v rohu
tbox(*B(3.56, 0.0, 1.5, 0.04, 1.5, 1.0), TALLY)                # prkno s čárkami (počítané dny) na přední zdi
tbox(*B(3.54, 0.0, 1.5, 0.02, 1.6, 1.1), DWOOD)
tbox(*B(0.0, 0.0, 2.52, 0.03, 0.03, 0.15), BLACK)              # kabel žárovky
tbox(*B(0.0, 0.0, 2.38, 0.1, 0.1, 0.13), BULB)                 # holá žárovka
tbox(*B(CX0 - 0.15, 0.0, 2.45, 0.12, 0.3, 0.1), LAMP)          # modrá signálka nad klecí
export("SM_Cellar_Props")
