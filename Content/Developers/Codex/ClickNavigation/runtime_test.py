"""Exercise real CharacterMovement / path following on the navigation playground."""
import unreal,time,json,traceback
from pathlib import Path
out=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()))/'Developers/Codex/ClickNavigation'
levels=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
assert not levels.is_in_play_in_editor()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()
world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
if '/NavigationTest/Maps/L_NavigationPlayground.' not in world.get_path_name():
    assert levels.load_level('/Game/Prototype/NavigationTest/Maps/L_NavigationPlayground')
_click_test={'started':time.monotonic(),'phase':'start','samples':[],'checks':{},'commands':[]}
_click_handle=None

def _ct_check(name,value):
    _click_test['checks'][name]=bool(value)
    assert value,name

def _ct_finish(error=None):
    if error: _click_test['error']=error
    _click_test['passed']=not error and all(_click_test['checks'].values())
    (out/'runtime.json').write_text(json.dumps(_click_test,indent=2),encoding='utf-8')
    unreal.unregister_slate_post_tick_callback(_click_handle)
    levels.editor_request_end_play()
    print('CLICK_NAVIGATION_RUNTIME:',_click_test['passed'],json.dumps(_click_test['checks']))

def _ct_phase(name,now):
    _click_test['phase']=name;_click_test['phase_started']=now

def _ct_request(nav,xyz):
    result=nav.try_move_to_location(unreal.Vector(*xyz))
    _click_test['commands'].append({'phase':_click_test['phase'],'goal':xyz,'result':str(result)})
    return result

