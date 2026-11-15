# Blender: styl Queen's Domain pro starší paletové modely (M_Palette). Načte Art/SM_<X>.fbx, barvu vezme z T_Palette.png
# přes původní UV, a zapeče ji do vlastní textury T_<X> s malovaným stínem (tvrdě stupňovaný AO, světlé hrany, světlo shora,
# skvrny), nové UV. Import potom import_dig.py (LUNAR_ONLY). Spuštění: LUNAR_OUT=<složka> REPAINT=SM_A,SM_B python3 repaint_palette_blender.py
import bpy, os, math
import numpy as np
ART = os.environ.get("LUNAR_ART") or os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Art"))
OUT = os.environ.get("LUNAR_OUT", ART)
BIG = {"SM_Wpn_Crowbar", "SM_Wpn_Pistol", "SM_Wpn_Rifle", "SM_Garage", "SM_Airlock", "SM_Nest_Hive", "SM_Nest_Throne", "SM_Nest_Gate", "SM_Nest_Spire", "SM_TowerHeavy_Base", "SM_Vending"}

SLOT = {"GunWhite": (0.72, 0.72, 0.68), "GunMetal": (0.3, 0.31, 0.33), "GunRust": (0.17, 0.13, 0.1), "Prey": (1.0, 0.4, 0.06),
        "Chitin": (0.08, 0.07, 0.07), "Glow": (0.6, 1.0, 0.5), "Star": (0.9, 0.85, 1.0)}

