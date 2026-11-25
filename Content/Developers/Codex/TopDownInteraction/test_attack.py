"""PIE: real RMB attack, cancellation, unreachable/moving targets and battle travel."""
import unreal
import json
import time
import math
import traceback
from pathlib import Path

_ak_out = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir())) / 'Developers/Codex/TopDownInteraction'
_ak_levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
assert not _ak_levels.is_in_play_in_editor()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()
_ak_enemy_class = unreal.EditorAssetLibrary.load_blueprint_class('/Game/Prototype/Encounters/BP_WorldEncounter')
_ak_bp = unreal.load_asset('/Game/ThirdPerson/Blueprints/BP_ThirdPersonPlayerController')
_ak_space = next(o.get_name() for o in unreal.ObjectIterator(unreal.Object) if o.get_outer() == _ak_bp.generated_class() and o.get_class().get_name() == 'Function' and o.get_name().startswith('InpActEvt_SpaceBar_'))
_ak = {'phase': 'start', 'since': time.monotonic(), 'checks': {}}

def _ak_p(o, n): return o.get_editor_property(n)
def _ak_xyz(v): return [v.x, v.y, v.z]
def _ak_check(n, value):
    _ak['checks'][n] = bool(value)
    assert value, n
def _ak_phase(n, world):
    _ak['phase'] = n; _ak['since'] = time.monotonic()
    _ak['game_since'] = unreal.GameplayStatics.get_time_seconds(world)
def _ak_finish(error=None):
    if error: _ak['error'] = error
    _ak['passed'] = not error and all(_ak['checks'].values())
    (_ak_out / 'attack_runtime.json').write_text(json.dumps(_ak, indent=2), encoding='utf-8')
    unreal.unregister_slate_post_tick_callback(_ak_handle)
    _ak_levels.editor_request_end_play()
    print('RMB_ATTACK', _ak['passed'], json.dumps(_ak['checks']))
def _ak_point(pc, actor, z=60):
    point = unreal.GameplayStatics.project_world_to_screen(pc, actor.get_actor_location() + unreal.Vector(0, 0, z), True)
    size = unreal.WidgetLayoutLibrary.get_viewport_size(pc)
    assert point and 0 < point.x < size.x and 0 < point.y < size.y, (point, size)
    pc.set_mouse_location(round(point.x), round(point.y))
    return point
def _ak_click(cam):
    cam.begin_right_mouse_action(); cam.end_right_mouse_action()
def _ak_away(nav, hero):
    p = hero.get_actor_location()
    return nav.try_move_to_location(unreal.Vector(p.x - 200, p.y, 0)) == unreal.TGClickMoveResult.ACCEPTED

