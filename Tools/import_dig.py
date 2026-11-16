# Unreal: modely z make_dig_blender.py (MAGNET, vrak, urna, nálezy). Pro každý T_<n> (nejbližší pixel, bez mipmap), M_<n>, SM_<n>.
# Vrak má kolizi přímo z meshe (dovnitř se dá vejít). Spuštění: UnrealEditor-Cmd ... -run=pythonscript -script=Tools/import_dig.py
import unreal, os
ART = os.environ.get("LUNAR_DIG", os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Art")))
at = unreal.AssetToolsHelpers.get_asset_tools()
L = unreal.MaterialEditingLibrary
COMPLEX = ("Vault_Cave", "Vault_Shell", "Supply_Rocket", "Wreck_Module", "Wreck_Ring", "Wreck_Debris", "Wreck_Plate", "Wreck_Drift")
import sys
ONLY = os.environ.get("LUNAR_ONLY")
DONE = {}
for N in ("Tool_Magnet", "Wreck_Module", "Wreck_Ring", "Wreck_Debris", "Wreck_Plate", "Wreck_Drift", "DataModule", "Urn", "Dig_Box", "Leviathan", "Leviathan_Halo",
          "Pw_RTG", "Pw_Battery", "Pw_Refinery", "Pw_Reactor", "Pw_O2Tank", "Pw_Console", "Pw_Solar",
          "Suit_Locker", "Suit_Body", "SuitUp_Tank", "SuitUp_Battery", "SuitUp_Boots", "SuitUp_Visor", "SuitUp_Damp", "SuitUp_Armor", "Supply_Rocket", "Supply_Crate", "Supply_Lid",
          "Vault_Hole", "Vault_Cave", "Vault_Shell", "Vault_Ring0", "Vault_Ring1", "Vault_Ring2", "Vault_Ring3", "Vault_Core", "Vault_Crystal",
          "Vault_Book", "Vault_BookCover", "Vault_Rift", "Vault_TentSeg", "Vault_Eye", "Vault_Socket",
          "Shop_Tools", "Shop_Upgrade", "Shop_ArmA", "Shop_ArmB", "Shop_Lamp", "Receiver",
          "Leviathan_Head", "Leviathan_Jaw", "Leviathan_Seg", "Leviathan_Fin", "Leviathan_Tail",
          "HideLocker", "HideLockerDoor", "Locker", "LockerOpen", "LockerDoor",
          "Spider_Body", "Spider_Eyes", "Spider_SegA", "Spider_SegB", "Spider_SegC", "Queen_Body", "Queen_SegA", "Queen_SegB", "Queen_SegC",
          "Jumper_Body", "Jumper_SegA", "Jumper_SegB", "Jumper_SegC", "Lantern_Body", "Lantern_SegA", "Lantern_SegB", "Lantern_SegC",
          "TowerAgile_Base", "TowerAgile_Head", "TowerHeavy_Base", "TowerHeavy_Head", "Searchlight_Base", "Searchlight_Head", "AmmoDepot", "Chitin",
          "Vending", "WallDado", "Column", "WinFrame", "CageLamp", "PipeRun", "Deposit", "HoloTable", "Vent", "Airlock", "Sweeper", "Garage", "Wpn_Crowbar", "Wpn_Pistol", "Wpn_Rifle",
          "HideCrate", "HideRover", "Crew_Petr", "Crew_Mirek", "Crew_Lenka", "Crew_Tomas", "Scribe", "MeteorCracked", "Astronaut", "Astro_Torso", "Astro_ThighL", "Astro_ThighR", "Astro_ShinL", "Astro_ShinR", "Astro_ArmL", "Astro_ArmR", "Tool_Broom", "Canister", "MeteorShard", "MeteorShardCrystal", "DustPile"):
    if ONLY and N not in ONLY.split(","): continue
    TN = "Astronaut" if N.startswith("Astro_") else N   # díly astronauta pro chůzi sdílí texturu i materiál celého astronauta
    m = DONE.get(TN) if TN != N else None
    if m is None:
        t = unreal.AssetImportTask()
        t.filename = os.path.join(ART, "T_" + TN + ".png"); t.destination_path = "/Game/Art/Textures"; t.destination_name = "T_" + TN
        t.automated = True; t.replace_existing = True; t.save = True
        at.import_asset_tasks([t])
        tex = unreal.load_asset("/Game/Art/Textures/T_" + TN)
        tex.set_editor_property("filter", unreal.TextureFilter.TF_NEAREST)
        tex.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
        tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON)
        tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_PIXELS2D)
        unreal.EditorAssetLibrary.save_loaded_asset(tex)
        path = "/Game/Materials/M_" + TN
        if unreal.EditorAssetLibrary.does_asset_exist(path):
            unreal.EditorAssetLibrary.delete_asset(path)
        m = at.create_asset("M_" + TN, "/Game/Materials", unreal.Material, unreal.MaterialFactoryNew())
        s = L.create_material_expression(m, unreal.MaterialExpressionTextureSample, -400, 0)
        s.set_editor_property("texture", tex); s.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
        L.connect_material_property(s, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
        e = L.create_material_expression(m, unreal.MaterialExpressionMultiply, -150, 200); e.set_editor_property("const_b", 8.0 if N == "Spider_Eyes" else 0.3 if N.split("_")[0] in ("Spider", "Queen", "Jumper", "Lantern") else 0.65 if N.startswith("Leviathan") else 4.0 if N == "Vault_Crystal" else 0.35 if N == "Vault_Eye" else 0.1)   # bytost na noční obloze trochu svítí sama
        L.connect_material_expressions(s, "RGB", e, "A"); L.connect_material_property(e, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
        r = L.create_material_expression(m, unreal.MaterialExpressionConstant, -150, 350); r.set_editor_property("r", 0.12 if N in ("Vault_Rift", "Vault_TentSeg", "Vault_Socket", "Vault_Eye") else 0.95)
        L.connect_material_property(r, "", unreal.MaterialProperty.MP_ROUGHNESS)
        L.recompile_material(m); unreal.EditorAssetLibrary.save_asset(path)
        DONE[TN] = m
    n = "SM_" + N
    t = unreal.AssetImportTask()
    t.filename = os.path.join(ART, n + ".fbx"); t.destination_path = "/Game/Art/Meshes"; t.destination_name = n
    t.automated = True; t.replace_existing = True; t.save = True
    o = unreal.FbxImportUI()
    o.set_editor_property("import_mesh", True); o.set_editor_property("import_materials", False)
    o.set_editor_property("import_textures", False); o.set_editor_property("import_as_skeletal", False)
    o.static_mesh_import_data.set_editor_property("combine_meshes", True)
    o.static_mesh_import_data.set_editor_property("auto_generate_collision", N not in COMPLEX)
    t.options = o
    at.import_asset_tasks([t])
    mesh = unreal.load_asset("/Game/Art/Meshes/" + n)
    if mesh:
        mesh.set_material(0, m)
        if N in COMPLEX:
            bs = mesh.get_editor_property("body_setup")
            if bs: bs.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE); bs.set_editor_property("double_sided_geometry", True)
        unreal.EditorAssetLibrary.save_loaded_asset(mesh)
    unreal.log("Lunar import %s: %s" % (n, "ok" if mesh else "MISSING"))
