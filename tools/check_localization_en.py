"""Run in Unreal Editor with an isolated -UserDir and no active PIE session."""
import json
import re
import time
import traceback
from pathlib import Path

import unreal


PROJECT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
REPORT = PROJECT / "Saved" / "LocalizationQA" / "check_localization_en.json"
CAPTURES = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir())) / "LocalizationReview"
START_MENU = "/Game/Intro/L_MainMenu"
WORLD = "/Game/Prototype/MountainTraverse/Maps/L_MountainTraverse_Blockout"
SPELL_NAMES = {
    "FirePillar": ("Вогняний стовп", "Fire Pillar"),
    "FrostMissile": ("Крижаний снаряд", "Ice Shard"),
    "Rain": ("Злива", "Downpour"),
    "Oil": ("Калюжа олії", "Oil Spill"),
    "Poison": ("Поцілунок гадюки", "Viper's Kiss"),
    "Haste": ("Прискорення", "Haste"),
}
DIALOGUES = (
    "/Game/Prototype/Dialogue/DA_RecruiterDialogue",
    "/Game/Prototype/Dialogue/DA_VillagerDialogue",
    "/Game/Prototype/MountainTraverse/Quests/DA_MT_VillagerDialogue",
)
QUESTS = (
    "/Game/Prototype/Quests/DA_Quest_ClearPatrols",
    "/Game/Prototype/Quests/DA_Quest_VillagerTreasure",
    "/Game/Prototype/MountainTraverse/Quests/DA_MT_ClearPatrols",
    "/Game/Prototype/MountainTraverse/Quests/DA_MT_BuriedCache",
)
UA_UNITS = {"Селянин", "Вартовий", "Лучник", "Лицар", "Привид", "Зомбі", "Скелет-мечник", "Скелет-лучник"}
EN_UNITS = {"Peasant", "Guard", "Archer", "Knight", "Ghost", "Zombie", "Skeleton Swordsman", "Skeleton Archer"}
CYRILLIC = re.compile(r"[\u0400-\u052f]")
CPP_TEXTS = {
    ("Settings", "Title"): ("Налаштування", "Settings"),
    ("ExplorationMap", "MountainPass"): ("Гірський перевал", "Mountain Pass"),
    ("Save", "World"): ("Відкритий світ", "Open World"),
    ("CombatFeedback", "PlayerTurn"): ("ВАШ ХІД!", "YOUR TURN!"),
    ("CombatFeedback", "NotEnoughMana"): ("Недостатньо мани!", "Not enough mana!"),
}

levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
report = {"checks": {}, "texts": {}}
source_descriptions = {}
step = "launch"
since = time.monotonic()


def require(key, condition, details=None):
    report["checks"][key] = bool(condition)
    assert condition, f"{key}: {details!r}"


def child_widgets(owner):
    return {w.get_name(): w for w in unreal.ObjectIterator(unreal.Widget)
            if isinstance(w.get_outer(), unreal.WidgetTree) and w.get_outer().get_outer() == owner}


def click(button):
    button.get_editor_property("OnClicked").broadcast()


def capture(widget, name):
    CAPTURES.mkdir(parents=True, exist_ok=True)
    report.setdefault("captures", {})[name] = unreal.TGQuestJournalReview.screenshot(widget, str(CAPTURES / name))
    report.setdefault("viewports", {})[name] = list(widget.get_owning_player().get_viewport_size())


def settings():
    active = [w for w in unreal.ObjectIterator(unreal.TGSettingsWidget) if w.is_in_viewport()]
    assert len(active) == 1, active
    return active[0]


def main_button(caption):
    for row in unreal.ObjectIterator(unreal.TGFantasyMenuButton):
        children = child_widgets(row)
        if "Caption" in children and str(children["Caption"].get_text()) == caption:
            return children["FantasyButton"]
    return None


def switch(panel, language):
    children = child_widgets(panel)
    children["Language"].set_selected_index(language)
    click(children["ApplySettings"])


