"""PIE: context choices, deferred dispatch, dismiss/modal/view cleanup and real battle."""
import unreal
import json
import time
import traceback
from pathlib import Path

_cx_out = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir())) / 'Developers/Codex/TopDownInteraction'
_cx_screens = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir())) / 'Screenshots/WindowsEditor'
_cx_old_screens = {str(p) for p in _cx_screens.glob('*.png')}
_cx_levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
assert not _cx_levels.is_in_play_in_editor()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()
_cx_enemy_class = unreal.EditorAssetLibrary.load_blueprint_class('/Game/Prototype/Encounters/BP_WorldEncounter')
_cx_bp = unreal.load_asset('/Game/ThirdPerson/Blueprints/BP_ThirdPersonPlayerController')
_cx_space = next(o.get_name() for o in unreal.ObjectIterator(unreal.Object) if o.get_outer() == _cx_bp.generated_class() and o.get_class().get_name() == 'Function' and o.get_name().startswith('InpActEvt_SpaceBar_'))
_cx = {'phase': 'start', 'since': time.monotonic(), 'checks': {}}
_cx_mode = globals().pop('_context_menu_test_mode', None)
_cx_report = globals().pop('_context_menu_test_report', 'context_menu_runtime.json')
_cx_classes = globals().pop('_context_menu_test_classes', None)
_cx_real_buttons = globals().pop('_context_menu_real_buttons', False)

def _cx_p(o, n): return o.get_editor_property(n)
def _cx_check(n, value):
    _cx['checks'][n] = bool(value); assert value, n
def _cx_phase(n, world):
    _cx['phase'] = n; _cx['since'] = time.monotonic()
    _cx['game_since'] = unreal.GameplayStatics.get_time_seconds(world)
def _cx_finish(error=None):
    if error: _cx['error'] = error
    _cx['passed'] = not error and all(_cx['checks'].values())
    _cx['screenshots'] = sorted(str(p) for p in _cx_screens.glob('*.png') if str(p) not in _cx_old_screens)
    (_cx_out / _cx_report).write_text(json.dumps(_cx, indent=2), encoding='utf-8')
    unreal.unregister_slate_post_tick_callback(_cx_handle)
    _cx_levels.editor_request_end_play()
    print('WORLD_CONTEXT_MENU', _cx['passed'], json.dumps(_cx['checks']))
def _cx_point(pc, actor, z=100):
    point = unreal.GameplayStatics.project_world_to_screen(pc, actor.get_actor_location() + unreal.Vector(0, 0, z), True)
    size = unreal.WidgetLayoutLibrary.get_viewport_size(pc)
    assert point and 0 < point.x < size.x and 0 < point.y < size.y, (point, size)
    pc.set_mouse_location(round(point.x), round(point.y))
    return point
def _cx_click(cam):
    cam.begin_right_mouse_action(); cam.end_right_mouse_action()
def _cx_choose(menu):
    if _cx_real_buttons:
        delegate=menu.call_method('GetActionButton').get_editor_property('OnClicked')
        _cx_check('action_button_delegate_bound',delegate.is_bound())
        delegate.broadcast()
    else:menu.call_method('ChooseAction')
def _cx_dismiss(menu):
    if _cx_real_buttons:
        delegate=menu.get_editor_property('Btn_Dismiss').get_editor_property('OnClicked')
        _cx_check('outside_button_delegate_bound',delegate.is_bound())
        delegate.broadcast()
    else:menu.call_method('RequestClose')
def _cx_world_input(pc, nav):
    return not _cx_p(nav, 'bUIBlocked') and not pc.is_move_input_ignored() and pc.is_look_input_ignored() and _cx_p(pc, 'show_mouse_cursor')

