"""Run isolated PIE with TG_MAP_ORDER=ABC or CAB. Use TG_MAP_CAPTURE=1 with a rendering RHI."""

import json
import os
import time
from pathlib import Path
from traceback import format_exc

import unreal as u


PASS = "/Game/Prototype/MountainTraverse/Maps/L_MountainTraverse_Blockout"
START_MENU = "/Game/Intro/L_MainMenu"
IDS = tuple("MT_Patrol_" + letter for letter in "ABC")
ORDER = tuple("MT_Patrol_" + letter for letter in os.environ.get("TG_MAP_ORDER", "CAB"))
assert set(ORDER) == set(IDS) and len(ORDER) == len(IDS)
CAPTURE = os.environ.get("TG_MAP_CAPTURE") == "1"
OUT = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_saved_dir()))
EARLY = "QA_MountainMapEarly"
COMPLETE = "QA_MountainMapComplete"
SLOTS = OUT / "SaveGames/Campaign"
assert not any((SLOTS / f"FG_{slot}.sav").exists() for slot in (EARLY, COMPLETE)), "Use an isolated UserDir."

editor = u.get_editor_subsystem(u.UnrealEditorSubsystem)
levels = u.get_editor_subsystem(u.LevelEditorSubsystem)
subsystems = u.get_default_object(u.load_class(None, "/Script/Engine.SubsystemBlueprintLibrary"))
report = {"order": ORDER, "checks": {}, "states": {}}
phase = "initial"
phase_ticked = 0.0
last_tick = time.monotonic()
step = 0
active_map = None
opened_at = None
frames = {"start": False, "dark": False}


def advance(next_phase):
    global phase, phase_ticked, opened_at
    phase, phase_ticked, opened_at = next_phase, 0.0, None
    u.log(f"Mountain map PIE {''.join(i[-1] for i in ORDER)}: {phase}")


def check(name, ok, details=None):
    report["checks"][name] = bool(ok)
    assert ok, f"{name}: {details!r}"


def get_fields(owner):
    return {w.get_name(): w for w in u.ObjectIterator(u.Widget)
            if isinstance(w.get_outer(), u.WidgetTree) and w.get_outer().get_outer() == owner}


def button_click(button):
    button.get_editor_property("OnClicked").broadcast()


def texture_name(image):
    texture = u.WidgetLibrary.get_brush_resource_as_texture2d(image.get_editor_property("brush"))
    return texture.get_name() if texture else None


def view_ready(hud):
    global active_map, opened_at
    if opened_at is None:
        button_click(hud.get_open_world_hud().get_editor_property("Btn_Map"))
        active_map = hud.get_active_menu()
        assert isinstance(active_map, u.TGExplorationMapWidget), active_map
        opened_at = time.monotonic()
        return False
    return time.monotonic() - opened_at > .18


def read_state(pc, map_widget, broken):
    mini, = (w for w in u.ObjectIterator(u.TGExplorationMapWidget)
             if w.get_world() == pc.get_world() and w.get_owning_player() == pc
             and w.get_name().startswith("MountainMinimap"))
    actual = {}
    background = "T_OWMap_PassDark" if IDS[-1] in broken else "T_OWMap_PassGlowing"
    for tag, widget in (("full", map_widget), ("mini", mini)):
        fields = get_fields(widget)
        name = widget.get_displayed_pass_texture().get_name()
        check(f"{phase}_{step}_{tag}_background", name == background, name)
        if tag == "full":
            check(f"{phase}_{step}_terrain_image", texture_name(fields["MapTerrain"]) == name)
            check(f"{phase}_{step}_title", str(fields["MapTitle"].get_text()) == "Гірський перевал")
        check(f"{phase}_{step}_{tag}_camp", texture_name(fields["MapCamp_1"]) == "T_OWMap_Camp")
        check(f"{phase}_{step}_{tag}_arrow", texture_name(fields["MapHeroArrow"]) == "T_OWMap_HeroArrow")
        if tag == "full" and phase == "initial":
            pos = u.WidgetLayoutLibrary.slot_as_canvas_slot(fields["MapCamp_1"]).get_position()
            check("position_camp", abs(pos.x - .170 * 960) < 1 and abs(pos.y - .724 * 600) < 1, (pos.x, pos.y))
        states = {}
        for n, guardian in enumerate(IDS, 1):
            marker = fields[f"MapCrystal_{n}"]
            states[guardian] = texture_name(marker)
            expected = "T_OWMap_CrystalBroken" if guardian in broken else "T_OWMap_CrystalIntact"
            check(f"{phase}_{step}_{tag}_{guardian}_marker", states[guardian] == expected, states)
            if tag == "full" and phase == "initial":
                expected_uv = ((.515, .660), (.726, .672), (.684, .255))[n - 1]
                pos = u.WidgetLayoutLibrary.slot_as_canvas_slot(marker).get_position()
                check(f"position_{guardian}", abs(pos.x - 960 * expected_uv[0]) < 1 and
                      abs(pos.y - 600 * expected_uv[1]) < 1, (pos.x, pos.y))
        actual[tag] = {"background": name, "markers": states}
    report["states"][f"{phase}_{step}"] = actual


def close_map(hud, method):
    if method in ("M", "Escape"):
        u.TGQuestJournalReview.key(method, True, False)
        u.TGQuestJournalReview.key(method, False, False)
    else:
        button_click(get_fields(active_map)["Btn_CloseMap"])
    check(f"{phase}_{step}_closes_{method}", hud.get_active_menu() is None)


def screenshot(pc, name):
    path = (OUT / (name + ".png")).as_posix()
    u.SystemLibrary.execute_console_command(pc, f'Shot showui filename="{path}" -nosuffix', pc)


