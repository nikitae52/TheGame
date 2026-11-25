"""PIE: E policy, real cursor label / enemy outline, modal cleanup and restoration."""
import unreal
import json
import time
import traceback
from pathlib import Path

_hp_out = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir())) / 'Developers/Codex/TopDownInteraction'
_hp_screens = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir())) / 'Screenshots/WindowsEditor'
_hp_old_screens = {str(p) for p in _hp_screens.glob('*.png')}
_hp_levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
assert not _hp_levels.is_in_play_in_editor()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()
_hp_bp = unreal.load_asset('/Game/ThirdPerson/Blueprints/BP_ThirdPersonPlayerController')
_hp_enemy_class = unreal.EditorAssetLibrary.load_blueprint_class('/Game/Prototype/Encounters/BP_WorldEncounter')
_hp_e = next(o.get_name() for o in unreal.ObjectIterator(unreal.Object) if o.get_outer() == _hp_bp.generated_class() and o.get_class().get_name() == 'Function' and o.get_name().startswith('InpActEvt_E_'))
_hp = {'phase': 'start', 'since': time.monotonic(), 'checks': {}}

def _hp_p(obj, name): return obj.get_editor_property(name)
def _hp_check(name, value):
    _hp['checks'][name] = bool(value)
    assert value, name
def _hp_phase(name, world):
    _hp['phase'] = name; _hp['since'] = time.monotonic()
    _hp['game_since'] = unreal.GameplayStatics.get_time_seconds(world)
def _hp_finish(error=None):
    if error: _hp['error'] = error
    _hp['passed'] = not error and all(_hp['checks'].values())
    _hp['screenshots'] = sorted(str(p) for p in _hp_screens.glob('*.png') if str(p) not in _hp_old_screens)
    (_hp_out / 'hover_presentation_runtime.json').write_text(json.dumps(_hp, indent=2), encoding='utf-8')
    unreal.unregister_slate_post_tick_callback(_hp_handle)
    _hp_levels.editor_request_end_play()
    print('HOVER_PRESENTATION', _hp['passed'], json.dumps(_hp['checks']))
def _hp_point(pc, actor, z):
    point = unreal.GameplayStatics.project_world_to_screen(pc, actor.get_actor_location() + unreal.Vector(0, 0, z), True)
    size = unreal.WidgetLayoutLibrary.get_viewport_size(pc)
    assert point and 0 < point.x < size.x and 0 < point.y < size.y, (point, size)
    pc.set_mouse_location(round(point.x), round(point.y))
def _hp_depth(enemy):
    return {m.get_name(): [bool(_hp_p(m, 'render_custom_depth')), _hp_p(m, 'custom_depth_stencil_value')] for m in enemy.get_components_by_class(unreal.MeshComponent)}

