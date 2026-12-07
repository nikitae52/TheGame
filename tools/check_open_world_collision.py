"""PIE collision checks for Mountain Traverse. Enable the editor's GeometryScripting plugin for the run."""

import json
import time
from pathlib import Path
from traceback import format_exc

import unreal as u


MAP = "/Game/Prototype/MountainTraverse/Maps/L_MountainTraverse_Blockout"
V = u.Vector
nav = u.NavigationSystemV1
levels = u.get_editor_subsystem(u.LevelEditorSubsystem)
editor = u.get_editor_subsystem(u.UnrealEditorSubsystem)
report = {"checks": {}, "routes_m": {}, "physical_hits": {}, "distant_spruces_near_navigation": []}
report_path = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_saved_dir())) / "open-world-collision.json"
started = time.monotonic()


def check(name, result, details=None):
    report["checks"][name] = bool(result)
    assert result, f"{name}: {details}"


def project(world, point, extent=V(125, 125, 225)):
    return nav.project_point_to_navigation(world, point, None, None, extent)


def route(world, hero, start, point, approach_radius=130):
    offsets = [V(), V(approach_radius, 0, 0), V(-approach_radius, 0, 0),
               V(0, approach_radius, 0), V(0, -approach_radius, 0)]
    for offset in offsets:
        goal = project(world, point + offset)
        if goal is None:
            continue
        delta = goal - point
        if delta.x**2 + delta.y**2 > (approach_radius + 50)**2:
            continue
        result = nav.find_path_to_location_synchronously(world, start, goal, hero)
        if result and result.is_valid() and not result.is_partial():
            return round(result.get_path_length() / 100, 2)
    return None


def contact(world, hero, component, z):
    for index in range(component.get_instance_count()):
        transform = component.get_instance_transform(index, True)
        center = transform.transform_location(V(0, 0, z))
        for axis in (V(1, 0, 0), V(0, 1, 0), V(-1, 0, 0), V(0, -1, 0)):
            start = center + axis * 110
            hit = u.SystemLibrary.line_trace_single_by_profile(
                world, start, center, "Pawn", False, [hero], u.DrawDebugTrace.NONE, False)
            if hit and hit.to_tuple()[0] and hit.to_tuple()[10] == component:
                for name, channel in (("visibility", u.TraceTypeQuery.ECC_VISIBILITY), ("camera", u.TraceTypeQuery.ECC_CAMERA)):
                    ray = u.SystemLibrary.line_trace_single(
                        world, start, center, channel, channel == u.TraceTypeQuery.ECC_VISIBILITY,
                        [hero], u.DrawDebugTrace.NONE, False)
                    check(f"{component.get_name()}_{name}_clear", not ray or ray.to_tuple()[10] != component)
                return index
    return None


def finish(error=None):
    report.update(passed=error is None and all(report["checks"].values()), error=error)
    report_path.write_text(json.dumps(report, indent=2, ensure_ascii=False), encoding="utf-8")
    u.unregister_slate_post_tick_callback(handle)
    if levels.is_in_play_in_editor():
        levels.editor_request_end_play()
    u.EditorPythonScripting.set_keep_python_script_alive(False)
    if error:
        u.log_error(error)


def tick(_):
    try:
        assert time.monotonic() - started < 95, "No settled player/NavMesh"
        world = editor.get_game_world()
        hero = u.GameplayStatics.get_player_character(world, 0) if world else None
        if not hero or u.GameplayStatics.get_time_seconds(world) < 1.6:
            return
        location = hero.get_actor_location()
        report["spawn"] = list(location.to_tuple())
        if "runtime_nav_rebuilt" not in report:
            pc = u.GameplayStatics.get_player_controller(world, 0)
            u.SystemLibrary.execute_console_command(world, "RebuildNavigation", pc)
            report["runtime_nav_rebuilt"] = True
            return
        if nav.is_navigation_being_built(world):
            return
        foot = location - V(0, 0, hero.capsule_component.get_scaled_capsule_half_height())
        start = project(world, foot)
        if start is None:
            return

        static = u.GameplayStatics.get_all_actors_of_class(world, u.StaticMeshActor)
        owner = next(a for a in static if a.get_actor_label() == "MT_OverlookWinterFoliage")
        groups = {c.get_name(): c for c in owner.get_components_by_class(u.HierarchicalInstancedStaticMeshComponent)}
        collision = u.GeometryScript_Collision
        props = [group for group in groups.values() if group.static_mesh
                 and group.static_mesh.get_name().endswith("_MT_Collision")]
        check("all_17_HISM_groups_use_simple_collision", len(props) == 17 and all(
            c.get_collision_enabled() == u.CollisionEnabled.QUERY_AND_PHYSICS
            and c.get_collision_response_to_channel(u.CollisionChannel.ECC_PAWN) == u.CollisionResponseType.ECR_BLOCK
            and c.get_collision_response_to_channel(u.CollisionChannel.ECC_WORLD_STATIC) == u.CollisionResponseType.ECR_BLOCK
            and c.get_editor_property("can_ever_affect_navigation")
            and collision.get_simple_collision_shape_count(collision.get_simple_collision_from_static_mesh(c.static_mesh)) == 1
            for c in props), len(props))
        for name, height in (("Rock_RockPack_Rock_02", 1), ("Debris_Log_01", 22), ("NearTree_Spruce_01", 50)):
            instance = contact(world, hero, groups[name], height)
            check(f"{name}_physical_hit", instance is not None, instance)
            report["physical_hits"][name] = instance

        labels = {a.get_actor_label(): a for a in u.GameplayStatics.get_all_actors_of_class(world, u.Actor)}
        landmarks = (
            "Camp_Recruiter", "Camp_DigNPC", "Dig_Shelf", "Encounter_A", "Overlook", "Overlook_Tip",
            "Route_Junction", "Crystal_01", "Encounter_B", "Crystal_02", "Encounter_C",
            "MountainPatrol_A", "MountainPatrol_B", "MountainPatrol_C",
            "Crystal_01_Cluster", "Crystal_02_Cluster", "Crystal_03_Cluster", "Shortcut_Bend",
        )
        for name in landmarks:
            radius = 255 if name.endswith("_Cluster") else 130
            report["routes_m"][name] = route(world, hero, start, labels[name].get_actor_location(), radius)
        check("complete_routes_to_campaign_approaches", all(v is not None for v in report["routes_m"].values()),
              [n for n, value in report["routes_m"].items() if value is None])

        far = groups["FarTree_MT_DistantSpruce"]
        for i in range(far.get_instance_count()):
            transform = far.get_instance_transform(i, True)
            point = transform.translation
            if project(world, point, V(60, 60, 105)) is not None:
                report["distant_spruces_near_navigation"].append(i)
        finish()
    except Exception:
        finish(format_exc())


assert levels.load_level(MAP)
u.EditorPythonScripting.set_keep_python_script_alive(True)
handle = u.register_slate_post_tick_callback(tick)
levels.editor_request_begin_play()
