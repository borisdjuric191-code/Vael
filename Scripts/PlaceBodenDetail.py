# Places the ground detail of the open world (night goal 29.11. point 5) from Scripts/Data/Welt/Welt_Bodendetail.json
# (Tools/Welt/welt_bodendetail.py) into L_Vael: broken slabs, pebbles, rubble, rock noses and puddles of the cave kit,
# one actor per 128 m cell with an instanced mesh per piece (C++ VaelWorldBuilder.spawn_instance_cell, like
# FillAschenmark.py). Idempotent: everything carries the tag VaelBodenDetail and goes first on the next run.
#
# The rock gets its own material instances of the cave rock (M_HK_FelsRelief) in the colours of the land, new assets
# MI_WB_Fels_Aschenmark / MI_WB_Fels_Wurzelforst; the cave instances stay untouched. Nothing has collision.
#
#   UnrealEditor-Cmd.exe Vael.uproject -run=pythonscript -script="C:/Projekte/Vael/Scripts/PlaceBodenDetail.py" -EnablePlugins=PythonScriptPlugin -unattended

import json
import math
import os

import unreal

DATA = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "Scripts", "Data", "Welt")
LEVEL = "/Game/Vael/Maps/L_Vael"
TAG = "VaelBodenDetail"
PARTS = "/Game/Vael/Maps/Hoehlen/Teile"
FOLDER = "/Game/Vael/Welt/Bodendetail"
M = 100.0
CELL = 128.0
WF_FROM_X = 2014.0          # m: the Wurzelforst landscape begins here (WF_Welt.json ursprung_cm)
CULL = {"Kiesel": 7000.0, "Pfuetze": 9000.0, "Platte": 12000.0}
# colour of the rock per land: Aschenmark grey ash, slabs a little darker than the ground; Wurzelforst dark moist earth
COLOURS = {"Aschenmark": (0.30, 0.28, 0.26), "Wurzelforst": (0.36, 0.33, 0.26)}

actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
assets = unreal.EditorAssetLibrary
library = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()


def log(message):
    unreal.log_warning("[PlaceBodenDetail] " + message)


def rock(land):
    name = "MI_WB_Fels_" + land
    path = "{}/{}".format(FOLDER, name)
    instance = unreal.load_asset(path) if assets.does_asset_exist(path) else \
        tools.create_asset(name, FOLDER, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    library.set_material_instance_parent(instance, unreal.load_asset(PARTS + "/M_HK_FelsRelief"))
    c = COLOURS[land]
    library.set_material_instance_vector_parameter_value(instance, "FelsFarbe", unreal.LinearColor(c[0], c[1], c[2], 1.0))
    assets.save_loaded_asset(instance, False)
    return instance


def main():
    plan = json.load(open(os.path.join(DATA, "Welt_Bodendetail.json"), encoding="utf-8"))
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

    rocks = {land: rock(land) for land in COLOURS}
    meshes = {}
    for name, info in plan["meshes"].items():
        mesh = unreal.load_asset(info["mesh"])
        if mesh is None:
            log("missing mesh " + info["mesh"])
            continue
        box = mesh.get_bounding_box()
        foot = unreal.Vector((box.min.x + box.max.x) * 0.5, (box.min.y + box.max.y) * 0.5, box.min.z)
        fixed = [unreal.load_asset(m) for m in info["materials"]]
        meshes[name] = (mesh, fixed, foot, info["art"], len(mesh.get_editor_property("static_materials")))

    cells = {}
    for name, x, y, z, yaw, nx, ny, nz, scale in plan["teile"]:
        if name not in meshes:
            continue
        mesh, fixed, foot, art, slots = meshes[name]
        land = "Wurzelforst" if x >= WF_FROM_X else "Aschenmark"
        forward = unreal.Vector(math.cos(math.radians(yaw)), math.sin(math.radians(yaw)), 0.0)
        rotation = unreal.MathLibrary.make_rot_from_zx(unreal.Vector(nx, ny, nz), forward) if nz < 0.9999 else unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw)
        offset = unreal.MathLibrary.greater_greater_vector_rotator(unreal.Vector(foot.x * scale, foot.y * scale, foot.z * scale), rotation)
        transform = unreal.Transform(unreal.Vector(x * M, y * M, z * M) - offset, rotation, unreal.Vector(scale, scale, scale))
        key = (int(x // CELL), int(y // CELL))
        cells.setdefault(key, {}).setdefault((name, land), []).append(transform)

    count = 0
    for (cx, cy), by_mesh in cells.items():
        batches = []
        for (name, land), transforms in by_mesh.items():
            mesh, fixed, _, art, slots = meshes[name]
            batch = unreal.VaelInstanceBatch()
            batch.set_editor_property("mesh", mesh)
            batch.set_editor_property("materials", fixed if fixed else [rocks[land]] * max(1, slots))
            batch.set_editor_property("transforms", transforms)
            batch.set_editor_property("collision", False)
            batch.set_editor_property("cull_distance", CULL.get(art, 0.0))
            batches.append(batch)
            count += len(transforms)
        origin = unreal.Vector((cx + 0.5) * CELL * M, (cy + 0.5) * CELL * M, 0.0)
        unreal.VaelWorldBuilder.spawn_instance_cell(world, origin, batches, unreal.Name(TAG), "Bodendetail", "Bodendetail {}_{}".format(cx, cy))
    unreal.EditorLoadingAndSavingUtils.save_map(world, LEVEL)
    unreal.EditorLoadingAndSavingUtils.save_dirty_packages(False, True)
    log("{} pieces in {} cells".format(count, len(cells)))


main()
