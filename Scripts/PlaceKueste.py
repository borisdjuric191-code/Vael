# Places the coast scenery (Boris 09.12.2026) from Scripts/Data/Welt/Welt_Kueste.json (Tools/Welt/kuesten_kulisse.py) into
# L_Vael, like PlaceBodenDetail.py: one actor per 128 m cell with an instanced mesh per piece (VaelWorldBuilder.spawn_instance_cell).
# Idempotent: everything carries the tag VaelKuesteKulisse and goes first on the next run.
# The cave pieces get a rock colour per coast, new material instances MI_KU_Fels_<Kind> of the cave rock (M_HK_FelsRelief).
# Big rocks (boulders, sea stacks) block, small things have no collision.
#   UnrealEditor-Cmd.exe Vael.uproject -run=pythonscript -script="C:/Projekte/Vael/Scripts/PlaceKueste.py" -unattended
import json
import math
import os

import unreal

DATA = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "Scripts", "Data", "Welt")
LEVEL = "/Game/Vael/Maps/L_Vael"
TAG = "VaelKuesteKulisse"
PARTS = "/Game/Vael/Maps/Hoehlen/Teile"
FOLDER = "/Game/Vael/Welt/Strand"
M = 100.0
CELL = 128.0
# black ash sand and lava, grey-brown Maul gravel, dark moist Wurzelforst stone, cold grey Sturmzinnen shingle
COLOURS = {"Asche": (0.05, 0.047, 0.045), "Geroell": (0.40, 0.38, 0.35), "Watt": (0.28, 0.26, 0.21), "Bucht": (0.38, 0.40, 0.43)}
BLOCKING = ("Nadel", "Brocken", "Fels_", "Haufen")

actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
assets = unreal.EditorAssetLibrary
library = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()


def log(message):
    unreal.log_warning("[PlaceKueste] " + message)


def rock(kind):
    name = "MI_KU_Fels_" + kind
    path = "{}/{}".format(FOLDER, name)
    instance = unreal.load_asset(path) if assets.does_asset_exist(path) else \
        tools.create_asset(name, FOLDER, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    library.set_material_instance_parent(instance, unreal.load_asset(PARTS + "/M_HK_FelsRelief"))
    c = COLOURS[kind]
    library.set_material_instance_vector_parameter_value(instance, "FelsFarbe", unreal.LinearColor(c[0], c[1], c[2], 1.0))
    assets.save_loaded_asset(instance, False)
    return instance


def main():
    plan = json.load(open(os.path.join(DATA, "Welt_Kueste.json"), encoding="utf-8"))
    if not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).load_level(LEVEL):
        log("could not load " + LEVEL)
        return
    descs = unreal.WorldPartitionBlueprintLibrary.get_actor_descs()
    unreal.WorldPartitionBlueprintLibrary.load_actors([d.guid for d in descs])
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    old = [a for a in actors.get_all_level_actors() if unreal.Name(TAG) in a.get_editor_property("tags")]
    for actor in old:
        actors.destroy_actor(actor)
    log("{} actors of the last run removed".format(len(old)))

    rocks = {kind: rock(kind) for kind in COLOURS}
    meshes = {}
    for name, info in plan["meshes"].items():
        mesh = unreal.load_asset(info["mesh"])
        if mesh is None:
            log("missing mesh " + info["mesh"])
            continue
        box = mesh.get_bounding_box()
        foot = unreal.Vector((box.min.x + box.max.x) * 0.5, (box.min.y + box.max.y) * 0.5, box.min.z)
        fixed = [unreal.load_asset(m) for m in info["materials"]]
        meshes[name] = (mesh, fixed, foot, info, len(mesh.get_editor_property("static_materials")))

    cells = {}
    for name, kind, x, y, z, yaw, nx, ny, nz, scale in plan["teile"]:
        if name not in meshes:
            continue
        mesh, fixed, foot, info, slots = meshes[name]
        forward = unreal.Vector(math.cos(math.radians(yaw)), math.sin(math.radians(yaw)), 0.0)
        rotation = unreal.MathLibrary.make_rot_from_zx(unreal.Vector(nx, ny, nz), forward) if nz < 0.9999 else unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw)
        offset = unreal.MathLibrary.greater_greater_vector_rotator(unreal.Vector(foot.x * scale, foot.y * scale, foot.z * scale), rotation)
        transform = unreal.Transform(unreal.Vector(x * M, y * M, z * M) - offset, rotation, unreal.Vector(scale, scale, scale))
        key = (int(x // CELL), int(y // CELL))
        cells.setdefault(key, {}).setdefault((name, kind if info["tinted"] else ""), []).append(transform)

    count = 0
    for (cx, cy), by_mesh in cells.items():
        batches = []
        for (name, kind), transforms in by_mesh.items():
            mesh, fixed, _, info, slots = meshes[name]
            batch = unreal.VaelInstanceBatch()
            batch.set_editor_property("mesh", mesh)
            if fixed:
                batch.set_editor_property("materials", fixed)
            elif kind:
                batch.set_editor_property("materials", [rocks[kind]] * max(1, slots))
            batch.set_editor_property("transforms", transforms)
            batch.set_editor_property("collision", name.startswith(BLOCKING))
            batch.set_editor_property("cull_distance", info["cull"])
            batches.append(batch)
            count += len(transforms)
        origin = unreal.Vector((cx + 0.5) * CELL * M, (cy + 0.5) * CELL * M, 0.0)
        unreal.VaelWorldBuilder.spawn_instance_cell(world, origin, batches, unreal.Name(TAG), "Kueste/Kulisse", "Kueste {}_{}".format(cx, cy))
    unreal.EditorLoadingAndSavingUtils.save_map(world, LEVEL)
    unreal.EditorLoadingAndSavingUtils.save_dirty_packages(False, True)
    log("{} pieces in {} cells".format(count, len(cells)))


main()
