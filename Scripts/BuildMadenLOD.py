# Coarser steps of the maggot of the mass for the distance (Boris 02.12.2026: the bodies are only single maggots, thousands
# of them). LOD 1 has 12 x 6 segments, LOD 2 6 x 4, made by Tools/Maden/wurm_modell.py. Needs the full editor (the
# commandlet has no Static Mesh Editor Subsystem); it quits when done:
#   UnrealEditor.exe Vael.uproject -ExecutePythonScript="C:/Projekte/Vael/Scripts/BuildMadenLOD.py" -unattended -nosplash
import unreal

MESH = "/Game/Vael/Kreaturen/Eisenschlund/Maden/SM_Madenstrang"
SOURCE = "C:/Projekte/Vael_Quellen/Made/04_export/SM_Madenstrang_LOD{}.fbx"

mesh = unreal.load_asset(MESH)
editor = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
slots = list(mesh.get_editor_property("static_materials"))
for lod in (1, 2):
    unreal.log_warning("[BuildMadenLOD] LOD {}: {}".format(lod, editor.import_lod(mesh, lod, SOURCE.format(lod))))
mesh.set_editor_property("static_materials", slots)
# seen small on screen the coarse ones take over
editor.set_lod_screen_sizes(mesh, [1.0, 0.05, 0.015]) if hasattr(editor, "set_lod_screen_sizes") else None
unreal.log_warning("[BuildMadenLOD] screen sizes {}".format(editor.get_lod_screen_sizes(mesh)))
unreal.EditorAssetLibrary.save_loaded_asset(mesh, False)
unreal.SystemLibrary.quit_editor()
