"""Drive the tactical camera through Unreal's simulated input in a real campaign PIE battle."""

import json
import os
import time
from pathlib import Path
from traceback import format_exc

import unreal


PROJECT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
OUTPUT = Path(os.environ.get("TG_BATTLE_CAMERA_RESULTS", PROJECT / "Saved" / "BattleCameraQA"))
LEVELS = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
EDITOR = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
SCENARIO = "/Game/BattleConstructor/Scenarios/DA_BattleDemo_Automatic"
PLAYGROUND = "/Game/Prototype/NavigationTest/Maps/L_NavigationPlayground"

checks = {}
samples = {}
forced_keys = set()
stage = "world"
since = time.monotonic()
world = controller = camera = hero = grid = encounter = None
initial_view = previous_focus = previous_zoom = previous_rotation = None
tiles = None
click_target = None
tried_tiles = set()


def check(name, value):
    checks[name] = bool(value)
    assert value, name


def advance(name):
    global stage, since
    stage, since = name, time.monotonic()


def command(line):
    unreal.SystemLibrary.execute_console_command(world, line, controller)


def hold(key, value=1):
    command(f"Input.+key {key} {value}")
    forced_keys.add(key)


def release(key):
    if key in forced_keys:
        command(f"Input.-key {key}")
        forced_keys.remove(key)


def capture():
    point = camera.get_editor_property("focus").copy()
    zoom = camera.get_editor_property("zoom_distance")
    rotation = camera.get_editor_property("orbit_rotation").copy()
    return point, zoom, rotation


def angle_difference(a, b):
    return abs((a - b + 180) % 360 - 180)


def battle_widget(name):
    widget_class = unreal.load_class(None, f"/Game/UI/{name}.{name}_C")
    library = type(unreal.get_default_object(unreal.load_class(None, "/Script/UMG.WidgetBlueprintLibrary")))
    return next(widget for widget in library.get_all_widgets_of_class(world, widget_class, False)
                if widget.is_visible())


def start_battle(instance):
    global encounter
    army = unreal.TGHeroStateLibrary.get_hero_state(world)
    missing = 4 - army.get_unit_count("Human_Peasant")
    if missing > 0:
        assert army.try_add_units("Human_Peasant", missing) == unreal.TGHeroStateResult.SUCCESS

    request = unreal.load_asset(SCENARIO).get_editor_property("battle").copy()
    layout = request.get_editor_property("layout").copy()
    layout.set_editor_properties({
        "ally_start_hexes": [unreal.TGBattleHex(q=3, r=2)],
        "enemy_start_hexes": [unreal.TGBattleHex(q=7, r=4)],
        "bProtectStartHexes": True,
    })
    enemy = request.get_editor_property("enemies")[0].copy()
    enemy.set_editor_properties({"unit_id": "Human_Peasant", "count": 4, "bManualHex": False, "start_slot": "None"})
    request.set_editor_properties({"layout": layout, "enemies": [enemy], "placement": unreal.TGBattlePlacement.AUTOMATIC})
    encounter = unreal.TGBattleScenario(outer=instance)
    encounter.set_editor_property("battle", request)
    check("enters_campaign_battle", instance.begin_encounter_with_scenario(
        "BattleCameraPIE", unreal.GameplayStatics.get_player_pawn(world, 0), encounter))


def select_click_target():
    start = hero.get_editor_property("current_hex_index")
    for index, tile in enumerate(tiles):
        if index in tried_tiles or len(grid.find_path(start, index)) != 1:
            continue
        location = tile.get_editor_property("world_location")
        pixel = controller.project_world_location_to_screen(location)
        width, height = controller.get_viewport_size()
        if pixel and 40 < pixel.x < width - 40 and 40 < pixel.y < height - 40:
            return index, pixel
    return None


