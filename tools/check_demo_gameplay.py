import hashlib
import json
from pathlib import Path
import time
import traceback

import unreal as u


project = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())).resolve()
saved = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_saved_dir())).resolve()
assert saved != project / 'Saved', 'Launch the editor with an isolated -UserDir.'
out = saved / 'DemoGameplay'
out.mkdir(parents=True, exist_ok=True)
levels = u.get_editor_subsystem(u.LevelEditorSubsystem)
edit = u.get_editor_subsystem(u.UnrealEditorSubsystem)
report = {'checks': {}, 'phase': 'world', 'passed': False}
context = {}
started = time.monotonic()

def hashes():
    return {f.name: hashlib.sha256(f.read_bytes()).hexdigest()
            for f in (saved / 'SaveGames/Campaign').glob('*.sav*')}

original_saves = hashes()

def check(key, value):
    report['checks'][key] = bool(value)
    assert value, key

def phase(name):
    global started
    report['phase'] = name
    started = time.monotonic()
    (out / 'demo_gameplay_progress.json').write_text(json.dumps(report, ensure_ascii=False, indent=2), encoding='utf-8')

def p(obj, name):
    return obj.get_editor_property(name)

def widgets(parent):
    return {w.get_name(): w for w in u.ObjectIterator(u.Widget)
            if isinstance(w.get_outer(), u.WidgetTree) and w.get_outer().get_outer() == parent}

def click(button):
    assert button.get_is_enabled() and p(button, 'OnClicked').is_bound(), button.get_name()
    p(button, 'OnClicked').broadcast()

def click_page(button):
    result = u.TGQuestJournalReview.pointer(button, .5, .5, 'click')
    assert result.startswith('Handled|') and 'SButton/' in result, result

def finish(error=None):
    if error:
        report['error'] = error
    report['checks']['user_saves_unchanged'] = original_saves == hashes()
    report['passed'] = not error and all(report['checks'].values())
    (out / 'demo_gameplay_result.json').write_text(json.dumps(report, ensure_ascii=False, indent=2), encoding='utf-8')
    u.unregister_slate_post_tick_callback(handle)
    if levels.is_in_play_in_editor():
        levels.editor_request_end_play()

def screenshot(widget, name):
    u.TGQuestJournalReview.screenshot(widget, str(out / name))

def current_cards(book):
    return [card for card in widgets(book).values()
            if isinstance(card, u.UserWidget) and card.get_class().get_name() == 'WBP_SpellCard_C'
            and card.get_visibility() not in (u.SlateVisibility.HIDDEN, u.SlateVisibility.COLLAPSED)]

def card_keys(cards):
    return [str(p(card, 'SpellKey')) for card in cards]

