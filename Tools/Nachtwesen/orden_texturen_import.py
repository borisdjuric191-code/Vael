"""Re-imports the fixed base colours of the Orden figures (orden_texturen.py) over the existing textures. Editor closed."""
import os
import unreal

QUELLEN = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))),
                       "Vael_Quellen", "Orden")
for figur in ("Pilger", "Prediger", "Narbenschwester", "Beichtvater", "Siegelwaechter", "Rauchtraeger", "Wachsmund"):
    name = "O_" + figur
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", os.path.join(QUELLEN, figur, "export", "T_%s_basecolor.png" % name))
    task.set_editor_property("destination_path", "/Game/Vael/Kreaturen/Orden/" + name)
    task.set_editor_property("destination_name", "T_%s_basecolor" % name)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("automated", True)
    task.set_editor_property("save", True)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    unreal.log_warning("[OrdenTex] %s neu" % name)