def _ct_tick(dt):
    try:
        w=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
        if not w:
            if time.monotonic()-_click_test['started']>50: raise RuntimeError('PIE failed to start')
            return
        pc=unreal.GameplayStatics.get_player_controller(w,0)
        hero=unreal.GameplayStatics.get_player_character(w,0)
        if not pc or not hero:return
        nav=pc.get_component_by_class(unreal.TGClickNavigationComponent)
        assert nav,'ClickNavigation missing from possessed player controller'
        now=unreal.GameplayStatics.get_time_seconds(w)
        if now<0.6:return
        active=nav.get_editor_property('bHasActiveMove')
        p=hero.get_actor_location()
        phase=_click_test['phase']
        age=now-_click_test.get('phase_started',now)
        if not _click_test['samples'] or now-_click_test['samples'][-1]['time']>=0.2:
            _click_test['samples'].append({'time':round(now,3),'phase':phase,'hero':[p.x,p.y,p.z],'speed':hero.get_velocity().length(),'active':active})
        if phase=='start':
            _click_test['hero_start_z']=p.z
            _click_test['agent']={'capsule_radius':hero.capsule_component.get_scaled_capsule_radius(),'capsule_half_height':hero.capsule_component.get_scaled_capsule_half_height()}
            _ct_check('third_person_rejects_click_movement',_ct_request(nav,(-1800,200,0))==unreal.TGClickMoveResult.DISABLED and not active)
            pc.call_method('ToggleExplorationView')
            _ct_check('topdown_enables_navigation_without_global_move_lock',nav.get_editor_property('bNavigationEnabled') and not pc.is_move_input_ignored())
            _click_test['topdown_manual_start']=[p.x,p.y,p.z]
            _ct_phase('blocked_manual_input',now)
        elif phase=='blocked_manual_input':
            hero.call_method('Move',(1.0,0.0))
            if age<0.5:return
            start=_click_test['topdown_manual_start']
            _ct_check('topdown_blocks_manual_move_action',((p.x-start[0])**2+(p.y-start[1])**2)**0.5<1)
            _ct_check('wall_detour_command_accepted',_ct_request(nav,(-1800,200,0))==unreal.TGClickMoveResult.ACCEPTED)
            helper=unreal.get_default_object(unreal.load_class(None,'/Script/AIModule.AIBlueprintHelperLibrary'))
            path=helper.call_method('GetCurrentPath',(pc,))
            _ct_check('wall_detour_full_path',path and path.is_valid() and not path.is_partial() and len(path.path_points)>=3)
            _click_test['wall_path']=[[v.x,v.y,v.z] for v in path.path_points]
            before=nav.get_editor_property('CurrentDestination')
            _ct_check('closed_courtyard_rejected',_ct_request(nav,(1200,-700,0))==unreal.TGClickMoveResult.UNREACHABLE)
            _ct_check('isolated_island_rejected',_ct_request(nav,(4200,1000,0))==unreal.TGClickMoveResult.UNREACHABLE)
            _ct_check('off_navmesh_rejected',_ct_request(nav,(7000,7000,0))==unreal.TGClickMoveResult.OFF_NAVIGATION)
            after=nav.get_editor_property('CurrentDestination')
            _ct_check('invalid_commands_preserve_active_route',nav.get_editor_property('bHasActiveMove') and (after-before).length()<0.01)
            _ct_phase('wall_detour',now)
        elif phase=='wall_detour':
            if age>60: raise RuntimeError('Wall detour timed out')
            if not active:
                distance=((p.x+1800)**2+(p.y-200)**2)**0.5
                _click_test['wall_arrival_distance']=distance
                _ct_check('hero_reaches_goal_behind_wall',distance<45)
                samples=[s for s in _click_test['samples'] if s['phase']=='wall_detour']
                _ct_check('hero_moves_along_detour',any(s['speed']>20 for s in samples) and any(s['hero'][0]<-2630 or s['hero'][0]>-970 for s in samples))
                # Teleport only between independent scenarios; all measured route motion is engine path following.
                hero.set_actor_location(unreal.Vector(-730,650,_click_test['hero_start_z']),False,True)
                _ct_phase('passage_settle',now)
        elif phase=='passage_settle' and age>0.4:
            _ct_check('narrow_passage_command_accepted',_ct_request(nav,(-730,2150,0))==unreal.TGClickMoveResult.ACCEPTED)
            _ct_phase('narrow_passage',now)
        elif phase=='narrow_passage':
            if age>45:raise RuntimeError('Narrow passage timed out')
            if not active:
                distance=((p.x+730)**2+(p.y-2150)**2)**0.5
                _click_test['passage_arrival_distance']=distance
                _ct_check('hero_fits_and_reaches_goal_through_passage',distance<45)
                _ct_check('replacement_first_goal_accepted',_ct_request(nav,(-2400,-1900,0))==unreal.TGClickMoveResult.ACCEPTED)
                _ct_phase('replace_route',now)
        elif phase=='replace_route' and age>0.5:
            _ct_check('replacement_second_goal_accepted',_ct_request(nav,(-730,650,0))==unreal.TGClickMoveResult.ACCEPTED)
            dest=nav.get_editor_property('CurrentDestination')
            _ct_check('new_valid_command_replaces_destination',abs(dest.x+730)<0.1 and abs(dest.y-650)<0.1)
            nav.set_ui_blocked(True)
            _ct_check('opening_ui_cancels_route',not nav.get_editor_property('bHasActiveMove'))
            _ct_check('ui_blocks_new_commands',_ct_request(nav,(-730,650,0))==unreal.TGClickMoveResult.UI_BLOCKED)
            for _ in range(3):pc.call_method('ApplyExplorationViewInput')
            _ct_check('closing_ui_restores_click_mode_without_resuming_old_route',not nav.get_editor_property('bUIBlocked') and nav.get_editor_property('bNavigationEnabled') and not nav.get_editor_property('bHasActiveMove'))
            _ct_check('route_after_ui_accepted',_ct_request(nav,(-730,650,0))==unreal.TGClickMoveResult.ACCEPTED)
            _ct_phase('switch_during_move',now)
        elif phase=='switch_during_move' and age>0.5:
            _ct_check('moving_before_switch',active and hero.get_velocity().length()>50)
            pc.call_method('ToggleExplorationView')
            _ct_check('third_person_switch_cancels_route_and_unlocks_wasd',not nav.get_editor_property('bHasActiveMove') and not nav.get_editor_property('bNavigationEnabled') and not pc.is_move_input_ignored())
            _ct_phase('stopped',now)
        elif phase=='stopped' and age>0.4:
            _ct_check('hero_stops_after_mode_switch',hero.get_velocity().length()<5)
            _click_test['manual_start']=[p.x,p.y,p.z]
            _ct_phase('manual_movement',now)
        elif phase=='manual_movement':
            hero.call_method('Move',(1.0,0.0))
            if age>0.5:
                start=_click_test['manual_start']
                _ct_check('third_person_manual_movement_works',((p.x-start[0])**2+(p.y-start[1])**2)**0.5>10)
                _ct_finish();return
    except Exception:_ct_finish(traceback.format_exc())

_click_handle=unreal.register_slate_post_tick_callback(_ct_tick)
levels.editor_request_begin_play()
print('Scheduled runtime navigation checks: wall detour, unreachable goals, narrow passage, retarget, UI and V.')