def repaint(name):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=os.path.join(ART, name + ".fbx"))
    objs = [o for o in bpy.context.scene.objects if o.type == 'MESH']
    bpy.ops.object.select_all(action='DESELECT')
    for o in objs: o.select_set(True)
    bpy.context.view_layer.objects.active = objs[0]
    if len(objs) > 1: bpy.ops.object.join()
    o = bpy.context.object
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    src_uv = o.data.uv_layers[0].name
    pal = bpy.data.images.load(os.path.join(ART, "T_Palette.png"))
    m = bpy.data.materials.new("P"); m.use_nodes = True; nt = m.node_tree; N = nt.nodes
    b = N["Principled BSDF"]
    uvn = N.new("ShaderNodeUVMap"); uvn.uv_map = src_uv
    pt = N.new("ShaderNodeTexImage"); pt.image = pal; pt.interpolation = 'Closest'
    nt.links.new(uvn.outputs[0], pt.inputs[0])
    nz = N.new("ShaderNodeTexNoise"); nz.inputs["Scale"].default_value = 9.0; nz.inputs["Detail"].default_value = 5.0   # skvrny a špína
    rp = N.new("ShaderNodeValToRGB"); rp.color_ramp.elements[0].position = 0.38; rp.color_ramp.elements[0].color = (0.62, 0.58, 0.54, 1); rp.color_ramp.elements[1].position = 0.7
    nt.links.new(nz.outputs["Fac"], rp.inputs["Fac"])
    mx = N.new("ShaderNodeMix"); mx.data_type = 'RGBA'; mx.blend_type = 'MULTIPLY'; mx.inputs["Factor"].default_value = 1.0
    nt.links.new(pt.outputs["Color"], mx.inputs[6]); nt.links.new(rp.outputs["Color"], mx.inputs[7])
    nt.links.new(mx.outputs[2], b.inputs["Base Color"])
    slots = [sl.material.name if sl.material else "" for sl in o.material_slots]
    if any("Palette" in n for n in slots) or not slots:
        o.data.materials.clear(); o.data.materials.append(m)
    else:   # vícebarevný model (zbraně): barva podle jména slotu, stejná špína
        for i, sn in enumerate(slots):
            col = next((c for k, c in SLOT.items() if k in sn), (0.6, 0.6, 0.6))
            mm = m.copy(); n2 = mm.node_tree.nodes
            n2.remove(next(x for x in n2 if x.type == 'TEX_IMAGE'))
            rgb = n2.new("ShaderNodeRGB"); rgb.outputs[0].default_value = (*col, 1)
            mix = next(x for x in n2 if x.type == 'MIX'); mm.node_tree.links.new(rgb.outputs[0], mix.inputs[6])
            o.material_slots[i].material = mm
    t = o.data.uv_layers.new(name="T"); o.data.uv_layers.active = t
    bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT'); bpy.ops.uv.smart_project(angle_limit=math.radians(60), island_margin=0.02); bpy.ops.object.mode_set(mode='OBJECT')
    res = 512 if name in BIG else 256
    img = bpy.data.images.new("T_" + name[3:], res, res)
    for sl in o.material_slots:
        ti = sl.material.node_tree.nodes.new("ShaderNodeTexImage"); ti.image = img; sl.material.node_tree.nodes.active = ti
    sc = bpy.context.scene; sc.render.engine = 'CYCLES'; sc.cycles.device = 'CPU'; sc.cycles.samples = 24; sc.render.bake.margin = 2
    sc.render.bake.use_pass_direct = sc.render.bake.use_pass_indirect = False; sc.render.bake.use_pass_color = True
    bpy.ops.object.select_all(action='DESELECT'); o.select_set(True); bpy.context.view_layer.objects.active = o
    bpy.ops.object.bake(type='DIFFUSE')
    col = np.array(img.pixels[:]).reshape(-1, 4).copy()
    bpy.ops.object.bake(type='AO'); ao = np.array(img.pixels[:]).reshape(-1, 4)[:, :1].copy()
    tmp = bpy.data.materials.new("PaintPass"); tmp.use_nodes = True; tn = tmp.node_tree; TN = tn.nodes
    for x in list(TN): TN.remove(x)
    outn = TN.new("ShaderNodeOutputMaterial"); em = TN.new("ShaderNodeEmission"); tn.links.new(em.outputs[0], outn.inputs["Surface"])
    aoi = TN.new("ShaderNodeAmbientOcclusion"); aoi.inside = True; aoi.inputs["Distance"].default_value = 0.03; aoi.samples = 16
    geo = TN.new("ShaderNodeNewGeometry"); sep = TN.new("ShaderNodeSeparateXYZ"); tn.links.new(geo.outputs["Normal"], sep.inputs[0])
    cmb = TN.new("ShaderNodeCombineXYZ"); tn.links.new(aoi.outputs["AO"], cmb.inputs[0]); tn.links.new(sep.outputs["Z"], cmb.inputs[1])
    tn.links.new(cmb.outputs[0], em.inputs["Color"])
    t2 = TN.new("ShaderNodeTexImage"); t2.image = img; TN.active = t2
    for sl in o.material_slots: sl.material = tmp
    bpy.ops.object.bake(type='EMIT')
    ex = np.array(img.pixels[:]).reshape(-1, 4)
    edge = np.clip((0.97 - ex[:, :1]) / 0.3, 0, 1); top = ex[:, 1:2]
    step = np.where(ao < 0.45, 0.28, np.where(ao < 0.72, 0.62, 1.0))
    col[:, :3] = np.clip(col[:, :3] * step * (0.72 + 0.42 * (top * 0.5 + 0.5)) * 1.12 + edge * 0.32 * (col[:, :3] + 0.2), 0, 1)
    img.pixels[:] = col.ravel()
    img.filepath_raw = os.path.join(OUT, "T_%s.png" % name[3:]); img.file_format = 'PNG'; img.save()
    o.data.uv_layers.remove(o.data.uv_layers[src_uv])
    fm = bpy.data.materials.new("M_" + name[3:]); o.data.materials.clear(); o.data.materials.append(fm)
    for p in o.data.polygons: p.material_index = 0
    o.name = name
    bpy.ops.object.select_all(action='DESELECT'); o.select_set(True)
    bpy.ops.export_scene.fbx(filepath=os.path.join(OUT, name + ".fbx"), use_selection=True, mesh_smooth_type='FACE')
    print("MODEL_OK", name, len(o.data.polygons), res)

for n in os.environ.get("REPAINT", "").split(","):
    if n: repaint(n.strip())