def find_localized(namespace, key, source=""):
    result = unreal.TextLibrary.find_text_in_localization_table(namespace, key, source)
    if isinstance(result, tuple):
        result = next((entry for entry in result if isinstance(entry, unreal.Text)), None)
    return str(result) if result is not None else None


def data_table_unit_names():
    table = unreal.load_asset("/Game/DT_HumanUnits")
    return {str(name) for name in unreal.TGWidgetEditingLibrary.get_unit_names(table)}


def data_texts(english):
    labels = [[] for _ in range(4)]
    dialogues, quests, spell_titles, spell_descriptions = labels
    for path in DIALOGUES:
        asset = unreal.load_asset(path)
        for node in asset.get_editor_property("nodes"):
            dialogues += [str(node.get_editor_property(prop)) for prop in ("speaker", "line")]
            dialogues += [str(choice.get_editor_property("text")) for choice in node.get_editor_property("choices")]
    for path in QUESTS:
        quest = unreal.load_asset(path)
        quests += [str(quest.get_editor_property(prop)) for prop in ("title", "description", "notification_title")]
        desc = quest.get_editor_property("description")
        if not english:
            source_descriptions[path] = desc
        if english:
            require("cached_quest_" + quest.get_name(), str(source_descriptions[path]) == str(desc), str(desc))
        for objective in quest.get_editor_property("objectives"):
            quests.append(str(objective.get_editor_property("text")))
            quests += [str(target.get_editor_property("label")) for target in objective.get_editor_property("targets")]
    for suffix, expected in SPELL_NAMES.items():
        asset_name = "BP_Spell_" + suffix
        spell_class = unreal.load_class(None, f"/Game/Blueprints/Spells/{asset_name}.{asset_name}_C")
        assert spell_class, asset_name
        spell = unreal.get_default_object(spell_class)
        spell_titles.append(str(spell.get_editor_property("spell_title")))
        spell_descriptions.append(str(spell.get_editor_property("spell_description")))
        require(suffix + ("_en" if english else "_uk"), spell_titles[-1] == expected[int(english)], spell_titles[-1])
    return {"dialogues": dialogues, "quests": quests, "spell_titles": spell_titles, "spell_descriptions": spell_descriptions}


def verify_data(english):
    language = "en" if english else "uk"
    groups = data_texts(english)
    units = data_table_unit_names()
    require("unit_names_" + language, units == (EN_UNITS if english else UA_UNITS), sorted(units))
    for kind, entries in groups.items():
        values = [entry for entry in entries if entry.strip()]
        require(f"{kind}_{language}", values and all(bool(CYRILLIC.search(entry)) != english for entry in values), values)
    for (namespace, key), pair in CPP_TEXTS.items():
        text = find_localized(namespace, key, pair[0])
        require(f"cpp_{namespace}_{key}_{language}", text == pair[int(english)], text)
    report["texts"][language] = groups


def finish(error=None):
    report["passed"] = error is None and all(report["checks"].values())
    report["error"] = error
    REPORT.parent.mkdir(parents=True, exist_ok=True)
    REPORT.write_text(json.dumps(report, ensure_ascii=False, indent=2), encoding="utf-8")
    unreal.unregister_slate_post_tick_callback(handle)
    if levels.is_in_play_in_editor():
        levels.editor_request_end_play()
    unreal.EditorPythonScripting.set_keep_python_script_alive(False)
    if error:
        unreal.log_error(error)


