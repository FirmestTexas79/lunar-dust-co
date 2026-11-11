# Unreal: importuje zvuky (WAV z ElevenLabs, zpracované: výběr varianty, ladění tónu, smyčky, hlasitost) do /Game/Audio.
# *_Loop a music_* dostanou bLooping. Složka s WAV: env LUNAR_AUDIO (výchozí C:\dev\audio_wav).
#   "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" MyProject.uproject -run=pythonscript -script="Tools/import_audio.py"
import unreal, os, glob

SRC = os.environ.get("LUNAR_AUDIO", r"C:\dev\audio_wav")
DEST = "/Game/Audio"
files = sorted(glob.glob(os.path.join(SRC, "*.wav")))
tasks = []
for f in files:
    t = unreal.AssetImportTask()
    t.filename = f
    t.destination_path = DEST
    t.destination_name = os.path.splitext(os.path.basename(f))[0]
    t.automated = True; t.replace_existing = True; t.save = True
    tasks.append(t)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
for f in files:
    n = os.path.splitext(os.path.basename(f))[0]
    w = unreal.load_asset(f"{DEST}/{n}")
    if w and (n.endswith("_Loop") or n.startswith("music_")):
        w.set_editor_property("looping", True)
        unreal.EditorAssetLibrary.save_loaded_asset(w)
    unreal.log(f"Lunar audio {n}: {'ok' if w else 'MISSING'}")