def finish(error=None):
    for key in tuple(forced_keys):
        release(key)
    OUTPUT.mkdir(parents=True, exist_ok=True)
    result = {"passed": error is None and all(checks.values()), "stage": stage,
              "checks": checks, "samples": samples, "error": error}
    (OUTPUT / "runtime.json").write_text(json.dumps(result, indent=2), encoding="utf-8")
    print(f"BATTLE_CAMERA_RUNTIME: {result['passed']}")
    if error:
        unreal.log_error(error)
    unreal.unregister_slate_post_tick_callback(handle)
    LEVELS.editor_request_end_play()
    unreal.EditorPythonScripting.set_keep_python_script_alive(False)


def tick(_):
    global world, controller, camera, hero, grid, tiles, initial_view
    global previous_focus, previous_zoom, previous_rotation, click_target
    try:
        age = time.monotonic() - since
        assert age < 55, f"Timed out during {stage}"
        world = EDITOR.get_game_world()
        controller = unreal.GameplayStatics.get_player_controller(world, 0) if world else None
        if not controller:
            return
        name = unreal.GameplayStatics.get_current_level_name(world, True)
        instance = unreal.GameplayStatics.get_game_instance(world)

        if stage == "world" and name == "L_NavigationPlayground" and age > 1:
            start_battle(instance)
            advance("battle")
        elif stage == "battle" and name == "L_BattleConstructorTest":
            if controller.get_editor_property("current_round") < 1 or not controller.get_editor_property("bIsPlayerTurn"):
                return
            hero = controller.get_editor_property("active_unit")
            camera = controller.get_component_by_class(unreal.TGBattleCameraComponent)
            grid = unreal.GameplayStatics.get_actor_of_class(world, unreal.TGHexGridManager)
            tiles = list(grid.get_editor_property("hex_grid_data"))
            initial_view = controller.get_view_target()
            check("keeps_arena_camera_until_first_input", initial_view is not None and
                  camera.get_editor_property("zoom_distance") == 0)
            controller.action_skill()
            hold("RightMouseButton")
            advance("tap_press")
        elif stage == "tap_press" and age > .12:
            check("press_alone_keeps_spell_targeting", controller.get_editor_property("current_action_state") ==
                  unreal.PlayerActionState.CASTING_SPELL)
            release("RightMouseButton")
            advance("tap_release")
        elif stage == "tap_release" and age > .12:
            check("short_right_click_cancels_targeting", controller.get_editor_property("current_action_state") ==
                  unreal.PlayerActionState.NORMAL)
            check("short_click_preserves_original_view_target", controller.get_view_target() == initial_view)
            hold("Home")
            advance("home")
        elif stage == "home" and age > 1:
            release("Home")
            previous_focus, previous_zoom, previous_rotation = capture()
            check("camera_uses_new_view_target", controller.get_view_target() != initial_view)
            locations = [tile.get_editor_property("world_location") for tile in tiles]
            center = unreal.Vector((min(p.x for p in locations) + max(p.x for p in locations)) / 2,
                                   (min(p.y for p in locations) + max(p.y for p in locations)) / 2,
                                   (min(p.z for p in locations) + max(p.z for p in locations)) / 2)
            check("home_centers_grid", (previous_focus - center).length() < 10)
            samples["initial_distance"] = previous_zoom
            samples["arena_camera"] = initial_view.get_name()
            hold("Right")
            advance("pan")
        elif stage == "pan":
            point, _, _ = capture()
            delta = point - previous_focus
            distance_xy = (delta.x ** 2 + delta.y ** 2) ** .5
            if distance_xy <= 40 and age < 3:
                return
            release("Right")
            samples["pan_delta"] = [delta.x, delta.y, delta.z]
            samples["pan_view_target"] = controller.get_view_target().get_name()
            samples["pan_state"] = str(controller.get_editor_property("current_action_state"))
            samples["pan_move_ignored"] = controller.is_move_input_ignored()
            check("pan_moves_focus_in_xy", distance_xy > 40 and abs(delta.z) < 10)
            hold("MouseWheelAxis", 20)
            advance("zoom_in")
        elif stage == "zoom_in":
            _, zoom, _ = capture()
            minimum = camera.get_editor_property("min_zoom")
            if zoom >= minimum + 20 and age < 3:
                return
            release("MouseWheelAxis")
            samples["near_distance"] = zoom
            check("wheel_zooms_in_and_respects_minimum", minimum - .01 <= zoom < previous_zoom and zoom < minimum + 20)
            hold("MouseWheelAxis", -20)
            advance("zoom_out")
        elif stage == "zoom_out":
            _, zoom, previous_rotation = capture()
            maximum = camera.get_editor_property("max_zoom")
            if zoom <= maximum - 20 and age < 3:
                return
            release("MouseWheelAxis")
            samples["far_distance"] = zoom
            check("wheel_zooms_out_and_respects_maximum", maximum - 20 < zoom <= maximum + .01)
            controller.action_skill()
            hold("RightMouseButton")
            advance("orbit_press")
        elif stage == "orbit_press" and age > .12:
            hold("MouseX", 40)
            hold("MouseY", 30)
            advance("orbit_move")
        elif stage == "orbit_move" and age > .22:
            release("MouseX")
            release("MouseY")
            release("RightMouseButton")
            advance("orbit_release")
        elif stage == "orbit_release" and age > .45:
            previous_focus, previous_zoom, rotation = capture()
            check("drag_orbits_in_yaw_and_clamps_pitch", angle_difference(rotation.yaw, previous_rotation.yaw) > 5
                  and -75.01 <= rotation.pitch <= -24.99)
            check("drag_preserves_spell_targeting", controller.get_editor_property("current_action_state") ==
                  unreal.PlayerActionState.CASTING_SPELL)
            controller.cancel_action()
            battle_widget("WBP_MainHUD").call_method(
                "BndEvt__WBP_MainHUD_Btn_OpenSpellbook_K2Node_ComponentBoundEvent_4_OnButtonClickedEvent__DelegateSignature")
            check("combat_spellbook_opens", controller.get_editor_property("current_action_state") == unreal.PlayerActionState.IN_UI)
            previous_focus, previous_zoom, previous_rotation = capture()
            hold("Left")
            hold("Q")
            hold("MouseWheelAxis", 20)
            advance("modal")
        elif stage == "modal" and age > .4:
            release("Left")
            release("Q")
            release("MouseWheelAxis")
            point, zoom, rotation = capture()
            check("modal_blocks_pan_orbit_and_zoom", (point - previous_focus).length() < 2 and abs(zoom - previous_zoom) < 2
                  and angle_difference(rotation.yaw, previous_rotation.yaw) < 2)
            battle_widget("WBP_Spellbook").call_method(
                "BndEvt__WBP_Spellbook_Btn_CloseBook_K2Node_ComponentBoundEvent_0_OnButtonClickedEvent__DelegateSignature")
            hold("Home")
            advance("before_click")
        elif stage == "before_click" and age > 1:
            release("Home")
            click_target = select_click_target()
            check("a_reachable_hex_projects_onscreen", click_target is not None)
            index, pixel = click_target
            tried_tiles.add(index)
            controller.set_mouse_location(round(pixel.x), round(pixel.y))
            advance("click")
        elif stage == "click" and age > .15:
            index, _ = click_target
            controller.handle_hex_click()
            if hero.get_editor_property("current_hex_index") != index:
                advance("before_click")
            else:
                check("handle_hex_click_moves_to_projected_tile", hero.get_editor_property("current_hex_index") == index)
                finish()
    except Exception:
        finish(format_exc())


assert not LEVELS.is_in_play_in_editor()
assert LEVELS.load_level(PLAYGROUND)
unreal.EditorPythonScripting.set_keep_python_script_alive(True)
handle = unreal.register_slate_post_tick_callback(tick)
LEVELS.editor_request_begin_play()
