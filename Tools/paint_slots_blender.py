# Blender: malovaný bake (Tools/paint_bake.py) pro modely s více materiálovými sloty (hnízda, Bellwether). Barva plochy podle
# jména slotu (COL), svítící sloty (GLOW) se zapečou i do masky T_<X>_E.png (barva svitu, hra ji násobí a nechá pulzovat),
# sloty v KEEP zůstanou jako samostatný materiál (průsvitná blána, hvězdy v obličeji...). Výstup SM_<X>.fbx: slot „Painted“ + KEEP.
# Spuštění: LUNAR_OUT=<složka> PAINT=SM_A,SM_B python3 paint_slots_blender.py ; import: Tools/import_painted.py
import bpy, os, sys, math
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); import paint_bake
ART = os.environ.get("LUNAR_ART") or os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Art"))
OUT = os.environ.get("LUNAR_OUT", ART)
COL = {"Chitin": (0.13, 0.12, 0.15), "Bone": (0.64, 0.58, 0.46), "Web": (0.8, 0.8, 0.82), "Glow": (1.0, 0.66, 0.22), "Flesh": (0.38, 0.06, 0.07),
       "Egg": (0.78, 0.58, 0.22), "Prey": (1.0, 0.4, 0.06), "Rock": (0.36, 0.35, 0.33), "Regolith": (0.3, 0.29, 0.28), "Sheet": (0.7, 0.72, 0.75),
       "Skin": (0.55, 0.52, 0.47), "Rag": (0.09, 0.08, 0.08), "Void": (0.0, 0.0, 0.0), "Star": (0.8, 0.9, 1.0), "Warn": (1.0, 0.1, 0.05),
       "Metal": (0.4, 0.42, 0.45), "Red": (0.8, 0.08, 0.05),
       "Cap": (0.42, 0.85, 0.3), "Stem": (0.82, 0.76, 0.6), "Eye": (0.01, 0.008, 0.006)}
GLOW = {"Glow": (1.0, 0.55, 0.12), "Egg": (0.9, 0.5, 0.1), "Warn": (1.0, 0.05, 0.02)}
KEEP = ("Sheet", "Regolith", "Star", "Void")

def key(n, table): return next((k for k in table if k in n), None)

def paint(name):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=os.path.join(ART, name + ".fbx"))
    objs = [o for o in bpy.context.scene.objects if o.type == 'MESH']
    bpy.ops.object.select_all(action='DESELECT')
    for o in objs: o.select_set(True)
    bpy.context.view_layer.objects.active = objs[0]
    if len(objs) > 1: bpy.ops.object.join()
    o = bpy.context.object; bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    names = [sl.material.name if sl.material else "" for sl in o.material_slots]
    for i, sn in enumerate(names):   # barevný materiál se špínou podle slotu
        c = COL.get(key(sn, COL), (0.5, 0.5, 0.5))
        m = bpy.data.materials.new("C%d" % i); m.use_nodes = True; nt = m.node_tree; N = nt.nodes
        nz = N.new("ShaderNodeTexNoise"); nz.inputs["Scale"].default_value = 7.0; nz.inputs["Detail"].default_value = 5.0
        rp = N.new("ShaderNodeValToRGB"); rp.color_ramp.elements[0].position = 0.38; rp.color_ramp.elements[0].color = (c[0] * 0.55, c[1] * 0.55, c[2] * 0.55, 1)
        rp.color_ramp.elements[1].position = 0.7; rp.color_ramp.elements[1].color = (*c, 1)
        nt.links.new(nz.outputs["Fac"], rp.inputs["Fac"]); nt.links.new(rp.outputs["Color"], N["Principled BSDF"].inputs["Base Color"])
        m["slot"] = sn
        o.material_slots[i].material = m
    for u in list(o.data.uv_layers): o.data.uv_layers.remove(u)
    o.data.uv_layers.active = o.data.uv_layers.new(name="T")
    bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT'); bpy.ops.uv.smart_project(angle_limit=math.radians(60), island_margin=0.015); bpy.ops.object.mode_set(mode='OBJECT')
    res = 1024 if len(o.data.polygons) > 6000 else 512
    img = bpy.data.images.new("T_" + name[3:], res, res)
    for sl in o.material_slots:
        t = sl.material.node_tree.nodes.new("ShaderNodeTexImage"); t.image = img; sl.material.node_tree.nodes.active = t
    sc = bpy.context.scene; sc.render.engine = 'CYCLES'; sc.cycles.device = 'CPU'; sc.cycles.samples = 24; sc.render.bake.margin = 3
    sc.render.bake.use_pass_direct = sc.render.bake.use_pass_indirect = False; sc.render.bake.use_pass_color = True
    bpy.ops.object.select_all(action='DESELECT'); o.select_set(True); bpy.context.view_layer.objects.active = o
    bpy.ops.object.bake(type='DIFFUSE'); col = np.array(img.pixels[:]).reshape(-1, 4).copy()
    bpy.ops.object.bake(type='AO'); ao = np.array(img.pixels[:]).reshape(-1, 4)[:, :1].copy()
    col = paint_bake.shade(o, img, col, ao)
    img.pixels[:] = col.ravel(); img.filepath_raw = os.path.join(OUT, "T_%s.png" % name[3:]); img.file_format = 'PNG'; img.save()
    slots = [sl.material["slot"] for sl in o.material_slots]
    if any(key(s, GLOW) for s in slots):   # maska svitu v barvě svitu
        eimg = bpy.data.images.new("E", res, res)
        saved = [sl.material for sl in o.material_slots]
        for i, s in enumerate(slots):
            g = GLOW.get(key(s, GLOW), (0, 0, 0))
            m = bpy.data.materials.new("E%d" % i); m.use_nodes = True; tn = m.node_tree; N = tn.nodes
            for x in list(N): N.remove(x)
            out = N.new("ShaderNodeOutputMaterial"); em = N.new("ShaderNodeEmission"); em.inputs["Color"].default_value = (*g, 1)
            tn.links.new(em.outputs[0], out.inputs["Surface"]); t = N.new("ShaderNodeTexImage"); t.image = eimg; N.active = t
            o.material_slots[i].material = m
        bpy.ops.object.bake(type='EMIT')
        eimg.filepath_raw = os.path.join(OUT, "T_%s_E.png" % name[3:]); eimg.file_format = 'PNG'; eimg.save()
        for sl, m in zip(o.material_slots, saved): sl.material = m
    # výsledné sloty: Painted + zachované (KEEP)
    keep = [k for k in KEEP if any(k in s for s in slots)]
    idx = [1 + keep.index(key(s, KEEP)) if key(s, KEEP) in keep else 0 for s in slots]
    for p in o.data.polygons: p.material_index = idx[p.material_index]
    o.data.materials.clear()
    o.data.materials.append(bpy.data.materials.new("Painted"))
    for k in keep: o.data.materials.append(bpy.data.materials.new(k))
    o.name = name
    bpy.ops.object.select_all(action='DESELECT'); o.select_set(True)
    bpy.ops.export_scene.fbx(filepath=os.path.join(OUT, name + ".fbx"), use_selection=True, mesh_smooth_type='FACE', colors_type='LINEAR')
    print("MODEL_OK", name, len(o.data.polygons), res, keep)

for n in os.environ.get("PAINT", "").split(","):
    if n: paint(n.strip())
