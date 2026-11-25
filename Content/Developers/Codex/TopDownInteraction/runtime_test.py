"""PIE navigation and real cursor traces; handlers are called without OS key injection."""
import unreal
import json
import time
import traceback
from pathlib import Path

_ti_out = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir())) / 'Developers/Codex/TopDownInteraction'
_ti_levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
assert not _ti_levels.is_in_play_in_editor()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()
_ti_bp = unreal.load_asset('/Game/ThirdPerson/Blueprints/BP_ThirdPersonPlayerController')
_ti_space = next(o.get_name() for o in unreal.ObjectIterator(unreal.Object) if o.get_outer() == _ti_bp.generated_class() and o.get_class().get_name() == 'Function' and o.get_name().startswith('InpActEvt_SpaceBar_'))
_ti = {'phase': 'start', 'started': time.monotonic(), 'checks': {}}

def _ti_check(name, value):
    _ti['checks'][name] = bool(value)
    assert value, name

def _ti_phase(name):
    _ti['phase'] = name
    _ti['since'] = time.monotonic()
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
    _ti['game_since'] = unreal.GameplayStatics.get_time_seconds(world)
    (_ti_out / 'runtime_progress.json').write_text(json.dumps(_ti, indent=2), encoding='utf-8')

def _ti_finish(error=None):
    if error: _ti['error'] = error
    _ti['passed'] = not error and all(_ti['checks'].values())
    (_ti_out / 'runtime.json').write_text(json.dumps(_ti, indent=2), encoding='utf-8')
    unreal.unregister_slate_post_tick_callback(_ti_handle)
    _ti_levels.editor_request_end_play()
    print('TOP_DOWN_INTERACTION', _ti['passed'], json.dumps(_ti['checks']))

def _ti_prop(obj, name): return obj.get_editor_property(name)
def _ti_vec(v): return [v.x, v.y, v.z]
def _ti_point(pc, npc):
    point = unreal.GameplayStatics.project_world_to_screen(pc, npc.get_actor_location() + unreal.Vector(0, 0, 100), True)
    size = unreal.WidgetLayoutLibrary.get_viewport_size(pc)
    assert point and 0 < point.x < size.x and 0 < point.y < size.y, (point, size)
    pc.set_mouse_location(round(point.x), round(point.y))
    return point

