import json
from pathlib import Path
import time
import traceback
import unreal

project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())).resolve()
saved = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir())).resolve()
assert saved != project / "Saved", "Launch the editor with an isolated -UserDir."
logs = saved / "SettingsQA"
logs.mkdir(parents=True, exist_ok=True)
report = logs / "settings_ui.json"
level_editor = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
unreal.EditorPythonScripting.set_keep_python_script_alive(True)
assert level_editor.load_level("/Game/Intro/L_MainMenu")
checks = {}
state = {"step": "main", "since": time.monotonic()}

def check(key, ok):
    checks[key] = bool(ok)
    assert ok, key

def widget(owner, widget_class, name):
    return next(obj for obj in unreal.ObjectIterator(widget_class)
                if obj.get_name() == name and obj.get_outer() and obj.get_outer().get_outer() == owner)

def click(obj):
    obj.get_editor_property("OnClicked").broadcast()

def widgets(world, kind):
    return [w for w in unreal.ObjectIterator(kind) if w.is_in_viewport()]

def open_settings(caption):
    for row in unreal.ObjectIterator(unreal.TGFantasyMenuButton):
        try:
            label = widget(row, unreal.TextBlock, "Caption")
        except StopIteration:
            continue
        if str(label.get_text()) == caption:
            click(widget(row, unreal.Button, "FantasyButton"))
            return
    raise AssertionError(caption)

def section(world):
    matches = widgets(world, unreal.TGSettingsWidget)
    assert len(matches) == 1, len(matches)
    return matches[0]

def fields(panel):
    choices = [widget(panel, unreal.ComboBoxString, name)
               for name in ["WindowMode", "Resolution", "GraphicsQuality", "Language"]]
    return choices, widget(panel, unreal.Slider, "MasterVolume")

def read(panel):
    (mode, res, quality, lang), volume = fields(panel)
    return mode.get_selected_index(), res.get_selected_option(), quality.get_selected_index(), lang.get_selected_index(), round(volume.get_value())

def select(panel):
    (mode, res, quality, lang), volume = fields(panel)
    mode.set_selected_index(2)
    quality.set_selected_index(0)
    lang.set_selected_index(1)
    volume.set_value(37)
    for desired in ("1280x720", "1600x900", "1920x1080"):
        if res.find_option_index(desired) >= 0:
            res.set_selected_option(desired)
            return desired
    raise AssertionError("resolution list")

def action(panel, name):
    click(widget(panel, unreal.Button, name))

def next_phase(name):
    state.update(step=name, since=time.monotonic())

def finish(error=None):
    result = {"passed": error is None, "checks": checks, "error": error}
    report.write_text(json.dumps(result, indent=2), encoding="utf-8")
    print("TG_SETTINGS_QA", json.dumps(result))
    unreal.unregister_slate_post_tick_callback(handle)
    if level_editor.is_in_play_in_editor():
        level_editor.editor_request_end_play()
    unreal.EditorPythonScripting.set_keep_python_script_alive(False)

def tick(dt):
    try:
        if time.monotonic() - state["since"] > 100:
            raise TimeoutError(state["step"])
        world = editor.get_game_world()
        if not world:
            return
        pc = unreal.GameplayStatics.get_player_controller(world, 0)
        current = unreal.GameplayStatics.get_current_level_name(world, True)
        if not pc:
            return
        if state["step"] == "main" and current == "L_MainMenu" and widgets(world, unreal.TGMainMenuWidget):
            open_settings("SETTINGS")
            restored = section(world)
            print("TG_SETTINGS_RESTORED", repr(read(restored)))
            check("settings_restored_after_process_restart", read(restored) == (2, "1280x720", 0, 1, 37))
            check("english_restored_after_process_restart", str(widget(restored, unreal.TextBlock, "SettingsTitle").get_text()) == "Settings")
            action(restored, "ResetSettings")
            action(restored, "ApplySettings")
            action(restored, "CloseSettings")
            open_settings("НАЛАШТУВАННЯ")
            panel = section(world)
            base = read(panel)
            print("TG_SETTINGS_INITIAL", repr(base))
            check("default_uk_and_settings", base[:2] == (1, "1920x1080") and base[-2:] == (0, 100))
            check("ukrainian_title", str(widget(panel, unreal.TextBlock, "SettingsTitle").get_text()) == "Налаштування")
            select(panel)
            action(panel, "CloseSettings")
            check("back_removes_modal", not widgets(world, unreal.TGSettingsWidget))
            open_settings("НАЛАШТУВАННЯ")
            panel = section(world)
            check("discard_restores_saved_values", read(panel) == base)
            dimensions = select(panel)
            action(panel, "ApplySettings")
            settings = unreal.GameUserSettings.get_game_user_settings()
            actual = settings.get_screen_resolution()
            check("resolution_applied", f"{actual.x}x{actual.y}" == dimensions)
            check("window_mode_applied", settings.get_fullscreen_mode() == unreal.WindowMode.WINDOWED)
            check("scalability_applied", settings.get_overall_scalability_level() == 0)
            ini = saved / "Config/WindowsEditor/GameUserSettings.ini"
            data = ini.read_text(encoding="utf-8-sig")
            check("all_custom_values_saved", all(x in data for x in ["GraphicsQuality=0", "MasterVolumePercent=37", "InterfaceCulture=en"]))
            check("english_title", str(widget(panel, unreal.TextBlock, "SettingsTitle").get_text()) == "Settings")
            check("english_dropdown", any(str(o.get_text()) == "Windowed" for o in unreal.ObjectIterator(unreal.TextBlock) if o.get_outer() and o.get_outer().get_outer() == panel))
            action(panel, "ResetSettings")
            check("reset_populates_defaults", read(panel) == (1, "1920x1080", 2, 0, 100))
            action(panel, "CloseSettings")
            open_settings("SETTINGS")
            panel = section(world)
            check("unapplied_reset_discarded", read(panel) == (2, dimensions, 0, 1, 37))
            action(panel, "CloseSettings")
            next_phase("pause")
            unreal.GameplayStatics.open_level(world, "/Game/Prototype/NavigationTest/Maps/L_NavigationPlayground")
        elif state["step"] == "pause" and current == "L_NavigationPlayground":
            hud = unreal.TGExplorationHUDLibrary.get_presenter(pc)
            if not hud or not hud.get_editor_property("bHUDShown"):
                return
            presenter = unreal.TGSaveMenuLibrary.get_presenter(pc)
            check("pause_menu_opens", presenter.open_menu(False))
            pause_menu = presenter.get_menu()
            click(widget(pause_menu, unreal.Button, "Btn_Settings"))
            panel = section(world)
            check("pause_kept_while_showing_settings", unreal.GameplayStatics.is_game_paused(world))
            check("shared_settings", read(panel)[-2:] == (1, 37))
            action(panel, "CloseSettings")
            check("pause_kept_after_back", unreal.GameplayStatics.is_game_paused(world) and presenter.is_menu_open())
            presenter.close_menu()
            check("pause_released", not unreal.GameplayStatics.is_game_paused(world))
            finish()
    except Exception:
        finish(traceback.format_exc())

handle = unreal.register_slate_post_tick_callback(tick)
level_editor.editor_request_begin_play()





