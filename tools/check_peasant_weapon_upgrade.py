"""Run in Unreal Editor with a fresh, isolated -UserDir. Set TG_WEAPON_TEST_MAP=Playground to test the main-menu route."""

import json
import os
from pathlib import Path
import struct
import time
from traceback import format_exc
import zlib

import unreal as u


ROUTES = {
    "Mountain": ("/Game/Prototype/MountainTraverse/Maps/L_MountainTraverse_Blockout", "MT_BuriedCache"),
    "Playground": ("/Game/Prototype/NavigationTest/Maps/L_NavigationPlayground", "VillagerTreasure"),
}
route = os.environ.get("TG_WEAPON_TEST_MAP", "Mountain")
map_path, quest_id = ROUTES[route]
map_name = map_path.rsplit("/", 1)[1]
weapons = "/Game/Characters/Peasant/Weapons/"
PITCHFORK = weapons + "PitchFork/Meshy_AI_Rustic_Pitchfork_1008153322_texture"
SPEAR = weapons + "Spear/Meshy_AI_Ironwood_Spear_1008153403_texture"
PORTRAITS = "/Game/UI/UI_Images/ProfileUI/ProfileImages/"
PITCHFORK_PORTRAIT = PORTRAITS + "Gemini_Generated_Image_s3xqhss3xqhss3xq"
SPEAR_PORTRAIT = PORTRAITS + "Gemini_Generated_Image_or5115or5115or51"
PROFILE = "/Game/UI/WBP_UnitProfileWindow.WBP_UnitProfileWindow_C"
REWARD_UK = "Переозброєння селян на списи (+2 до атаки)"
REWARD_EN = "Peasants rearm with spears (+2 Attack)"
BEFORE = "QA_PeasantWeaponBefore"
AFTER = "QA_PeasantWeaponAfter"
SAVED = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_saved_dir()))

editor = u.get_editor_subsystem(u.UnrealEditorSubsystem)
levels = u.get_editor_subsystem(u.LevelEditorSubsystem)
subsystems = u.get_default_object(u.load_class(None, "/Script/Engine.SubsystemBlueprintLibrary"))
status = u.TGQuestStatus
report = {"quest_id": quest_id, "checks": {}, "formations": {}, "profiles": {}}
phase = "start"
since = time.monotonic()
battle_return = None
battle_check = None
start_position = None
base_socket = None


def check(name, condition, actual=None):
    report["checks"][name] = bool(condition)
    assert condition, f"{name}: {actual!r}"


def advance(next_phase):
    global phase, since
    phase, since = next_phase, time.monotonic()
    u.log(f"Peasant weapon PIE [{route}]: {phase}")


def check_save_file(slot):
    raw = (SAVED / "SaveGames/Campaign" / f"FG_{slot}.sav").read_bytes()
    magic, version, length, crc = struct.unpack_from("<IIII", raw)
    payload = raw[16:]
    check(f"{slot}_version_and_crc32", (magic, version, length, crc) ==
          (0x56475354, 1, len(payload), zlib.crc32(payload)))


def start_battle(gi, pawn, name, expected_mesh, expected_status, next_phase):
    global battle_return, battle_check
    battle_return = next_phase
    battle_check = (name, expected_mesh, expected_status)
    check(f"{name}_launches", gi.begin_encounter(f"QA_Peasant_{name}", pawn))
    advance("battle")


def socket_transform(component):
    location = component.get_editor_property("relative_location")
    rotation = component.get_editor_property("relative_rotation")
    scale = component.get_editor_property("relative_scale3d")
    return (location.x, location.y, location.z, rotation.roll, rotation.pitch, rotation.yaw, scale.x, scale.y, scale.z)


def package(asset):
    return asset.get_path_name().split(".", 1)[0] if asset else None


def current_portrait(image):
    brush = image.get_editor_property("brush")
    return package(u.WidgetLibrary.get_brush_resource_as_texture2d(brush))


def check_profile(widget, name, upgraded, attack_field, portrait_field):
    attack = str(widget.get_editor_property(attack_field).get_text())
    portrait = current_portrait(widget.get_editor_property(portrait_field))
    report["profiles"][name] = {"attack": attack, "portrait": portrait}
    check(f"{name}_attack", attack == ("4" if upgraded else "2"), attack)
    check(f"{name}_portrait", portrait == (SPEAR_PORTRAIT if upgraded else PITCHFORK_PORTRAIT), portrait)


