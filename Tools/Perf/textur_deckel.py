# Caps texture sizes that never show on screen anyway (Boris 2026-12-08: video memory exhausted):
# every texture above 4096 gets max 4096; the distant-tree impostor atlases (BlackAlder) get max 2048.
import unreal, csv
src = unreal.Paths.project_saved_dir() + "textur_inventur.csv"
n = 0
for x in csv.DictReader(open(src)):
    w, h = int(x["w"]), int(x["h"])
    path = x["path"]
    cap = 2048 if "/BlackAlder/Textures/Impostor/" in path else (4096 if max(w, h) > 4096 else 0)
    if not cap or max(w, h) <= cap:
        continue
    t = unreal.EditorAssetLibrary.load_asset(path)
    if not t or t.get_editor_property("max_texture_size") == cap:
        continue
    t.set_editor_property("max_texture_size", cap)
    unreal.EditorAssetLibrary.save_loaded_asset(t, only_if_is_dirty=False)
    n += 1
unreal.log_warning("TEXTUR_DECKEL %d Texturen begrenzt" % n)