def tick(_):
    try:
        mode = report['phase']
        age = time.monotonic() - started
        assert age < 110, 'Timed out: ' + mode
        world = edit.get_game_world()
        if not world:
            return
        pc = u.GameplayStatics.get_player_controller(world, 0)
        if not pc:
            return
        pawn = u.GameplayStatics.get_player_pawn(world, 0)
        if not pawn:
            return
        if mode == 'world' and age > 1.5:
            check('demo_map', u.GameplayStatics.get_current_level_name(world, True) == 'L_MountainTraverse_Blockout')
            npc, = u.GameplayStatics.get_all_actors_of_class(world, u.TGQuestVillager)
            recruiter, = u.GameplayStatics.get_all_actors_of_class(world, u.TGRecruiter)
            body = p(npc, 'Body')
            check('villager_blocks_pawn', body.get_collision_response_to_channel(u.CollisionChannel.ECC_PAWN) == u.CollisionResponseType.ECR_BLOCK)
            check('villager_dialogue_zone_overlaps', p(npc, 'InterractionZone').get_collision_response_to_channel(u.CollisionChannel.ECC_PAWN) == u.CollisionResponseType.ECR_OVERLAP)
            cap = pawn.get_component_by_class(u.CapsuleComponent)
            center = npc.get_actor_location() + u.Vector(0, 0, cap.get_scaled_capsule_half_height() + 8)
            pawn.set_actor_location(center - u.Vector(173, 0, 0), False, True)
            impact = pawn.set_actor_location(center + u.Vector(173, 0, 0), True, False)
            hit = impact.to_tuple()
            report['collider_sweep'] = {'result': str(hit), 'position': str(pawn.get_actor_location()), 'target': str(center)}
            check('pawn_sweep_hits_villager', hit[0] and hit[10] == body and 25 < center.x - pawn.get_actor_location().x < 130)
            check('villager_still_in_interaction_range', npc.is_in_interaction_range(pawn))
            mesh, = [c for c in recruiter.get_components_by_class(u.SkeletalMeshComponent) if c.get_name() == 'NPCMesh']
            _, recruiter_bounds, _ = u.SystemLibrary.get_component_bounds(mesh)
            hero_mesh = pawn.get_component_by_class(u.SkeletalMeshComponent)
            _, hero_bounds, _ = u.SystemLibrary.get_component_bounds(hero_mesh)
            report['height_cm'] = {'recruiter_body_bounds': 2 * recruiter_bounds.z, 'hero_body_bounds': 2 * hero_bounds.z}
            check('recruiter_visual_scaled', abs(p(mesh, 'relative_scale3d').x - .80134236) < .001)
            check('recruiter_proportional', .73 < recruiter_bounds.z / hero_bounds.z < 1.2)
            crystals = u.GameplayStatics.get_all_actors_of_class(world, u.TGGuardedCrystal)
            check('crystal_hints_hidden', len(crystals) > 0 and all(not p(c, 'Hint').is_visible() for c in crystals))
            check('crystals_keep_guardians', all(str(p(c, 'GuardianId')) != 'None' and not p(c, 'bShattered') for c in crystals))
            hud = u.TGExplorationHUDLibrary.get_presenter(pc)
            click(widgets(hud.get_open_world_hud())['Btn_Spellbook'])
            phase('world_book')
        elif mode == 'world_book' and age > .4:
            hud = u.TGExplorationHUDLibrary.get_presenter(pc)
            book = hud.get_active_menu()
            check('real_exploration_book', book and book.get_class().get_name() == 'WBP_Spellbook_C')
            spells = set(map(str, p(book, 'PlayerSpells')))
            catalog = set(map(str, u.TGExplorationHUDLibrary.get_spellbook_catalog(pc).keys()))
            check('exploration_catalog', len(spells) == 6 and spells == catalog)
            context['keys'] = list(spells)
            cards = current_cards(book)
            context['first_page'] = card_keys(cards)
            check('exploration_book_first_page', len(cards) == len(set(context['first_page'])) == 4)
            check('first_page_read_only', all(not widgets(c)['Btn_SelectSpell'].get_is_enabled() for c in cards))
            check('hud_does_not_cover_book', hud.get_open_world_hud().get_visibility() == u.SlateVisibility.COLLAPSED)
            check('spell_titles_in_ukrainian', all(any(ch in str(widgets(c)['TextBlock_SpellName'].get_text()) for ch in 'абвгґдеєжзиіїй') for c in cards))
            screenshot(book, 'demo_spellbook_page1.png')
            click_page(widgets(book)['Btn_NextPage'])
            phase('second_page')
        elif mode == 'second_page' and age > .4:
            hud = u.TGExplorationHUDLibrary.get_presenter(pc)
            book = hud.get_active_menu()
            cards = current_cards(book)
            check('exploration_book_second_page', len(cards) == 2 and set(card_keys(cards) + context['first_page']) == set(context['keys']))
            check('second_page_read_only', all(not widgets(c)['Btn_SelectSpell'].get_is_enabled() for c in cards))
            screenshot(book, 'demo_spellbook_page2.png')
            click_page(widgets(book)['Btn_PrevPage'])
            check('can_flip_back', card_keys(current_cards(book)) == context['first_page'])
            click(widgets(book)['Btn_CloseBook'])
            check('spellbook_closes', hud.get_active_menu() is None)
            check('hud_returns_on_close', hud.get_open_world_hud().get_visibility() == u.SlateVisibility.SELF_HIT_TEST_INVISIBLE)
            candidates = u.GameplayStatics.get_all_actors_of_class(world, u.TGBuriedTreasure)
            treasure = next(t for t in candidates if p(t, 'bEnabled') and not t.is_collected())
            context['treasure'] = treasure
            pawn.set_actor_location(treasure.get_actor_location() + u.Vector(45, 0, 70), False, True)
            phase('treasure')
        elif mode == 'treasure' and age > .45:
            hud = u.TGExplorationHUDLibrary.get_presenter(pc)
            check('shovel_detects_treasure', context['treasure'].can_be_dug_by(pc))
            click(widgets(hud.get_open_world_hud())['Btn_Dig'])
            phase('treasure_popup')
        elif mode == 'treasure_popup' and age > .4:
            hud = u.TGExplorationHUDLibrary.get_presenter(pc)
            found = hud.get_active_menu()
            check('real_treasure_widget', found and found.get_class().get_name() == 'WBP_TreasureFound_C')
            labels = widgets(found)
            check('treasure_ui_ukrainian', [str(labels[n].get_text()) for n in ('Text_Title', 'Text_RewardCaption', 'Text_Close')]
                  == ['Скарб знайдено!', 'Знайдено:', 'Продовжити'])
            check('real_treasure_amount_displayed', int(str(labels['Text_Amount'].get_text()).replace(' ', '').replace('\xa0', ''))
                  == p(context['treasure'], 'GoldAmount'))
            screenshot(found, 'demo_treasure_uk.png')
            click(labels['Btn_Close'])
            phase('start_battle')
        elif mode == 'start_battle' and age > .5:
            hero = u.TGHeroStateLibrary.get_hero_state(pc)
            if not hero.get_army():
                hero.try_add_units('Human_Archer', 2)
            game = u.GameplayStatics.get_game_instance(pc)
            check('existing_battle_entry', game.begin_encounter('DemoSpellbookReview', pawn))
            phase('battle')
        elif mode == 'battle' and isinstance(pc, u.TGPlayerController) and age > 1.2:
            main_hud = next((w for w in u.ObjectIterator(u.UserWidget)
                             if w.get_world() == world and w.get_class().get_name() == 'WBP_MainHUD_C'), None)
            if not main_hud:
                return
            buttons = widgets(main_hud)
            book_button = next(b for name,b in buttons.items() if isinstance(b, u.Button) and 'book' in name.lower())
            click(book_button)
            phase('battle_book')
        elif mode == 'battle_book' and age > .45:
            book = next(w for w in u.ObjectIterator(u.UserWidget)
                        if w.get_world() == world and w.get_class().get_name() == 'WBP_Spellbook_C' and w.is_in_viewport())
            check('battle_catalog_matches', set(map(str, p(book, 'PlayerSpells'))) == set(context['keys']))
            cards = current_cards(book)
            check('battle_selection_available', any(widgets(card)['Btn_SelectSpell'].get_is_enabled() for card in cards))
            valid_card = next(card for card in cards if widgets(card)['Btn_SelectSpell'].get_is_enabled())
            click(widgets(valid_card)['Btn_SelectSpell'])
            check('battle_spell_selection_preserved', str(p(pc,'SelectedSpellName')) == str(p(valid_card,'SpellKey')))
            finish()
    except Exception:
        finish(traceback.format_exc())

assert not levels.is_in_play_in_editor()
assert 'L_MountainTraverse_Blockout' in edit.get_editor_world().get_path_name()
handle = u.register_slate_post_tick_callback(tick)
phase('world')
levels.editor_request_begin_play()
