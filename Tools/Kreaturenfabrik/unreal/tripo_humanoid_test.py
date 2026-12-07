"""Tripo humanoid test (2026-12-07): Tripo Smart Mesh + Tripo Auto-Rig (Mixamo skeleton) + free preset animations
next to our own rigs, to judge whether humanoids (Orden, Kobolde) should take the Tripo route.

Only NEW assets under /Game/Vael/Kreaturen/Test/TripoHumanoid and the new map /Game/Vael/Maps/Test/L_TripoHumanoidTest;
nothing existing is changed.

  import (editor closed):  UnrealEditor-Cmd.exe Vael.uproject -run=pythonscript -script="<this file> import"
  spiel (editor closed):   ... -script="<this file> spiel <Name> <export folder> </Game/... folder>"
  bilder (editor window):   UnrealEditor.exe Vael.uproject -ExecCmds="py <this file> bilder <shot folder>"
"""
import os
import sys

import unreal

eal = unreal.EditorAssetLibrary
QUELLEN = r"C:\Projekte\Vael_Quellen"
ZIEL = "/Game/Vael/Kreaturen/Test/TripoHumanoid"
MAP = "/Game/Vael/Maps/Test/L_TripoHumanoidTest"
MASTER = "/Game/Vael/Materialien/M_Kreatur_Master"
# Tripo meshes are 1 m tall; scale to the height of our figure in its animated pose, judged on the test pictures
# (asset bounds do not work: the old Orden rig has a lying rest pose, our Kobold rigs have bones above the head)
FAKTOR = {"Tripo_Beichtvater": 1.84, "Tripo_Kontoraeltester": 1.06}
AKTIONEN = ("Idle", "Gehen", "Zaubern")
# name -> (source export folder, our own rig, our clips for Idle / Gehen / Zaubern)
FIGUREN = {
    "Tripo_Beichtvater": (os.path.join(QUELLEN, "Orden", "Beichtvater", "05_smartmesh", "export"),
                          "/Game/Vael/Kreaturen/Orden/O_Beichtvater/SK_O_Beichtvater",
                          ("A_O_Beichtvater_Orden_Idle", "A_O_Beichtvater_Schreiten", "A_O_Beichtvater_Zaubern")),
    "Tripo_Kontoraeltester": (os.path.join(QUELLEN, "Kontoraeltester", "05_smartmesh", "export"),
                              "/Game/Vael/Kreaturen/Eisenschlund/K_Kontoraeltester_0/SK_K_Kontoraeltester_0",
                              ("A_K_Kontoraeltester_0_Stehen_Idle", "A_K_Kontoraeltester_0_Gehen",
                               "A_K_Kontoraeltester_0_Zaubern")),
}


def log(t):
    unreal.log_warning("[TripoHumanoid] " + t)


def importieren():
    for name, (export, _, _) in FIGUREN.items():
        importieren_eins(name, export, "%s/%s" % (ZIEL, name))


def importieren_eins(name, export, ziel):
    """SK_<name>.fbx + T_<name>_basecolor.png from <export> into <ziel>; animations become A_<name>_<action>"""
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    if True:
        if eal.does_asset_exist("%s/SK_%s" % (ziel, name)):
            log(name + " schon da")
            return
        # texture
        t = unreal.AssetImportTask()
        t.set_editor_property("filename", os.path.join(export, "T_%s_basecolor.png" % name))
        t.set_editor_property("destination_path", ziel)
        t.set_editor_property("destination_name", "T_%s_basecolor" % name)
        t.set_editor_property("automated", True)
        tools.import_asset_tasks([t])
        tex = eal.load_asset("%s/T_%s_basecolor" % (ziel, name))
        if tex:
            tex.set_editor_property("max_texture_size", 2048)
            eal.save_asset(tex.get_path_name(), only_if_is_dirty=False)
        # mesh + animations
        ui = unreal.FbxImportUI()
        ui.set_editor_property("import_mesh", True)
        ui.set_editor_property("import_as_skeletal", True)
        ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_SKELETAL_MESH)
        ui.set_editor_property("import_materials", False)
        ui.set_editor_property("import_textures", False)
        ui.set_editor_property("import_animations", True)
        ui.set_editor_property("create_physics_asset", True)
        ui.skeletal_mesh_import_data.set_editor_property("convert_scene", True)
        task = unreal.AssetImportTask()
        task.set_editor_property("filename", os.path.join(export, "SK_%s.fbx" % name))
        task.set_editor_property("destination_path", ziel)
        task.set_editor_property("automated", True)
        task.set_editor_property("save", True)
        task.set_editor_property("options", ui)
        tools.import_asset_tasks([task])
        log("importiert: %s" % list(task.get_editor_property("imported_object_paths")))
        # animation names -> A_<Name>_<Aktion>
        for pfad in eal.list_assets(ziel, recursive=True):
            asset = eal.load_asset(pfad)
            kurz = pfad.split(".")[-1]
            if isinstance(asset, unreal.AnimSequence) and not kurz.startswith("A_") and "Armature_" in kurz:
                akt = kurz.split("Armature_")[-1]
                eal.rename_asset(pfad, "%s/A_%s_%s" % (ziel, name, akt))
                log("Animation %s -> A_%s_%s" % (kurz, name, akt))
            elif isinstance(asset, (unreal.Material, unreal.MaterialInstance)):
                log("vom Import angelegtes Material: " + pfad)
        # material from the creature master
        skm = eal.load_asset("%s/SK_%s" % (ziel, name))
        if skm is None:
            log("SK fehlt: " + name)
            return
        if skm.get_editor_property("physics_asset") is None:
            unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem).create_physics_asset(skm)
        mi = tools.create_asset("MI_" + name, ziel, unreal.MaterialInstanceConstant,
                                unreal.MaterialInstanceConstantFactoryNew())
        unreal.MaterialEditingLibrary.set_material_instance_parent(mi, eal.load_asset(MASTER))
        if tex:
            unreal.MaterialEditingLibrary.set_material_instance_texture_parameter_value(mi, "BaseColor", tex)
        eal.save_asset(mi.get_path_name())
        mats = list(skm.get_editor_property("materials"))
        for slot in mats:
            slot.set_editor_property("material_interface", mi)
        skm.modify()
        skm.set_editor_property("materials", mats)
        eal.save_asset(skm.get_path_name(), only_if_is_dirty=False)
        log("%s: Box %s, Knochen %d" % (name, skm.get_bounds().box_extent,
                                       len(skm.get_editor_property("skeleton").get_editor_property("bone_tree"))
                                       if hasattr(skm.get_editor_property("skeleton"), "bone_tree") else -1))
        eal.save_directory(ziel)