def tick(_):
    global step, since
    try:
        assert time.monotonic() - since < 90, f"Timeout: {step}"
        world = editor.get_game_world()
        if not world:
            return
        pc = unreal.GameplayStatics.get_player_controller(world, 0)
        if not pc:
            return
        level = unreal.GameplayStatics.get_current_level_name(world, True)
        if step == "launch":
            step, since = "main", time.monotonic()
            unreal.GameplayStatics.open_level(world, START_MENU)
        elif step == "main" and level == "L_MainMenu":
            opener = main_button("НАЛАШТУВАННЯ")
            if not opener:
                return
            menu = next(w for w in unreal.ObjectIterator(unreal.TGMainMenuWidget) if w.is_in_viewport())
            if tuple(pc.get_viewport_size()) != (1920, 1080):
                unreal.TGQuestJournalReview.resize_preview(menu, 1920, 1080)
            click(opener)
            verify_data(False)
            panel = settings()
            switch(panel, 1)
            require("main_live_en", bool(main_button("SETTINGS")))
            require("settings_live_en", str(child_widgets(panel)["SettingsTitle"].get_text()) == "Settings")
            verify_data(True)
            click(child_widgets(panel)["CloseSettings"])
            if tuple(pc.get_viewport_size()) != (1920, 1080):
                unreal.TGQuestJournalReview.resize_preview(menu, 1920, 1080)
            step, since = "capture_main", time.monotonic()
        elif step == "capture_main" and time.monotonic() - since > .4:
            menu = next(w for w in unreal.ObjectIterator(unreal.TGMainMenuWidget) if w.is_in_viewport())
            capture(menu, "main-en.png")
            step, since = "world", time.monotonic()
            unreal.GameplayStatics.open_level(world, WORLD)
        elif step == "world" and level == "L_MountainTraverse_Blockout":
            hud = unreal.TGExplorationHUDLibrary.get_presenter(pc)
            if not hud or not hud.get_editor_property("bHUDShown"):
                return
            button = child_widgets(hud.get_open_world_hud()).get("Btn_Spellbook")
            if not button:
                return
            click(button)
            step, since = "book", time.monotonic()
        elif step == "book" and time.monotonic() - since > .4:
            hud = unreal.TGExplorationHUDLibrary.get_presenter(pc)
            book = hud.get_active_menu()
            cards = [c for c in child_widgets(book).values()
                     if c.get_class().get_name() == "WBP_SpellCard_C" and c.get_visibility()
                     not in (unreal.SlateVisibility.HIDDEN, unreal.SlateVisibility.COLLAPSED)]
            names = [str(child_widgets(c)["TextBlock_SpellName"].get_text()) for c in cards]
            require("visible_spellbook_en", len(names) == 4 and set(names) <= {v[1] for v in SPELL_NAMES.values()}, names)
            capture(book, "spellbook-en.png")
            click(child_widgets(book)["Btn_CloseBook"])
            recruiter, = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.TGRecruiter)
            pawn = unreal.GameplayStatics.get_player_pawn(world, 0)
            pawn.set_actor_location(recruiter.get_actor_location() + unreal.Vector(110, 0, 65), False, True)
            step, since = "recruiter", time.monotonic()
        elif step == "recruiter" and time.monotonic() - since > .4:
            hud = unreal.TGExplorationHUDLibrary.get_presenter(pc)
            recruiter, = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.TGRecruiter)
            require("recruitment_opens", unreal.TGExplorationHUDLibrary.open_recruitment(pc, recruiter))
            step, since = "shop", time.monotonic()
        elif step == "shop" and time.monotonic() - since > .4:
            hud = unreal.TGExplorationHUDLibrary.get_presenter(pc)
            shop = hud.get_active_menu()
            require("recruitment_en", str(child_widgets(shop)["Text_Title"].get_text()) == "Recruit Troops")
            capture(shop, "recruitment-en.png")
            hud.close_menu()
            presenter = unreal.TGSaveMenuLibrary.get_presenter(pc)
            require("pause_settings_entry", presenter.open_menu(False))
            click(child_widgets(presenter.get_menu())["Btn_Settings"])
            panel = settings()
            switch(panel, 0)
            require("settings_live_uk", str(child_widgets(panel)["SettingsTitle"].get_text()) == "Налаштування")
            verify_data(False)
            click(child_widgets(panel)["CloseSettings"])
            presenter.close_menu()
            finish()
    except Exception:
        finish(traceback.format_exc())


assert not levels.is_in_play_in_editor()
unreal.EditorPythonScripting.set_keep_python_script_alive(True)
handle = unreal.register_slate_post_tick_callback(tick)
assert unreal.TGQuestJournalReview.start_preview_pie(1920, 1080)
