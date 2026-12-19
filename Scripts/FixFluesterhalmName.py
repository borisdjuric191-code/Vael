# Boris 2026-12-17: the shadow name of DA_Pflanze_Windhalm was stored garbled ("FlÃ¼sterhalm", UTF-8 read as Latin-1).
# Sets it to "Flüsterhalm" again, like FixRussroseName.py. Run with the editor closed:
#   UnrealEditor-Cmd.exe Vael.uproject -run=pythonscript -script="C:/Projekte/Vael/Scripts/FixFluesterhalmName.py"

import unreal

PATH = "/Game/Vael/Characters/Floromant/Pflanzen/DA_Pflanze_Windhalm"

data = unreal.load_asset(PATH)
data.set_editor_property("shadow_name", unreal.Text("Fl\u00fcsterhalm"))
unreal.EditorAssetLibrary.save_loaded_asset(data, False)
unreal.log_warning("[FixFluesterhalmName] shadow name now " + repr(str(unreal.load_asset(PATH).get_editor_property("shadow_name"))))