def bilder(shot_dir):
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    if eal.does_asset_exist(MAP):
        level.load_level(MAP)
        for a in actors.get_all_level_actors():
            if a.get_actor_label().startswith("Fig_") or isinstance(a, unreal.CameraActor):
                actors.destroy_actor(a)
    else:
        level.new_level(MAP)
        boden = actors.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(0, 0, 0))
        boden.static_mesh_component.set_static_mesh(unreal.load_asset("/Engine/BasicShapes/Plane.Plane"))
        boden.set_actor_scale3d(unreal.Vector(80, 80, 1))
        boden.set_actor_label("Boden")
        actors.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, 0, 500),
                                      unreal.Rotator(0, -45, 160)).set_actor_label("Sonne")
        actors.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0, 0, 300)).set_actor_label("Himmelslicht")
        actors.spawn_actor_from_class(unreal.SkyAtmosphere, unreal.Vector(0, 0, 0)).set_actor_label("Atmosphaere")
    cams = []
    for reihe, (name, (_, alt_pfad, alt_clips)) in enumerate(FIGUREN.items()):
        neu = eal.load_asset("%s/%s/SK_%s" % (ZIEL, name, name))
        alt = eal.load_asset(alt_pfad)
        h_alt = alt.get_bounds().box_extent.z * 2
        h_neu = neu.get_bounds().box_extent.z * 2
        skala = FAKTOR[name]
        abstand = h_alt * 0.85
        x = -reihe * 3000.0
        log("%s: Hoehe alt %.0f, neu %.0f -> Skala %.2f" % (name, h_alt, h_neu, skala))
        ordner = alt_pfad.rsplit("/", 1)[0]
        for i, akt in enumerate(AKTIONEN):
            for j, (mesh, clip, yaw, s) in enumerate((
                    (alt, "%s/%s" % (ordner, alt_clips[i]), 0.0, 1.0),
                    (neu, "%s/%s/A_%s_%s" % (ZIEL, name, name, akt), 0.0, skala))):
                y = (i * 2 + j - 2.5) * abstand
                fig = actors.spawn_actor_from_class(unreal.SkeletalMeshActor, unreal.Vector(x, y, 0),
                                                    unreal.Rotator(0, 0, yaw))
                fig.set_actor_scale3d(unreal.Vector(s, s, s))
                fig.set_actor_label("Fig_%s_%s_%s" % (name, akt, "alt" if j == 0 else "tripo"))
                comp = fig.skeletal_mesh_component
                comp.set_skeletal_mesh_asset(mesh)
                anim = eal.load_asset(clip)
                if anim is None:
                    log("Clip fehlt: " + clip)
                    continue
                comp.set_editor_property("animation_mode", unreal.AnimationMode.ANIMATION_SINGLE_NODE)
                daten = unreal.SingleAnimationPlayData()
                daten.set_editor_property("anim_to_play", anim)
                daten.set_editor_property("saved_looping", True)
                comp.set_editor_property("animation_data", daten)
                comp.set_animation(anim)
        breite = abstand * 6
        d = breite * 0.5 / 0.36 + h_alt
        cam = actors.spawn_actor_from_class(unreal.CameraActor, unreal.Vector(x + d, 0, h_alt * 0.75),
                                            unreal.Rotator(0, -2, 180))
        cam.camera_component.set_editor_property("field_of_view", 40.0)
        cams.append((name, cam))
    level.save_current_level()

    # film (editor window): the editor does not advance the animations by itself, so every figure's pose is set by
    # time (animation data with a saved position, then the mesh is set anew, which re-initialises the pose); one
    # frame later a scene capture per camera renders it into a render target that is written as PNG
    welt = unreal.EditorLevelLibrary.get_editor_world()
    rt = unreal.RenderingLibrary.create_render_target2d(welt, 1600, 800, unreal.TextureRenderTargetFormat.RTF_RGBA8)
    figuren = [a for a in actors.get_all_level_actors() if a.get_actor_label().startswith("Fig_")]
    caps = []
    for name, cam in cams:
        cap = actors.spawn_actor_from_class(unreal.SceneCapture2D, cam.get_actor_location(), cam.get_actor_rotation())
        c = cap.capture_component2d
        c.set_editor_property("fov_angle", 40.0)
        c.set_editor_property("texture_target", rt)
        c.set_editor_property("capture_source", unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR)
        c.set_editor_property("capture_every_frame", False)
        caps.append((name, cap))
    FPS, BILDER, START = 15, 75, 200
    state = {"start": None}

    def posen(zeit):
        for fig in figuren:
            comp = fig.skeletal_mesh_component
            daten = comp.get_editor_property("animation_data")
            anim = daten.get_editor_property("anim_to_play")
            if anim is None:
                continue
            laenge = unreal.AnimationLibrary.get_sequence_length(anim)
            daten.set_editor_property("saved_position", zeit % laenge)
            daten.set_editor_property("saved_play_rate", 0.0)
            comp.set_editor_property("animation_data", daten)
            mesh = comp.get_editor_property("skeletal_mesh_asset")
            comp.set_skeletal_mesh_asset(None)
            comp.set_skeletal_mesh_asset(mesh)

    def anordnen():
        # our old rigs may have a lying rest pose (O_Beichtvater), so the row is laid out from the animated pose:
        # bone span of our figure -> spacing and camera (Tripo scale is fixed in FAKTOR)
        for name, cap in caps:
            reihe = [f for f in figuren if f.get_actor_label().startswith("Fig_%s_" % name)]

            def hoehe(f):
                c = f.skeletal_mesh_component
                zs = [c.get_socket_location(c.get_bone_name(b)).z for b in range(c.get_num_bones())]
                return max(zs) - min(zs)
            alt = [hoehe(f) for f in reihe if f.get_actor_label().endswith("_alt")]
            neu = [hoehe(f) for f in reihe if f.get_actor_label().endswith("_tripo")]
            h = max(sum(alt) / len(alt), sum(neu) / len(neu)) * 1.15
            abstand = h * 0.85
            for f in reihe:
                i = AKTIONEN.index(f.get_actor_label().split("_")[-2])
                # left in the picture: ours, right: Tripo (camera looks along -X, so +Y is left)
                j = 1 if f.get_actor_label().endswith("_alt") else 0
                p = f.get_actor_location()
                f.set_actor_location(unreal.Vector(p.x, (2.5 - i * 2 - (1 - j)) * abstand, p.z), False, False)
            d = abstand * 3 / 0.36 + h
            x = reihe[0].get_actor_location().x
            cap.set_actor_location(unreal.Vector(x + d, 0, h * 0.5), False, False)
            os.makedirs(os.path.join(shot_dir, name), exist_ok=True)
            log("%s: Hoehe %.0f" % (name, h))

    def tick(delta):
        f = unreal.SystemLibrary.get_frame_count()
        if state["start"] is None:
            state["start"] = f
        t = f - state["start"]
        if t == START - 20:
            posen(0.0)
        elif t == START - 5:
            anordnen()
        elif t >= START:
            n, phase = divmod(t - START, 2)
            if n >= BILDER:
                for _, cap in caps:
                    actors.destroy_actor(cap)
                unreal.unregister_slate_post_tick_callback(handle)
                unreal.SystemLibrary.quit_editor()
            elif phase == 0:
                posen(n / float(FPS))
            else:
                for name, cap in caps:
                    cap.capture_component2d.capture_scene()
                    unreal.RenderingLibrary.export_render_target(welt, rt, os.path.join(shot_dir, name), "f_%03d.png" % n)
                if n % 15 == 0:
                    log("Bild %d" % n)

    handle = unreal.register_slate_post_tick_callback(tick)




if sys.argv[1] == "import":
    importieren()
elif sys.argv[1] == "spiel":
    # a figure for the game: spiel <Name> <export folder> <content folder> [neu = delete that folder's assets first]
    if len(sys.argv) > 5 and sys.argv[5] == "neu" and eal.does_directory_exist(sys.argv[4]):
        eal.delete_directory(sys.argv[4])
        log("alte Assets entfernt: " + sys.argv[4])
    importieren_eins(sys.argv[2], sys.argv[3], sys.argv[4])
else:
    bilder(sys.argv[2])
