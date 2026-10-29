# Unreal: imports the FBX models of make_models_v3_blender.py from ../Art into /Game/Art/Meshes (replacing the old ones) and sets M_Palette.
# Run from the project folder (SM_Depot_* come from make_models_v4_blender.py):
#   "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" MyProject.uproject -run=pythonscript -script="Tools/import_models_v3.py"
import unreal, os

NAMES = ["SM_HandDrill", "SM_DroneTerminal", "SM_Belt", "SM_Press", "SM_Arrow", "SM_Astronaut", "SM_ArmFP",
         "SM_Prop_Tank", "SM_Prop_BottleRack", "SM_Prop_Fan", "SM_Prop_Generator", "SM_Prop_Pipes", "SM_Prop_Vent", "SM_Depot_1", "SM_Depot_2", "SM_Depot_3", "SM_BeltCurveL", "SM_BeltCurveR", "SM_Sweeper", "SM_Garage",
         # konec hry (make_finale_blender.py): barvy dává hra
         "SM_Fin_Pedestal", "SM_Fin_Button", "SM_Fin_Crater", "SM_Roadster_Body", "SM_Roadster_Trim", "SM_Roadster_Chrome", "SM_Roadster_Shield",
         "SM_Roadster_Glass", "SM_Roadster_DoorL", "SM_Puppet_Shirt", "SM_Puppet_Pants", "SM_Puppet_Skin", "SM_Puppet_Head", "SM_Puppet_Hair", "SM_Puppet_Eyes", "SM_Puppet_Mouth"]
_only = os.environ.get("LUNAR_ONLY")  # např. SM_Belt,SM_BeltCurveL,SM_BeltCurveR = importuj jen tyto
if _only: NAMES = [n for n in NAMES if n in _only.split(",")]
ART = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Art"))
DEST = "/Game/Art/Meshes"

mat = unreal.load_asset("/Game/Art/Materials/M_Palette")
tasks = []
for n in NAMES:
    t = unreal.AssetImportTask()
    t.filename = os.path.join(ART, n + ".fbx")
    t.destination_path = DEST
    t.destination_name = n
    t.automated = True; t.replace_existing = True; t.save = True
    o = unreal.FbxImportUI()
    o.set_editor_property("import_mesh", True)
    o.set_editor_property("import_materials", False)
    o.set_editor_property("import_textures", False)
    o.set_editor_property("import_as_skeletal", False)
    o.static_mesh_import_data.set_editor_property("combine_meshes", True)
    t.options = o
    tasks.append(t)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
for n in NAMES:
    m = unreal.load_asset(f"{DEST}/{n}")
    if m and mat:
        m.set_material(0, mat)
        unreal.EditorAssetLibrary.save_loaded_asset(m)
    unreal.log(f"Lunar import {n}: {'ok' if m else 'MISSING'}")