def system(world, cls):
    return subsystems.call_method("GetGameInstanceSubsystem", (world, cls.static_class()))


def finish(error=None):
    report.update(passed=not error and all(report["checks"].values()), error=error, phase=phase)
    (OUT / "mountain-map.json").write_text(json.dumps(report, indent=2, ensure_ascii=False), encoding="utf-8")
    u.unregister_slate_post_tick_callback(handle)
    if levels.is_in_play_in_editor():
        levels.editor_request_end_play()
    u.EditorPythonScripting.set_keep_python_script_alive(False)
    if error:
        u.log_error(error)


def tick(_):
    global step, last_tick, phase_ticked
    try:
        now = time.monotonic()
        phase_ticked += min(now - last_tick, 0.5)
        last_tick = now
        age = phase_ticked
        assert age < 85.0, phase
        world = editor.get_game_world()
        pc = u.GameplayStatics.get_player_controller(world, 0) if world else None
        if not pc:
            return
        name = u.GameplayStatics.get_current_level_name(world, True)
        if phase == "in_battle" and name != "L_MountainTraverse_Blockout":
            battle = subsystems.call_method("GetWorldSubsystem", (world, u.TGBattleWorldSubsystem.static_class()))
            if battle and battle.is_battle_ready() and u.GameplayStatics.get_time_seconds(world) > 1.0:
                gi = u.GameplayStatics.get_game_instance(world)
                gi.auto_victory()
                if gi.last_battle_outcome == u.TGCampaignBattleOutcome.VICTORY:
                    advance("after_victory")
            return
        if phase == "new_menu" and name == "L_MainMenu" and u.GameplayStatics.get_time_seconds(world) > .8:
            for row in u.ObjectIterator(u.TGFantasyMenuButton):
                if row.get_owning_player() != pc:
                    continue
                fields = get_fields(row)
                if "Caption" in fields and str(fields["Caption"].get_text()).casefold() == "нова гра":
                    button_click(fields["FantasyButton"])
                    advance("new_world")
                    break
            return
        hud = u.TGExplorationHUDLibrary.get_presenter(pc)
        pawn = u.GameplayStatics.get_player_pawn(world, 0)
        if not pawn or not hud or not hud.get_editor_property("bHUDShown"):
            return
        if phase == "new_world" and name != "L_MountainTraverse_Blockout":
            advance("new_map")
            u.GameplayStatics.open_level(world, PASS)
            return
        if name != "L_MountainTraverse_Blockout":
            return

        save = system(world, u.TGCampaignSaveSubsystem)
        gi = u.GameplayStatics.get_game_instance(world)
        crystals = {str(a.get_editor_property("GuardianId")): a
                    for a in u.GameplayStatics.get_all_actors_of_class(world, u.TGGuardedCrystal)}
        check("three_authored_actors", set(crystals) == set(IDS), list(crystals))
        if save.is_busy():
            return

        if phase == "initial":
            if not save.can_save_campaign() and opened_at is None:
                return
            if not frames["start"]:
                check("save_before_any_victory", save.save_campaign(EARLY))
                if CAPTURE:
                    screenshot(pc, "minimap-glowing")
                frames["start"] = True
                return
            if not view_ready(hud):
                return
            read_state(pc, active_map, set())
            if CAPTURE:
                screenshot(pc, "local-map-glowing")
                advance("close_initial")
            else:
                close_map(hud, "click")
                advance("launch_next")
        elif phase == "close_initial" and age > .3:
            close_map(hud, "click")
            advance("launch_next")
        elif phase == "launch_next" and age > .3:
            if gi.begin_encounter(ORDER[step], pawn):
                check(f"battle_{step}_launches", True)
                advance("in_battle")
        elif phase == "after_victory":
            broken = set(ORDER[:step + 1])
            if not view_ready(hud) or not all(crystals[key].get_editor_property("bShattered") for key in broken):
                return
            check(f"battle_{step}_committed", all(gi.is_defeated(key) == (key in broken) for key in IDS))
            read_state(pc, active_map, broken)
            if CAPTURE and IDS[-1] in broken and not frames["dark"]:
                screenshot(pc, "local-map-dark")
                frames["dark"] = True
                advance("close_after_capture")
                return
            close_map(hud, ("M", "Escape", "click")[step])
            step += 1
            advance("launch_next" if step < len(ORDER) else "save_after")
        elif phase == "close_after_capture" and age > .3:
            close_map(hud, ("M", "Escape", "click")[step])
            step += 1
            advance("launch_next" if step < len(ORDER) else "save_after")
        elif phase == "save_after" and save.can_save_campaign():
            check("save_completed_campaign", save.save_campaign(COMPLETE))
            advance("load_early")
            check("load_early_requested", save.load_campaign(EARLY))
        elif phase in ("load_early", "load_complete", "new_map", "new_world"):
            if age < .25 or not view_ready(hud):
                return
            expected = set(IDS) if phase == "load_complete" else set()
            check(f"{phase}_world_state", all(a.get_editor_property("bShattered") == (key in expected)
                for key, a in crystals.items()))
            read_state(pc, active_map, expected)
            close_map(hud, "click")
            if phase == "load_early":
                advance("request_load_complete")
            elif phase == "load_complete":
                advance("new_menu")
                u.GameplayStatics.open_level(world, START_MENU)
            else:
                finish()
        elif phase == "request_load_complete" and age > .3:
            advance("load_complete")
            check("load_complete_requested", save.load_campaign(COMPLETE))
    except Exception:
        finish(format_exc())


assert not levels.is_in_play_in_editor()
assert levels.load_level(PASS)
u.EditorPythonScripting.set_keep_python_script_alive(True)
handle = u.register_slate_post_tick_callback(tick)
levels.editor_request_begin_play()
