"""PIE: closer recruiter approach and real pursuit into the smaller combat trigger."""
import unreal
import json
import time
import traceback
import math
from pathlib import Path

_rr_out = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir())) / 'Developers/Codex/TopDownInteraction'
_rr_levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
assert not _rr_levels.is_in_play_in_editor()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()
_rr_enemy_class = unreal.EditorAssetLibrary.load_blueprint_class('/Game/Prototype/Encounters/BP_WorldEncounter')
_rr = {'phase': 'start', 'since': time.monotonic(), 'checks': {}, 'samples': []}

def _rr_check(name, value):
    _rr['checks'][name] = bool(value)
    assert value, name

def _rr_distance(a, b):
    delta = a.get_actor_location() - b.get_actor_location()
    return math.hypot(delta.x, delta.y)

def _rr_phase(name, world):
    _rr['phase'] = name
    _rr['since'] = time.monotonic()
    _rr['game_since'] = unreal.GameplayStatics.get_time_seconds(world)

def _rr_finish(error=None):
    if error: _rr['error'] = error
    _rr['passed'] = not error and all(_rr['checks'].values())
    (_rr_out / 'ranges_runtime.json').write_text(json.dumps(_rr, indent=2), encoding='utf-8')
    unreal.unregister_slate_post_tick_callback(_rr_handle)
    _rr_levels.editor_request_end_play()
    print('PROXIMITY_RUNTIME', _rr['passed'], json.dumps(_rr['checks']))

def _rr_tick(dt):
    try:
        if time.monotonic() - _rr['since'] > 90: raise RuntimeError('Timeout: ' + _rr['phase'])
        world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
        if not world: return
        name = unreal.GameplayStatics.get_current_level_name(world, True)
        gi = unreal.GameplayStatics.get_game_instance(world)
        if name != 'L_NavigationPlayground':
            if _rr['phase'] == 'chase':
                _rr_check('closer_enemy_really_starts_battle', name == 'L_BattleConstructorTest')
                _rr_finish()
            return
        if unreal.GameplayStatics.get_time_seconds(world) < 1.5: return
        pc = unreal.GameplayStatics.get_player_controller(world, 0)
        hero = unreal.GameplayStatics.get_player_character(world, 0)
        if not pc or not hero: return
        npc = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.TGRecruiter)[0]
        enemy = unreal.GameplayStatics.get_all_actors_of_class(world, _rr_enemy_class)[0]
        nav = pc.get_component_by_class(unreal.TGClickNavigationComponent)
        hud = unreal.TGExplorationHUDLibrary.get_presenter(pc)
        age = unreal.GameplayStatics.get_time_seconds(world) - _rr.get('game_since', 0)
        phase = _rr['phase']
        if phase == 'start':
            pc.call_method('ToggleExplorationView')
            hero.set_actor_location(unreal.Vector(-2000, -1500, 60), False, True)
            _rr_phase('outside_npc', world)
        elif phase == 'outside_npc' and age > 0.7:
            _rr_check('old_npc_distance_no_longer_interacts', not npc.is_overlapping_actor(hero) and not hud.open_recruitment(npc))
            _rr_check('closer_npc_approach_accepted', nav.try_interact_with_recruiter(npc))
            _rr_phase('npc_approach', world)
        elif phase == 'npc_approach' and hud.get_shop_presenter():
            distance = _rr_distance(hero, npc)
            _rr['shop_open_distance_cm'] = distance
            _rr_check('shop_opens_only_after_closer_approach', distance < 160 and npc.is_overlapping_actor(hero))
            hud.close_menu()
            _rr_phase('closed', world)
        elif phase == 'closed' and age > 0.7:
            # Hold the enemy still to check a distance that used to trigger a fight.
            enemy.character_movement.disable_movement()
            point = enemy.get_actor_location()
            hero.set_actor_location(unreal.Vector(point.x - 175, point.y, 60), False, True)
            state = unreal.TGHeroStateLibrary.get_hero_state(world)
            state.try_add_units('Human_Peasant', 1)
            _rr_check('temporary_pie_army_ready', state.get_unit_count('Human_Peasant') == 1)
            _rr_phase('outer_battle_range', world)
        elif phase == 'outer_battle_range' and age > 0.8:
            spheres = {s.get_name(): s for s in enemy.get_components_by_class(unreal.SphereComponent)}
            _rr_check('enemy_still_detects_player', spheres['DetectionZone'].is_overlapping_actor(hero))
            _rr_check('old_battle_distance_no_longer_triggers', not unreal.TGHeroStateLibrary.get_hero_state(world).is_army_battle_locked() and not spheres['BattleTrigger'].is_overlapping_actor(hero))
            _rr_check('smaller_battle_sphere_used_at_runtime', abs(spheres['BattleTrigger'].get_unscaled_sphere_radius() - 90) < 0.1)
            enemy.character_movement.set_movement_mode(unreal.MovementMode.MOVE_WALKING)
            _rr_phase('chase', world)
        elif phase == 'chase':
            distance = _rr_distance(enemy, hero)
            _rr['samples'].append({'distance_cm': distance, 'enemy_speed': enemy.get_velocity().length()})
    except Exception:
        _rr_finish(traceback.format_exc())

_rr_levels.editor_request_begin_play()
_rr_handle = unreal.register_slate_post_tick_callback(_rr_tick)
print('Started closer interaction / battle proximity checks.')
