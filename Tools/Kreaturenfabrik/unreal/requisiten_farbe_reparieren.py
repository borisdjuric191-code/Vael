"""One-off repair (2026-12-07): vael_kreatur_import.textur_parameter did not know the prop route's colour map name
T_<Name>_Color_<id>, so every MI_<Name> under /Game/Vael/Requisiten had only its normal map and showed the engine's
default texture instead of its colours. Sets BaseColor on each such instance that lacks it.
  UnrealEditor-Cmd Vael.uproject -run=pythonscript -script="C:/Projekte/Vael/Tools/Kreaturenfabrik/unreal/requisiten_farbe_reparieren.py"
"""
import unreal

eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
WURZEL = "/Game/Vael/Requisiten"

repariert = []
for p in eal.list_assets(WURZEL, recursive=True):
    if not p.split(".")[-1].startswith("MI_"):
        continue
    mi = eal.load_asset(p)
    if not isinstance(mi, unreal.MaterialInstanceConstant):
        continue
    if any(str(t.parameter_info.name) == "BaseColor" for t in mi.get_editor_property("texture_parameter_values")):
        continue
    ordner = p.rsplit("/", 1)[0]
    farbe = None
    for q in eal.list_assets(ordner, recursive=False):
        n = q.split(".")[-1].lower()
        if n.startswith("t_") and "_color" in n and "normal" not in n:
            farbe = eal.load_asset(q)
            break
    if farbe is None:
        unreal.log("[Vael] keine Farbtextur bei " + p)
        continue
    mel.set_material_instance_texture_parameter_value(mi, "BaseColor", farbe)
    eal.save_asset(p.split(".")[0], only_if_is_dirty=False)
    repariert.append(p.split(".")[-1])
unreal.log("[Vael] BaseColor gesetzt (%d): %s" % (len(repariert), ", ".join(repariert)))
