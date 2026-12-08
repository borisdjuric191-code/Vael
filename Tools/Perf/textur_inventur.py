# Inventory of all Texture2D under /Game: size, LOD group, max size, streaming. Writes Saved/textur_inventur.csv
import unreal, csv
reg = unreal.AssetRegistryHelpers.get_asset_registry()
flt = unreal.ARFilter(class_paths=[unreal.TopLevelAssetPath("/Script/Engine","Texture2D")], package_paths=["/Game"], recursive_paths=True)
assets = reg.get_assets(flt)
out = unreal.Paths.project_saved_dir() + "textur_inventur.csv"
rows = []
for a in assets:
    p = str(a.package_name)
    try:
        t = unreal.EditorAssetLibrary.load_asset(p)
    except Exception:
        continue
    if not t: continue
    w = t.blueprint_get_size_x(); h = t.blueprint_get_size_y()
    rows.append([p, w, h, str(t.get_editor_property("lod_group")), t.get_editor_property("max_texture_size"),
                 t.get_editor_property("never_stream"), str(t.get_editor_property("compression_settings")),
                 t.get_editor_property("lod_bias"), str(t.get_editor_property("mip_gen_settings"))])
with open(out, "w", newline="") as f:
    wr = csv.writer(f); wr.writerow(["path","w","h","lodgroup","maxsize","neverstream","compression","lodbias","mipgen"]); wr.writerows(rows)
unreal.log_warning("TEXTUR_INVENTUR %d -> %s" % (len(rows), out))