def _cx_tick(dt):
    try:
        if time.monotonic() - _cx['since'] > 90: raise RuntimeError('Timeout ' + _cx['phase'])
        world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
        if not world: return
        name = unreal.GameplayStatics.get_current_level_name(world, True)
        if name != 'L_NavigationPlayground':
            _cx_check('selected_attack_reaches_real_battle', _cx['phase'] == 'final_approach' and name == 'L_BattleConstructorTest')
            _cx_check('army_locked_for_selected_attack', unreal.TGHeroStateLibrary.get_hero_state(world).is_army_battle_locked())
            _cx_finish(); return
        if unreal.GameplayStatics.get_time_seconds(world) < 1.5: return
        pc = unreal.GameplayStatics.get_player_controller(world, 0)
        hero = unreal.GameplayStatics.get_player_character(world, 0)
        if not pc or not hero: return
        cam = pc.get_component_by_class(unreal.TGExplorationCameraComponent)
        nav = pc.get_component_by_class(unreal.TGClickNavigationComponent)
        hud = unreal.TGExplorationHUDLibrary.get_presenter(pc)
        npc = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.TGRecruiter)[0]
        enemy = unreal.GameplayStatics.get_all_actors_of_class(world, _cx_enemy_class)[0]
        state = unreal.TGHeroStateLibrary.get_hero_state(world)
        _cx['last_navigation'] = {n: str(_cx_p(nav, n)) for n in ['bUIBlocked', 'bHasActiveMove', 'PendingEnemy', 'LastResult']}
        age = unreal.GameplayStatics.get_time_seconds(world) - _cx.get('game_since', 0)
        phase = _cx['phase']
        if phase == 'start':
            if _cx_mode is not None: cam.set_editor_property('bUseBlueprintContextMenu', _cx_mode)
            pc.call_method('ToggleExplorationView')
            hero.set_actor_location(unreal.Vector(-1930, -1500, 60), False, True)
            enemy.character_movement.disable_movement()
            _cx_phase('npc_positioned', world)
        elif phase == 'npc_positioned' and age > 0.7:
            _cx_point(pc, npc); _cx_phase('npc_open', world)
        elif phase == 'npc_open' and age > 0.3:
            _cx_click(cam)
            menu = cam.get_context_menu()
            _cx['first_menu_debug']={'in_viewport':menu.is_in_viewport() if menu else False,'owner_matches':menu.get_owning_player()==pc if menu else False,'context_target':str(cam.get_context_target())}
            _cx_check('rmb_opens_recruiter_context', menu is not None and cam.get_context_target() == npc)
            if _cx_mode is not None:
                expected='/Game/Prototype/UI/ContextMenu/WBP_WorldContextMenu.WBP_WorldContextMenu_C' if _cx_mode else '/Script/TheGame.TGWorldContextMenu'
                if _cx_classes:expected=_cx_classes['recruiter']
                _cx_check('selected_implementation_class_is_correct', menu.get_class().get_path_name() == expected)
                _cx_check('designer_mode_matches_switch', _cx_p(menu, 'bDesignerMenu') == _cx_mode)
            _cx_check('recruiter_action_caption', str(menu.call_method('GetActionText')) == 'Нанять войска' and not _cx_p(menu, 'bAttackAction'))
            _cx_check('opening_context_does_not_recruit', hud.get_active_menu() is None and _cx_p(nav, 'PendingRecruiter') is None)
            _cx_check('world_commands_blocked_under_context', nav.try_move_to_cursor() == unreal.TGClickMoveResult.UI_BLOCKED and not cam.begin_orbit())
            _cx_check('action_button_exists', menu.call_method('GetActionButton') is not None and menu.call_method('GetActionButton').get_is_enabled())
            _cx_phase('npc_capture', world)
        elif phase == 'npc_capture' and age > 0.5:
            _cx_check('context_remains_open_while_choosing', cam.get_context_menu() is not None)
            unreal.SystemLibrary.execute_console_command(world, 'Shot showui', pc)
            _cx_phase('npc_dismiss', world)
        elif phase == 'npc_dismiss' and age > 0.8:
            _cx_dismiss(cam.get_context_menu())
            _cx_check('dismiss_keeps_world_blocked_until_next_tick', cam.get_context_menu() is None and _cx_p(nav, 'bUIBlocked'))
            _cx_phase('dismissed', world)
        elif phase == 'dismissed' and age > 0.5:
            _cx_check('dismiss_restores_input_without_world_click', _cx_world_input(pc, nav) and not _cx_p(nav, 'bHasActiveMove') and hud.get_active_menu() is None)
            _cx_point(pc, npc); _cx_phase('npc_choose', world)
        elif phase == 'npc_choose' and age > 0.3:
            _cx_click(cam); _cx_choose(cam.get_context_menu())
            _cx_check('hire_dispatch_is_deferred', cam.get_context_menu() is None and hud.get_active_menu() is None and _cx_p(nav, 'bUIBlocked'))
            _cx_phase('shop_open', world)
        elif phase == 'shop_open' and hud.get_shop_presenter():
            _cx_check('hire_button_opens_recruitment', True)
            hud.close_menu(); _cx_phase('shop_closed', world)
        elif phase == 'shop_closed' and age > 0.7:
            _cx_check('shop_close_has_no_context_lock_leak', _cx_world_input(pc, nav))
            _cx_point(pc, npc); _cx_phase('external_modal', world)
        elif phase == 'external_modal' and age > 0.3:
            _cx_click(cam); hud.toggle_spellbook()
            _cx_check('another_modal_closes_context_first', cam.get_context_menu() is None and hud.get_active_menu() is not None and _cx_p(nav, 'bUIBlocked'))
            hud.close_menu(); _cx_phase('external_closed', world)
        elif phase == 'external_closed' and age > 0.7:
            _cx_check('external_modal_close_restores_world', _cx_world_input(pc, nav))
            _cx_point(pc, npc); _cx_phase('toggle', world)
        elif phase == 'toggle' and age > 0.3:
            _cx_click(cam)
            pc.call_method('ToggleExplorationView')
            _cx_check('v_closes_context_and_restores_third_person', cam.get_context_menu() is None and not _cx_p(cam, 'bTopDownCameraEnabled') and not pc.is_move_input_ignored() and not pc.is_look_input_ignored() and not _cx_p(pc, 'show_mouse_cursor'))
            pc.call_method('ToggleExplorationView')
            p = enemy.get_actor_location()
            hero.set_actor_location(unreal.Vector(p.x - 450, p.y, 60), False, True)
            state.try_add_units('Human_Peasant', 1)
            _cx_phase('enemy_positioned', world)
        elif phase == 'enemy_positioned' and age > 0.7:
            p = enemy.get_actor_location()
            _cx['enemy_probe_position'] = [p.x, p.y, p.z]
            # Read-only readiness check: do not create / warm a path follower before the UI choice.
            probe = unreal.NavigationSystemV1.project_point_to_navigation(world, unreal.Vector(p.x - 63, p.y, 10), None, None, unreal.Vector(30, 30, 80))
            _cx['navigation_probe'] = str(probe)
            if probe is None: return
            _cx_check('navigation_ready_before_attack_selection', abs(probe.x - (p.x - 63)) < 30 and abs(probe.y - p.y) < 30)
            _cx_point(pc, enemy, 60); _cx_phase('enemy_open', world)
        elif phase == 'enemy_open' and age > 0.3:
            _cx_click(cam); menu = cam.get_context_menu()
            _cx_check('rmb_opens_attack_context', menu is not None and cam.get_context_target() == enemy)
            if _cx_classes:_cx_check('enemy_uses_its_own_widget_class',menu.get_class().get_path_name()==_cx_classes['enemy'])
            _cx_check('enemy_action_caption', str(menu.call_method('GetActionText')) == 'Атаковать' and _cx_p(menu, 'bAttackAction'))
            _cx_check('opening_context_does_not_attack', _cx_p(nav, 'PendingEnemy') is None and not _cx_p(nav, 'bHasActiveMove') and not state.is_army_battle_locked())
            _cx_phase('enemy_capture', world)
        elif phase == 'enemy_capture' and age > 0.5:
            _cx_check('selected_enemy_keeps_red_outline', _cx_p(cam, 'HoveredEnemy') == enemy)
            unreal.SystemLibrary.execute_console_command(world, 'Shot showui', pc)
            _cx_phase('enemy_dismiss', world)
        elif phase == 'enemy_dismiss' and age > 0.8:
            _cx_dismiss(cam.get_context_menu()); _cx_phase('enemy_dismissed', world)
        elif phase == 'enemy_dismissed' and age > 0.5:
            _cx_check('dismissing_enemy_menu_does_not_attack', _cx_world_input(pc, nav) and _cx_p(nav, 'PendingEnemy') is None and not _cx_p(nav, 'bHasActiveMove'))
            point = _cx_point(pc, enemy, 60)
            cam.begin_right_mouse_action(); pc.set_mouse_location(round(point.x + 30), round(point.y + 15)); cam.end_right_mouse_action()
            _cx_check('drag_does_not_open_context', cam.get_context_menu() is None)
            _cx_check('camera_orbit_preserved', cam.begin_orbit()); cam.end_orbit()
            _cx_point(pc, enemy, 60); _cx_phase('attack_choose', world)
        elif phase == 'attack_choose' and age > 0.3:
            _cx_click(cam); _cx_choose(cam.get_context_menu())
            _cx_check('attack_dispatch_is_deferred', _cx_p(nav, 'PendingEnemy') is None and _cx_p(nav, 'bUIBlocked'))
            _cx_phase('attack_selected', world)
        elif phase == 'attack_selected' and _cx_p(nav, 'PendingEnemy') is not None:
            _cx_check('attack_button_queues_target_route', _cx_p(nav, 'PendingEnemy') == enemy and _cx_p(nav, 'bHasActiveMove') and _cx_world_input(pc, nav))
            pc.call_method(_cx_space, (unreal.Key(),))
            _cx_check('space_cancels_selected_attack', _cx_p(nav, 'PendingEnemy') is None and not _cx_p(nav, 'bHasActiveMove'))
            _cx_point(pc, enemy, 60); _cx_phase('final_choose', world)
        elif phase == 'final_choose' and age > 0.3:
            _cx_click(cam); _cx_choose(cam.get_context_menu())
            _cx_phase('final_approach', world)
    except Exception:
        _cx_finish(traceback.format_exc())

_cx_levels.editor_request_begin_play()
_cx_handle = unreal.register_slate_post_tick_callback(_cx_tick)
print('Started world context menu PIE checks.')