def _ti_tick(dt):
    try:
        if time.monotonic() - _ti.get('since', _ti['started']) > 90: raise RuntimeError('Timeout ' + _ti['phase'])
        world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
        if not world or unreal.GameplayStatics.get_time_seconds(world) < 1.2: return
        age = unreal.GameplayStatics.get_time_seconds(world) - _ti.get('game_since', 0)
        pc = unreal.GameplayStatics.get_player_controller(world, 0)
        hero = unreal.GameplayStatics.get_player_character(world, 0) if pc else None
        if not hero: return
        nav = pc.get_component_by_class(unreal.TGClickNavigationComponent)
        cam = pc.get_component_by_class(unreal.TGExplorationCameraComponent)
        hud = unreal.TGExplorationHUDLibrary.get_presenter(pc)
        npc = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.TGRecruiter)[0]
        mesh = next(c for c in npc.get_components_by_class(unreal.SkeletalMeshComponent) if c.get_name() == 'NPCMesh')
        phase = _ti['phase']
        _ti['last_sample'] = {'position': _ti_vec(hero.get_actor_location()), 'velocity': hero.get_velocity().length(), 'active': _ti_prop(nav, 'bHasActiveMove'), 'max_speed': _ti_prop(hero.character_movement, 'max_walk_speed'), 'move_ignored': pc.is_move_input_ignored(), 'game_age': age}
        if phase == 'start':
            nav.stop_current_action()
            _ti_check('stop_in_third_person_preserves_input', not _ti_prop(nav, 'bNavigationEnabled') and not pc.is_move_input_ignored())
            pc.call_method('ToggleExplorationView')
            hero.set_actor_location(unreal.Vector(-2400, -1500, 95), False, True)
            _ti['materials'] = [str(m) for m in mesh.get_materials()]
            _ti_phase('nav_ready')
        elif phase == 'nav_ready' and age > 1.5:
            result = nav.try_move_to_location(unreal.Vector(-1400, -1900, 0))
            if result == unreal.TGClickMoveResult.OFF_NAVIGATION: return
            _ti_check('run_route_accepted', result == unreal.TGClickMoveResult.ACCEPTED)
            _ti_phase('moving')
        elif phase == 'moving' and age > 0.35 and hero.get_velocity().length() > 100:
            _ti_check('character_really_moves', hero.get_velocity().length() > 100)
            pc.call_method(_ti_space, (unreal.Key(),))
            _ti_check('space_event_cancels_route_immediately', not _ti_prop(nav, 'bHasActiveMove') and hero.get_velocity().length() < 0.1)
            _ti['stopped'] = _ti_vec(hero.get_actor_location())
            _ti_phase('stopped')
        elif phase == 'stopped' and age > 0.5:
            _ti_check('space_has_no_residual_motion', (hero.get_actor_location() - unreal.Vector(*_ti['stopped'])).length() < 1)
            _ti_check('distant_interaction_queues_route', nav.try_interact_with_recruiter(npc) and _ti_prop(nav, 'PendingRecruiter') == npc)
            pc.call_method(_ti_space, (unreal.Key(),))
            _ti_check('space_cancels_pending_interaction', _ti_prop(nav, 'PendingRecruiter') is None and not _ti_prop(nav, 'bHasActiveMove'))
            _ti_phase('cancelled_interaction')
        elif phase == 'cancelled_interaction' and age > 0.5:
            _ti_check('cancelled_interaction_never_opens_shop', hud.get_active_menu() is None)
            _ti_check('pending_interaction_can_be_replaced', nav.try_interact_with_recruiter(npc))
            _ti_check('new_ground_command_clears_pending', nav.try_move_to_location(unreal.Vector(-1400, -1900, 0)) == unreal.TGClickMoveResult.ACCEPTED and _ti_prop(nav, 'PendingRecruiter') is None)
            nav.stop_current_action()
            _ti['npc_original'] = _ti_vec(npc.get_actor_location())
            npc.set_actor_location(unreal.Vector(4200, 1000, 0), False, True)
            _ti_phase('unreachable')
        elif phase == 'unreachable' and age > 0.5:
            _ti_check('replacement_route_accepted', nav.try_move_to_location(unreal.Vector(-1400, -1900, 0)) == unreal.TGClickMoveResult.ACCEPTED)
            destination = _ti_prop(nav, 'CurrentDestination')
            _ti_check('unreachable_npc_rejected', not nav.try_interact_with_recruiter(npc) and _ti_prop(nav, 'PendingRecruiter') is None)
            _ti_check('unreachable_npc_preserves_existing_route', _ti_prop(nav, 'bHasActiveMove') and (_ti_prop(nav, 'CurrentDestination') - destination).length() < 0.1)
            nav.stop_current_action()
            npc.set_actor_location(unreal.Vector(*_ti['npc_original']), False, True)
            hero.set_actor_location(unreal.Vector(-2250, -1500, 95), False, True)
            _ti_phase('positioned')
        elif phase == 'positioned' and age > 0.5:
            _ti_point(pc, npc)
            _ti_phase('hover')
        elif phase == 'hover' and age > 0.7:
            _ti_check('real_cursor_trace_hovers_recruiter', _ti_prop(cam, 'HoveredRecruiter') == npc)
            _ti_check('visible_mesh_gets_hover_overlay', mesh.get_overlay_material() == _ti_prop(npc, 'HoverMaterial') and mesh.get_overlay_material() is not None)
            _ti_check('base_materials_unchanged', _ti['materials'] == [str(m) for m in mesh.get_materials()])
            unreal.SystemLibrary.execute_console_command(world, 'Shot showui', pc)
            _ti_phase('capture')
        elif phase == 'capture' and age > 0.8:
            size = unreal.WidgetLayoutLibrary.get_viewport_size(world)
            pc.set_mouse_location(round(size.x * 0.15), round(size.y * 0.2))
            _ti_phase('unhover')
        elif phase == 'unhover' and age > 0.3:
            _ti_check('leaving_npc_clears_highlight', _ti_prop(cam, 'HoveredRecruiter') is None and mesh.get_overlay_material() is None)
            _ti_point(pc, npc)
            _ti_phase('right_click')
        elif phase == 'right_click' and age > 0.3:
            cam.begin_right_mouse_action()
            cam.end_right_mouse_action()
            _ti_check('short_rmb_queues_interaction_without_orbit', _ti_prop(nav, 'PendingRecruiter') == npc and not _ti_prop(cam, 'bOrbiting') and _ti_prop(pc, 'show_mouse_cursor'))
            _ti_phase('approach')
        elif phase == 'approach' and hud.get_active_menu():
            _ti_check('real_approach_opens_recruitment', hud.get_shop_presenter() is not None and npc.is_overlapping_actor(hero))
            _ti_check('shop_stops_route_and_clears_queue', not _ti_prop(nav, 'bHasActiveMove') and _ti_prop(nav, 'PendingRecruiter') is None)
            _ti_check('modal_blocks_new_interaction', not nav.try_interact_with_recruiter(npc))
            _ti_phase('modal')
        elif phase == 'modal' and age > 0.3:
            _ti_check('modal_clears_hover', _ti_prop(cam, 'HoveredRecruiter') is None and mesh.get_overlay_material() is None)
            cam.begin_right_mouse_action(); cam.end_right_mouse_action()
            _ti_check('modal_keeps_input_mode', _ti_prop(pc, 'show_mouse_cursor') and pc.is_move_input_ignored() and _ti_prop(nav, 'bUIBlocked'))
            hud.close_menu()
            _ti_phase('close')
        elif phase == 'close' and age > 0.6:
            _ti_check('close_restores_world_input', not _ti_prop(nav, 'bUIBlocked') and not pc.is_move_input_ignored())
            _ti_point(pc, npc)
            _ti_phase('drag')
        elif phase == 'drag' and age > 0.3:
            point = _ti_point(pc, npc)
            cam.begin_right_mouse_action()
            pc.set_mouse_location(round(point.x + 30), round(point.y + 15))
            cam.end_right_mouse_action()
            _ti_check('drag_release_does_not_interact', hud.get_active_menu() is None and _ti_prop(nav, 'PendingRecruiter') is None)
            _ti_check('orbit_still_available', cam.begin_orbit())
            rotation = pc.get_control_rotation()
            cam.rotate_camera(unreal.Vector2D(80, 0))
            _ti_check('orbit_sensitivity_preserved', abs(unreal.MathLibrary.normalize_axis(pc.get_control_rotation().yaw - rotation.yaw) - 80 * _ti_prop(cam, 'OrbitSensitivity')) < 0.1)
            cam.end_orbit()
            _ti_check('orbit_release_restores_pointer', _ti_prop(pc, 'show_mouse_cursor') and not _ti_prop(cam, 'bOrbiting'))
            _ti_phase('orbit_settled')
        elif phase == 'orbit_settled' and age > 0.5:
            _ti_point(pc, npc)
            _ti_phase('near_click')
        elif phase == 'near_click' and age > 0.3:
            cam.begin_right_mouse_action(); cam.end_right_mouse_action()
            _ti_check('near_rmb_opens_shop_immediately', hud.get_shop_presenter() is not None and _ti_prop(nav, 'PendingRecruiter') is None)
            hud.close_menu()
            _ti_phase('toggle')
        elif phase == 'toggle' and age > 0.5:
            pc.call_method('ToggleExplorationView')
            _ti_phase('third_person')
        elif phase == 'third_person' and age > 0.3:
            _ti_check('third_person_clears_hover_and_keeps_cursor_policy', _ti_prop(cam, 'HoveredRecruiter') is None and mesh.get_overlay_material() is None and not _ti_prop(pc, 'show_mouse_cursor'))
            _ti_finish()
    except Exception:
        _ti_finish(traceback.format_exc())

_ti_levels.editor_request_begin_play()
_ti_handle = unreal.register_slate_post_tick_callback(_ti_tick)
print('Started top-down interaction PIE checks.')