def check_shop(hud, pc, name, upgraded):
    recruiter, = u.GameplayStatics.get_all_actors_of_class(pc, u.TGRecruiter)
    check(f"{name}_opens", u.TGExplorationHUDLibrary.open_recruitment(pc, recruiter))
    offers = recruiter.get_editor_property("Offers")
    index = next(i for i, offer in enumerate(offers) if str(offer.get_editor_property("UnitId")) == "Human_Peasant")
    hud.get_shop_presenter().select_offer(index)
    shop = hud.get_active_menu()
    widget = shop.get_editor_property("UnitProfile")
    check_profile(widget, name, upgraded, "Text_Attack", "Image_UnitPortrait")
    mini = shop.get_editor_property("MiniPortrait_Militia").get_dynamic_material()
    portrait = package(mini.get_texture_parameter_value("SourceImage"))
    check(f"{name}_mini_portrait", portrait == (SPEAR_PORTRAIT if upgraded else
                                                "/Game/UI/RecruitmentShop/Textures/T_Shop_MiniMilitia"), portrait)
    hud.close_menu()


def check_army_portrait(hud, name, upgraded):
    slot = hud.get_army_panel().get_editor_property("ArmySlot_0")
    material = slot.get_editor_property("Artwork").get_dynamic_material()
    names = u.MaterialEditingLibrary.get_texture_parameter_names(material)
    portraits = [package(material.get_texture_parameter_value(n)) for n in names]
    check(f"{name}_hud_portrait", (SPEAR_PORTRAIT if upgraded else PITCHFORK_PORTRAIT) in portraits, portraits)


def check_quest_reward(pc, quests, completed):
    name = "completed" if completed else "active"
    journal = u.TGQuestJournalLibrary.open_journal(pc)
    check(f"journal_{name}_opens", journal is not None)
    if completed:
        checkbox = journal.get_editor_property("Check_ShowCompleted")
        checkbox.get_editor_property("OnCheckStateChanged").broadcast(True)
    check(f"journal_{name}_selects", journal.set_selected_quest_id(quest_id))
    check(f"journal_{name}_shows_reward", REWARD_UK in str(journal.get_editor_property("Text_Reward").get_text()))
    u.TGQuestJournalLibrary.close_journal(pc)
    settings = u.get_default_object(u.WidgetLibrary).call_method("Create", (pc, u.TGSettingsWidget.static_class(), pc))
    language, = (w for w in u.ObjectIterator(u.ComboBoxString) if w.get_name() == "Language"
                 and isinstance(w.get_outer(), u.WidgetTree) and w.get_outer().get_outer() == settings)
    try:
        language.set_selected_index(1)
        settings.call_method("Apply")
        entry = next(e for e in quests.get_journal_entries(True) if str(e.quest_id) == quest_id)
        check(f"journal_{name}_english", REWARD_EN in str(entry.reward_text), str(entry.reward_text))
        giver, = u.GameplayStatics.get_all_actors_of_class(pc, u.TGQuestVillager)
        lines = giver.get_editor_property("Dialogue").get_editor_property("nodes")
        thanks, = (str(node.line) for node in lines if str(node.node_id) == "Thanks")
        check(f"dialogue_{name}_english", "proper spears" in thanks, thanks)
    finally:
        language.set_selected_index(0)
        settings.call_method("Apply")


def check_formation(world, pc, battle, quests):
    global base_socket
    name, expected_mesh, expected_status = battle_check
    check(f"{name}_quest_status", quests.get_quest_status(quest_id) == expected_status)
    peasants = [unit for unit in battle.get_editor_property("SpawnedSquads").values()
                if str(unit.get_editor_property("UnitID")) == "Human_Peasant" and unit.get_editor_property("TeamID") == 0]
    check(f"{name}_deployed_peasant", len(peasants) == 1, len(peasants))
    unit = peasants[0]
    upgraded = expected_status == status.COMPLETED
    attack = unit.get_editor_property("AttackRating")
    check(f"{name}_battle_attack", attack == (4 if upgraded else 2), attack)
    widget_class = u.load_class(None, PROFILE)
    widget = u.get_default_object(u.WidgetLibrary).call_method("Create", (world, widget_class, pc))
    widget.call_method("InitializeProfile", (unit,))
    check_profile(widget, name, upgraded, "Text_Attack", "Img_Portrait")
    hands = [component for component in unit.get_components_by_class(u.StaticMeshComponent)
             if str(component.get_attach_socket_name()) == "MainWeapon_Socket"]
    meshes = [component.get_editor_property("static_mesh").get_path_name().split(".", 1)[0] for component in hands]
    report["formations"][name] = meshes
    check(f"{name}_four_armed_soldiers", len(meshes) == 4 and all(mesh == expected_mesh for mesh in meshes), meshes)
    check(f"{name}_four_distinct_bodies", len({hand.get_attach_parent().get_path_name() for hand in hands}) == 4)
    check(f"{name}_valid_hand_sockets", all(hand.get_attach_parent().does_socket_exist("MainWeapon_Socket") for hand in hands))
    transforms = [socket_transform(hand) for hand in hands]
    if base_socket is None:
        base_socket = transforms[0]
    check(f"{name}_grip_matches_fork", all(all(abs(a - b) < 0.01 for a, b in zip(current, base_socket))
                                           for current in transforms), transforms)