def _hp_tick(dt):
    try:
        if time.monotonic() - _hp['since'] > 90: raise RuntimeError('Timeout ' + _hp['phase'])
        world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
        if not world or unreal.GameplayStatics.get_time_seconds(world) < 1.5: return
        pc = unreal.GameplayStatics.get_player_controller(world, 0)
        hero = unreal.GameplayStatics.get_player_character(world, 0)
        if not pc or not hero: return
        cam = pc.get_component_by_class(unreal.TGExplorationCameraComponent)
        hud = unreal.TGExplorationHUDLibrary.get_presenter(pc)
        npc = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.TGRecruiter)[0]
        enemy = unreal.GameplayStatics.get_all_actors_of_class(world, _hp_enemy_class)[0]
        age = unreal.GameplayStatics.get_time_seconds(world) - _hp.get('game_since', 0)
        phase = _hp['phase']
        if phase == 'start':
            hero.set_actor_location(unreal.Vector(-1930, -1500, 60), False, True)
            _hp['enemy_depth_before'] = _hp_depth(enemy)
            _hp_phase('third_e', world)
        elif phase == 'third_e' and age > 0.7:
            _hp_check('third_person_keyboard_prompt_visible', npc.get_component_by_class(unreal.WidgetComponent).is_visible())
            _hp_check('near_recruiter_reference_exists', _hp_p(pc, 'CurrentRecruiter') == npc)
            pc.call_method(_hp_e, (unreal.Key(),))
            _hp_check('third_person_e_still_opens_recruitment', hud.get_shop_presenter() is not None)
            hud.close_menu(); _hp_phase('closed_third', world)
        elif phase == 'closed_third' and age > 0.7:
            pc.call_method('ToggleExplorationView')
            _hp_phase('topdown', world)
        elif phase == 'topdown' and age > 0.7:
            _hp_check('topdown_hides_old_keyboard_prompt', not npc.get_component_by_class(unreal.WidgetComponent).is_visible())
            pc.call_method(_hp_e, (unreal.Key(),))
            _hp_check('topdown_e_does_not_open_recruitment', hud.get_active_menu() is None)
            _hp_point(pc, npc, 100)
            _hp_phase('npc_hover', world)
        elif phase == 'npc_hover' and age > 0.6:
            label = cam.get_hover_label()
            _hp_check('recruiter_hover_label_visible', _hp_p(cam, 'HoveredRecruiter') == npc and label is not None and label.is_in_viewport() and label.get_visibility() == unreal.SlateVisibility.HIT_TEST_INVISIBLE)
            unreal.SystemLibrary.execute_console_command(world, 'Shot showui', pc)
            _hp_phase('npc_capture', world)
        elif phase == 'npc_capture' and age > 0.8:
            cam.begin_right_mouse_action(); cam.end_right_mouse_action()
            _hp_check('topdown_rmb_still_opens_recruitment', hud.get_shop_presenter() is not None)
            _hp_phase('modal', world)
        elif phase == 'modal' and age > 0.5:
            _hp_check('modal_hides_hover_label', cam.get_hover_label().get_visibility() == unreal.SlateVisibility.COLLAPSED)
            hud.close_menu(); _hp_phase('prepare_enemy', world)
        elif phase == 'prepare_enemy' and age > 0.7:
            enemy.character_movement.disable_movement()
            p = enemy.get_actor_location()
            hero.set_actor_location(unreal.Vector(p.x - 450, p.y, 60), False, True)
            _hp_phase('enemy_positioned', world)
        elif phase == 'enemy_positioned' and age > 0.7:
            _hp_point(pc, enemy, 60)
            _hp_phase('enemy_hover', world)
        elif phase == 'enemy_hover' and age > 0.8:
            _hp_check('real_cursor_trace_hovers_enemy', _hp_p(cam, 'HoveredEnemy') == enemy)
            hover = enemy.get_component_by_class(unreal.TGEnemyHoverComponent)
            _hp_check('enemy_highlight_component_active', hover is not None and _hp_p(hover, 'bHighlighted'))
            _hp_check('outline_volume_has_visible_pawn_owner', any(p.get_owner() == hero and _hp_p(p, 'enabled') for p in hero.get_components_by_class(unreal.PostProcessComponent)))
            _hp_check('enemy_meshes_use_red_outline_stencil', any(v == [True, 251] for v in _hp_depth(enemy).values()))
            _hp_check('enemy_does_not_show_recruiter_label', cam.get_hover_label().get_visibility() == unreal.SlateVisibility.COLLAPSED)
            unreal.SystemLibrary.execute_console_command(world, 'Shot showui', pc)
            _hp_phase('enemy_capture', world)
        elif phase == 'enemy_capture' and age > 0.8:
            pc.set_mouse_location(100, 100)
            _hp_phase('enemy_unhover', world)
        elif phase == 'enemy_unhover' and age > 0.5:
            _hp_check('leaving_enemy_restores_custom_depth', _hp_p(cam, 'HoveredEnemy') is None and _hp_depth(enemy) == _hp['enemy_depth_before'])
            _hp_point(pc, enemy, 60)
            _hp_phase('enemy_rehover', world)
        elif phase == 'enemy_rehover' and age > 0.5:
            _hp_check('enemy_can_be_hovered_again', _hp_p(cam, 'HoveredEnemy') == enemy)
            hud.toggle_spellbook(); _hp_phase('book', world)
        elif phase == 'book' and age > 0.5:
            _hp_check('modal_clears_enemy_outline', _hp_p(cam, 'HoveredEnemy') is None and _hp_depth(enemy) == _hp['enemy_depth_before'])
            hud.close_menu(); _hp_phase('close_book', world)
        elif phase == 'close_book' and age > 0.7:
            pc.call_method('ToggleExplorationView'); _hp_phase('back_third', world)
        elif phase == 'back_third' and age > 0.5:
            _hp_check('third_person_has_no_enemy_outline', _hp_p(cam, 'HoveredEnemy') is None and _hp_depth(enemy) == _hp['enemy_depth_before'])
            _hp_finish()
    except Exception:
        _hp_finish(traceback.format_exc())

_hp_levels.editor_request_begin_play()
_hp_handle = unreal.register_slate_post_tick_callback(_hp_tick)
print('Started hover presentation / E input PIE checks.')