def _ak_tick(dt):
    try:
        if time.monotonic() - _ak['since'] > 90: raise RuntimeError('Timeout ' + _ak['phase'])
        world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
        if not world: return
        name = unreal.GameplayStatics.get_current_level_name(world, True)
        if name != 'L_NavigationPlayground':
            _ak_check('battle_started_only_after_attack_approach', _ak['phase'] == 'final_approach' and name == 'L_BattleConstructorTest')
            _ak_check('campaign_army_locked_for_real_battle', unreal.TGHeroStateLibrary.get_hero_state(world).is_army_battle_locked())
            _ak_finish(); return
        if unreal.GameplayStatics.get_time_seconds(world) < 1.5: return
        pc = unreal.GameplayStatics.get_player_controller(world, 0)
        hero = unreal.GameplayStatics.get_player_character(world, 0)
        if not pc or not hero: return
        nav = pc.get_component_by_class(unreal.TGClickNavigationComponent)
        cam = pc.get_component_by_class(unreal.TGExplorationCameraComponent)
        hud = unreal.TGExplorationHUDLibrary.get_presenter(pc)
        state = unreal.TGHeroStateLibrary.get_hero_state(world)
        enemy = unreal.GameplayStatics.get_all_actors_of_class(world, _ak_enemy_class)[0]
        npc = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.TGRecruiter)[0]
        age = unreal.GameplayStatics.get_time_seconds(world) - _ak.get('game_since', 0)
        phase = _ak['phase']
        if phase == 'start':
            _ak_check('third_person_rejects_click_attack', not nav.try_attack_enemy(enemy))
            pc.call_method('ToggleExplorationView')
            hero.set_actor_location(unreal.Vector(-1930, -1500, 60), False, True)
            enemy.character_movement.disable_movement()
            _ak['enemy_origin'] = _ak_xyz(enemy.get_actor_location())
            _ak_phase('npc_ready', world)
        elif phase == 'npc_ready' and age > 0.7:
            _ak_point(pc, npc, 100); _ak_phase('npc_click', world)
        elif phase == 'npc_click' and age > 0.3:
            _ak_click(cam)
            _ak_check('recruiter_rmb_still_opens_shop', hud.get_shop_presenter() is not None)
            _ak_check('modal_rejects_attack', not nav.try_attack_enemy(enemy))
            hud.close_menu(); _ak_phase('shop_closed', world)
        elif phase == 'shop_closed' and age > 0.7:
            p = enemy.get_actor_location()
            hero.set_actor_location(unreal.Vector(p.x - 450, p.y, 60), False, True)
            _ak_phase('enemy_ready', world)
        elif phase == 'enemy_ready' and age > 0.7:
            _ak_check('ground_route_before_attack_accepted', _ak_away(nav, hero))
            goal = _ak_xyz(_ak_p(nav, 'CurrentDestination'))
            _ak_check('empty_army_cannot_attack', not nav.try_attack_enemy(enemy) and _ak_p(nav, 'PendingEnemy') is None)
            _ak_check('rejected_attack_preserves_route', _ak_p(nav, 'bHasActiveMove') and (_ak_p(nav, 'CurrentDestination') - unreal.Vector(*goal)).length() < 1)
            nav.stop_current_action()
            state.try_add_units('Human_Peasant', 1)
            _ak_check('temporary_pie_squad_ready', state.get_unit_count('Human_Peasant') == 1)
            _ak_point(pc, enemy); _ak_phase('drag', world)
        elif phase == 'drag' and age > 0.3:
            point = _ak_point(pc, enemy)
            cam.begin_right_mouse_action()
            pc.set_mouse_location(round(point.x + 30), round(point.y + 15))
            cam.end_right_mouse_action()
            _ak_check('camera_drag_does_not_attack', _ak_p(nav, 'PendingEnemy') is None and not _ak_p(nav, 'bHasActiveMove'))
            _ak_point(pc, enemy); _ak_phase('attack_click', world)
        elif phase == 'attack_click' and age > 0.3:
            _ak_click(cam)
            _ak_check('real_rmb_queues_attack_route', _ak_p(nav, 'PendingEnemy') == enemy and _ak_p(nav, 'bHasActiveMove'))
            _ak_phase('moving_attack', world)
        elif phase == 'moving_attack' and age > 0.4 and hero.get_velocity().length() > 30:
            pc.call_method(_ak_space, (unreal.Key(),))
            _ak['stopped'] = _ak_xyz(hero.get_actor_location())
            _ak_check('space_clears_attack_and_motion', _ak_p(nav, 'PendingEnemy') is None and not _ak_p(nav, 'bHasActiveMove') and hero.get_velocity().length() < 0.1)
            _ak_phase('stopped', world)
        elif phase == 'stopped' and age > 0.5:
            _ak_check('cancelled_attack_stays_stopped', (hero.get_actor_location() - unreal.Vector(*_ak['stopped'])).length() < 1 and not state.is_army_battle_locked())
            _ak_check('attack_can_be_reissued', nav.try_attack_enemy(enemy))
            _ak_check('new_ground_command_clears_attack', _ak_away(nav, hero) and _ak_p(nav, 'PendingEnemy') is None)
            nav.stop_current_action()
            _ak_check('attack_before_modal_accepted', nav.try_attack_enemy(enemy))
            hud.toggle_spellbook()
            _ak_check('opening_modal_cancels_attack', _ak_p(nav, 'PendingEnemy') is None and not _ak_p(nav, 'bHasActiveMove'))
            hud.close_menu(); _ak_phase('unreachable_setup', world)
        elif phase == 'unreachable_setup' and age > 0.7:
            enemy.set_actor_location(unreal.Vector(4200, 1000, 88), False, True)
            _ak_phase('unreachable', world)
        elif phase == 'unreachable' and age > 0.5:
            _ak_check('route_before_unreachable_attack_accepted', _ak_away(nav, hero))
            goal = _ak_xyz(_ak_p(nav, 'CurrentDestination'))
            _ak_check('unreachable_enemy_attack_rejected', not nav.try_attack_enemy(enemy) and _ak_p(nav, 'PendingEnemy') is None)
            _ak_check('unreachable_enemy_preserves_route', _ak_p(nav, 'bHasActiveMove') and (_ak_p(nav, 'CurrentDestination') - unreal.Vector(*goal)).length() < 1)
            nav.stop_current_action()
            enemy.set_actor_location(unreal.Vector(*_ak['enemy_origin']), False, True)
            hero.set_actor_location(unreal.Vector(_ak['enemy_origin'][0] - 450, _ak['enemy_origin'][1], 60), False, True)
            _ak_phase('final_positioned', world)
        elif phase == 'final_positioned' and age > 0.7:
            _ak_point(pc, enemy); _ak_phase('final_click', world)
        elif phase == 'final_click' and age > 0.3:
            _ak_click(cam)
            _ak_check('final_rmb_selects_enemy', _ak_p(nav, 'PendingEnemy') == enemy)
            _ak['initial_attack_goal'] = _ak_xyz(_ak_p(nav, 'CurrentDestination'))
            _ak_phase('move_enemy', world)
        elif phase == 'move_enemy' and age > 0.4:
            p = enemy.get_actor_location()
            enemy.set_actor_location(unreal.Vector(p.x + 300, p.y, p.z), False, True)
            _ak_phase('repath', world)
        elif phase == 'repath' and age > 0.7:
            _ak_check('moving_enemy_updates_attack_destination', _ak_p(nav, 'PendingEnemy') == enemy and (_ak_p(nav, 'CurrentDestination') - unreal.Vector(*_ak['initial_attack_goal'])).length() > 100)
            _ak_phase('final_approach', world)
    except Exception:
        _ak_finish(traceback.format_exc())

_ak_levels.editor_request_begin_play()
_ak_handle = unreal.register_slate_post_tick_callback(_ak_tick)
print('Started RMB attack PIE checks.')