def finish(error=None):
    report.update(passed=not error and all(report["checks"].values()), error=error, phase=phase)
    (SAVED / "peasant_weapon_upgrade.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
    u.unregister_slate_post_tick_callback(handle)
    levels.editor_request_end_play()
    u.EditorPythonScripting.set_keep_python_script_alive(False)
    if error:
        u.log_error(error)


def tick(_):
    global start_position, map_name
    try:
        age = time.monotonic() - since
        assert age < 95, f"Timeout in {phase}"
        world = editor.get_game_world()
        pc = u.GameplayStatics.get_player_controller(world, 0) if world else None
        if not pc:
            return
        gi = u.GameplayStatics.get_game_instance(world)
        quests = subsystems.call_method("GetGameInstanceSubsystem", (world, u.TGQuestSubsystem.static_class()))
        current_map = u.GameplayStatics.get_current_level_name(world, True)
        if phase == "new_campaign_menu" and current_map == "L_MainMenu" and u.GameplayStatics.get_time_seconds(world) > 0.8:
            for row in u.ObjectIterator(u.TGFantasyMenuButton):
                if row.get_owning_player() != pc:
                    continue
                fields = {w.get_name(): w for w in u.ObjectIterator(u.Widget)
                          if isinstance(w.get_outer(), u.WidgetTree) and w.get_outer().get_outer() == row}
                if "Caption" in fields and str(fields["Caption"].get_text()).casefold() == "нова гра":
                    fields["FantasyButton"].get_editor_property("OnClicked").broadcast()
                    advance("new_campaign_loaded")
                    break
            return
        if current_map != map_name and phase != "new_campaign_loaded":
            if phase != "battle":
                return
            battle = subsystems.call_method("GetWorldSubsystem", (world, u.TGBattleWorldSubsystem.static_class()))
            if battle and battle.is_battle_ready() and u.GameplayStatics.get_time_seconds(world) > 1.0:
                check_formation(world, pc, battle, quests)
                gi.auto_victory()
                if gi.last_battle_outcome == u.TGCampaignBattleOutcome.VICTORY:
                    advance(battle_return)
            return

        pawn = u.GameplayStatics.get_player_pawn(world, 0)
        hud = u.TGExplorationHUDLibrary.get_presenter(pc)
        if not pawn or not hud or not hud.get_editor_property("bHUDShown"):
            return
        save = subsystems.call_method("GetGameInstanceSubsystem", (world, u.TGCampaignSaveSubsystem.static_class()))
        army = u.TGHeroStateLibrary.get_hero_state(world)
        if not army or save.is_busy() or army.is_army_battle_locked():
            return

        if phase == "start" and save.can_save_campaign():
            check("quest_starts_available", quests.get_quest_status(quest_id) == status.AVAILABLE)
            check("no_army_models_in_overworld", not u.GameplayStatics.get_all_actors_of_class(world, u.TGUnit))
            start_position = pawn.get_actor_location()
            missing = max(0, 4 - army.get_unit_count("Human_Peasant"))
            if missing:
                check("four_peasants_recruited", army.try_add_units("Human_Peasant", missing) == u.TGHeroStateResult.SUCCESS)
            check("save_before_turn_in", save.save_campaign(BEFORE))
            check_save_file(BEFORE)
            recruiter, = u.GameplayStatics.get_all_actors_of_class(world, u.TGRecruiter)
            pawn.set_actor_location(recruiter.get_actor_location() + u.Vector(110, 0, 65), False, True)
            advance("shop_before")
        elif phase == "shop_before" and age > 0.6:
            check_shop(hud, pc, "shop_before", False)
            check_army_portrait(hud, "before", False)
            pawn.set_actor_location(start_position, False, True)
            start_battle(gi, pawn, "before", PITCHFORK, status.AVAILABLE, "approach_villager")
        elif phase == "approach_villager":
            giver, = u.GameplayStatics.get_all_actors_of_class(world, u.TGQuestVillager)
            pawn.set_actor_location(giver.get_actor_location() + u.Vector(-110, 0, 65), False, True)
            advance("accept")
        elif phase == "accept" and age > 0.45:
            giver, = u.GameplayStatics.get_all_actors_of_class(world, u.TGQuestVillager)
            check("real_giver_accepts_quest", quests.try_accept_quest(quest_id, giver))
            check_quest_reward(pc, quests, False)
            target_id = quests.get_quest_definition(quest_id).objectives[0].targets[0].target_id
            treasure = next(t for t in u.GameplayStatics.get_all_actors_of_class(world, u.TGBuriedTreasure)
                            if t.get_editor_property("treasure_id") == target_id)
            pawn.set_actor_location(treasure.get_actor_location() + u.Vector(45, 0, 70), False, True)
            advance("dig")
        elif phase == "dig" and age > 0.45:
            check("dig_via_exploration_hud", hud.dig_for_treasure())
            check("digging_alone_does_not_complete_quest", quests.get_quest_status(quest_id) == status.READY_TO_TURN_IN)
            hud.close_menu()
            giver, = u.GameplayStatics.get_all_actors_of_class(world, u.TGQuestVillager)
            pawn.set_actor_location(giver.get_actor_location() + u.Vector(-110, 0, 65), False, True)
            advance("turn_in")
        elif phase == "turn_in" and age > 0.45:
            giver, = u.GameplayStatics.get_all_actors_of_class(world, u.TGQuestVillager)
            check("opens_real_turn_in_dialogue", giver.try_keyboard_dialogue(pc))
            dialogue = hud.get_active_menu()
            check("turn_in_completes_quest", dialogue.select_choice(2) and quests.get_quest_status(quest_id) == status.COMPLETED)
            check("dialogue_explains_reward", "списи" in str(dialogue.get_editor_property("Text_Line").get_text()))
            hud.close_menu()
            advance("shop_after_move")
        elif phase == "shop_after_move" and age > 1.4:
            check_quest_reward(pc, quests, True)
            recruiter, = u.GameplayStatics.get_all_actors_of_class(world, u.TGRecruiter)
            pawn.set_actor_location(recruiter.get_actor_location() + u.Vector(110, 0, 65), False, True)
            advance("shop_after")
        elif phase == "shop_after" and age > 0.6:
            check_shop(hud, pc, "shop_after", True)
            check_army_portrait(hud, "after", True)
            pawn.set_actor_location(start_position, False, True)
            advance("save_after")
        elif phase == "save_after" and save.can_save_campaign():
            check("save_after_turn_in", save.save_campaign(AFTER))
            check_save_file(AFTER)
            start_battle(gi, pawn, "after", SPEAR, status.COMPLETED, "load_before")
        elif phase == "load_before":
            advance("before_loaded")
            check("load_earlier_slot", save.load_campaign(BEFORE))
        elif phase == "before_loaded":
            start_battle(gi, pawn, "earlier_slot", PITCHFORK, status.AVAILABLE, "load_after")
        elif phase == "load_after":
            advance("after_loaded")
            check("load_completed_slot", save.load_campaign(AFTER))
        elif phase == "after_loaded":
            start_battle(gi, pawn, "completed_slot", SPEAR, status.COMPLETED, "new_campaign")
        elif phase == "new_campaign":
            advance("new_campaign_menu")
            u.GameplayStatics.open_level(world, "/Game/Intro/L_MainMenu")
        elif phase == "new_campaign_loaded" and current_map != "L_MainMenu":
            previous_quest = quests.get_quest_status(quest_id)
            check("new_campaign_clears_completion", previous_quest in (status.UNAVAILABLE, status.AVAILABLE), previous_quest)
            check("new_campaign_resets_army", army.get_unit_count("Human_Peasant") == 1)
            missing = 4 - army.get_unit_count("Human_Peasant")
            if missing > 0:
                check("new_campaign_formation_size", army.try_add_units("Human_Peasant", missing) == u.TGHeroStateResult.SUCCESS)
            map_name = current_map
            start_battle(gi, pawn, "new_campaign", PITCHFORK, previous_quest, "finish")
        elif phase == "finish":
            finish()
    except Exception:
        finish(format_exc())


assert not levels.is_in_play_in_editor()
assert not (SAVED / "SaveGames/Campaign" / f"FG_{BEFORE}.sav").exists(), "Use a fresh -UserDir"
assert levels.load_level(map_path)
u.EditorPythonScripting.set_keep_python_script_alive(True)
handle = u.register_slate_post_tick_callback(tick)
levels.editor_request_begin_play()
