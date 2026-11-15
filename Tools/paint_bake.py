# Společný „malovaný“ bake ve stylu Queen's Domain: k zapečené barvě (col) a AO (ao, sloupec 0..1) přidá tvrdě stupňovaný stín
# v záhybech, světlé hrany (AO zevnitř) a světlo shora. o = objekt s aktivním UV atlasu, img = obrázek, do kterého se peče.
import bpy
import numpy as np

def shade(o, img, col, ao):
    tmp = bpy.data.materials.new("PaintPass"); tmp.use_nodes = True; tn = tmp.node_tree; N = tn.nodes
    for x in list(N): N.remove(x)
    out = N.new("ShaderNodeOutputMaterial"); em = N.new("ShaderNodeEmission"); tn.links.new(em.outputs[0], out.inputs["Surface"])
    aoi = N.new("ShaderNodeAmbientOcclusion"); aoi.inside = True; aoi.inputs["Distance"].default_value = 0.03; aoi.samples = 16
    geo = N.new("ShaderNodeNewGeometry"); sep = N.new("ShaderNodeSeparateXYZ"); tn.links.new(geo.outputs["Normal"], sep.inputs[0])
    cmb = N.new("ShaderNodeCombineXYZ"); tn.links.new(aoi.outputs["AO"], cmb.inputs[0]); tn.links.new(sep.outputs["Z"], cmb.inputs[1])
    tn.links.new(cmb.outputs[0], em.inputs["Color"])
    t = N.new("ShaderNodeTexImage"); t.image = img; N.active = t
    saved = [sl.material for sl in o.material_slots]
    for sl in o.material_slots: sl.material = tmp
    bpy.ops.object.bake(type='EMIT')
    ex = np.array(img.pixels[:]).reshape(-1, 4)
    for sl, m in zip(o.material_slots, saved): sl.material = m
    edge = np.clip((0.97 - ex[:, :1]) / 0.3, 0, 1); top = ex[:, 1:2]
    step = np.where(ao < 0.45, 0.28, np.where(ao < 0.72, 0.62, 1.0))
    col[:, :3] = np.clip(col[:, :3] * step * (0.72 + 0.42 * (top * 0.5 + 0.5)) * 1.12 + edge * 0.32 * (col[:, :3] + 0.2), 0, 1)
    return col

def mask(o, img, slot_on):
    """Maska svitu: bílá na plochách, jejichž materiál splňuje slot_on(jméno slotu), jinde černá."""
    saved = [sl.material for sl in o.material_slots]
    mats = {}
    for i, sl in enumerate(o.material_slots):
        on = slot_on(saved[i].name if saved[i] else "")
        if on not in mats:
            m = bpy.data.materials.new("Mask%d" % on); m.use_nodes = True; tn = m.node_tree; N = tn.nodes
            for x in list(N): N.remove(x)
            out = N.new("ShaderNodeOutputMaterial"); em = N.new("ShaderNodeEmission"); em.inputs["Color"].default_value = (1, 1, 1, 1) if on else (0, 0, 0, 1)
            tn.links.new(em.outputs[0], out.inputs["Surface"]); t = N.new("ShaderNodeTexImage"); t.image = img; N.active = t
            mats[on] = m
        sl.material = mats[on]
    bpy.ops.object.bake(type='EMIT')
    for sl, m in zip(o.material_slots, saved): sl.material = m
