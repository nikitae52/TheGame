"""PIE integration: zoom/orbit, UI isolation, per-command pace, mode restoration."""
import unreal,json,time,traceback
from pathlib import Path
out=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()))/'Developers/Codex/CameraAndPace'
levels=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
assert not levels.is_in_play_in_editor()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()
_cp_menu_class=unreal.EditorAssetLibrary.load_blueprint_class('/Game/Prototype/UI/WBP_RecruitmentMenu')
_cp_widgetlib=unreal.get_default_object(unreal.load_class(None,'/Script/UMG.WidgetBlueprintLibrary'))
_cp={'started':time.monotonic(),'phase':0,'checks':{},'samples':[]}
_cp_handle=None
_cp_menu=None

def _cp_check(name,result):
    _cp['checks'][name]=bool(result)
    assert result,name

def _cp_end(error=None):
    global _cp_menu
    if _cp_menu:_cp_menu.remove_from_parent();_cp_menu=None
    if error:_cp['error']=error
    _cp['passed']=not error and all(_cp['checks'].values())
    (out/'runtime.json').write_text(json.dumps(_cp,indent=2),encoding='utf-8')
    unreal.unregister_slate_post_tick_callback(_cp_handle)
    levels.editor_request_end_play()
    print('CAMERA_AND_PACE_RUNTIME:',_cp['passed'],json.dumps(_cp['checks']))

def _cp_tick(dt):
    global _cp_menu
    try:
        world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
        if not world:
            if time.monotonic()-_cp['started']>45:raise RuntimeError('PIE did not start')
            return
        pc=unreal.GameplayStatics.get_player_controller(world,0)
        hero=unreal.GameplayStatics.get_player_character(world,0)
        if not pc or not hero:return
        cam=pc.get_component_by_class(unreal.TGExplorationCameraComponent)
        nav=pc.get_component_by_class(unreal.TGClickNavigationComponent)
        boom=hero.get_component_by_class(unreal.SpringArmComponent)
        assert cam and nav and boom
        now=unreal.GameplayStatics.get_time_seconds(world)
        if now-_cp.get('last',0)<0.8:return
        _cp['last']=now
        phase=_cp['phase']
        rot=pc.get_control_rotation()
        _cp['samples'].append({'phase':phase,'arm':boom.get_editor_property('target_arm_length'),
                              'target_arm':cam.get_editor_property('DesiredArmLength'),
                              'rotation':[unreal.MathLibrary.normalize_axis(rot.pitch),rot.yaw,rot.roll],
                              'max_walk_speed':hero.character_movement.get_editor_property('max_walk_speed'),
                              'velocity':hero.get_velocity().length(),
                              'walk_command':nav.get_editor_property('bWalkToDestination')})
        if phase==0:
            initial=cam.get_editor_property('DesiredArmLength')
            cam.zoom_camera(1)
            _cp_check('camera_controls_disabled_in_third_person',not cam.get_editor_property('bTopDownCameraEnabled') and not cam.begin_orbit() and abs(cam.get_editor_property('DesiredArmLength')-initial)<0.01)
            pc.set_control_rotation(unreal.Rotator(pitch=-17,yaw=37,roll=0))
            boom.set_editor_property('target_arm_length',317.0)
            pc.call_method('ToggleExplorationView')
            size=unreal.WidgetLayoutLibrary.get_viewport_size(world)
            pc.set_mouse_location(round(size.x*0.55),round(size.y*0.6))
        elif phase==1:
            _cp_check('topdown_camera_enabled',cam.get_editor_property('bTopDownCameraEnabled'))
            _cp_check('springarm_collision_preserved',boom.get_editor_property('do_collision_test'))
            before=boom.get_editor_property('target_arm_length')
            cam.zoom_camera(1)
            target=cam.get_editor_property('DesiredArmLength')
            _cp['zoom_in_target']=target
            _cp_check('wheel_in_reduces_target_distance',abs(target-(before-120))<0.1)
            _cp_check('zoom_changes_target_before_actual_arm',abs(boom.get_editor_property('target_arm_length')-before)<0.1)
        elif phase==2:
            _cp_check('zoom_smoothly_reaches_target',abs(boom.get_editor_property('target_arm_length')-_cp['zoom_in_target'])<2)
            _cp_check('rmb_begins_orbit',cam.begin_orbit() and cam.get_editor_property('bOrbiting') and not pc.get_editor_property('show_mouse_cursor'))
            original=pc.get_control_rotation()
            cam.rotate_camera(unreal.Vector2D(80,40))
            actual=pc.get_control_rotation()
            _cp_check('orbit_changes_yaw_and_pitch',abs(unreal.MathLibrary.normalize_axis(actual.yaw-original.yaw)-20)<0.1 and abs(unreal.MathLibrary.normalize_axis(actual.pitch)-(-50))<0.1)
            cam.rotate_camera(unreal.Vector2D(0,100000))
            _cp_check('orbit_upper_pitch_limited',abs(unreal.MathLibrary.normalize_axis(pc.get_control_rotation().pitch)+25)<0.1)
            cam.rotate_camera(unreal.Vector2D(0,-100000))
            _cp_check('orbit_lower_pitch_limited',abs(unreal.MathLibrary.normalize_axis(pc.get_control_rotation().pitch)+80)<0.1)
            cam.rotate_camera(unreal.Vector2D(0,120))
            _cp['saved_orbit']=[-50,57,0]
            cam.end_orbit()
            _cp_check('rmb_release_restores_cursor',not cam.get_editor_property('bOrbiting') and pc.get_editor_property('show_mouse_cursor'))
            cam.zoom_camera(1000)
            _cp_check('zoom_minimum_limited',abs(cam.get_editor_property('DesiredArmLength')-400)<0.1)
        elif phase==3:
            _cp_check('zoom_reaches_minimum',abs(boom.get_editor_property('target_arm_length')-400)<2)
            cam.zoom_camera(-1000)
            _cp_check('zoom_maximum_limited',abs(cam.get_editor_property('DesiredArmLength')-2200)<0.1)
        elif phase==4:
            _cp_check('zoom_reaches_maximum',abs(boom.get_editor_property('target_arm_length')-2200)<2)
            _cp_menu=_cp_widgetlib.call_method('Create',(world,_cp_menu_class,pc))
            assert _cp_menu
            _cp_menu.add_to_viewport(500)
            size=unreal.WidgetLayoutLibrary.get_viewport_size(world)
            pc.set_mouse_location(round(size.x/2),round(size.y/2))
        elif phase==5:
            before=cam.get_editor_property('DesiredArmLength')
            cam.zoom_camera(1)
            _cp_check('wheel_over_ui_ignored',abs(cam.get_editor_property('DesiredArmLength')-before)<0.1)
            _cp_check('rmb_over_ui_ignored',not cam.begin_orbit())
            _cp_check('movement_click_over_ui_ignored',nav.try_move_to_cursor()==unreal.TGClickMoveResult.UI_BLOCKED)
            _cp_menu.remove_from_parent();_cp_menu=None
            _cp_check('plain_click_command_accepted',nav.try_move_to_location(unreal.Vector(-1400,-1900,0))==unreal.TGClickMoveResult.ACCEPTED)
        elif phase==6:
            cap=hero.character_movement.get_editor_property('max_walk_speed')
            _cp['run_velocity']=hero.get_velocity().length()
            _cp_check('default_command_runs',not nav.get_editor_property('bWalkToDestination') and abs(cap-250.1523)<0.1 and _cp['run_velocity']>190)
            _cp_check('walking_command_accepted',nav.try_move_to_location_with_pace(unreal.Vector(-1400,-1900,0),True)==unreal.TGClickMoveResult.ACCEPTED)
        elif phase==7:
            cap=hero.character_movement.get_editor_property('max_walk_speed')
            _cp['walk_velocity']=hero.get_velocity().length()
            _cp_check('walking_pace_persists_without_holding_ctrl',nav.get_editor_property('bWalkToDestination') and abs(cap-94.515)<0.1 and 50<_cp['walk_velocity']<115)
            _cp_check('running_is_faster_than_walking',_cp['run_velocity']>2*_cp['walk_velocity'])
            _cp_check('invalid_run_command_rejected',nav.try_move_to_location(unreal.Vector(4200,1000,0))==unreal.TGClickMoveResult.UNREACHABLE)
            _cp_check('invalid_command_preserves_walking_pace',nav.get_editor_property('bWalkToDestination'))
            _cp_check('next_plain_command_accepted',nav.try_move_to_location(unreal.Vector(-1400,-1900,0))==unreal.TGClickMoveResult.ACCEPTED)
        elif phase==8:
            _cp_check('next_plain_command_restores_running',not nav.get_editor_property('bWalkToDestination') and hero.get_velocity().length()>190)
            pc.call_method('ToggleExplorationView')
        elif phase==9:
            rot=pc.get_control_rotation()
            _cp_check('third_person_angle_and_distance_restored',abs(boom.get_editor_property('target_arm_length')-317)<0.1 and abs(unreal.MathLibrary.normalize_axis(rot.pitch)+17)<0.1 and abs(rot.yaw-37)<0.1)
            _cp_check('camera_and_route_disabled_in_third_person',not cam.get_editor_property('bTopDownCameraEnabled') and not nav.get_editor_property('bHasActiveMove'))
            _cp_check('third_person_manual_speed_preserved',abs(hero.character_movement.get_editor_property('max_walk_speed')-94.515)<0.1)
            pc.call_method('ToggleExplorationView')
        elif phase==10:
            rot=pc.get_control_rotation()
            _cp_check('topdown_zoom_and_orbit_remembered',abs(boom.get_editor_property('target_arm_length')-2200)<2 and abs(unreal.MathLibrary.normalize_axis(rot.pitch)+50)<0.1 and abs(rot.yaw-57)<0.1)
            # A modal UI must terminate a drag without replacing its UIOnly input mode.
            _cp_check('orbit_before_modal_begins',cam.begin_orbit())
            nav.set_ui_blocked(True)
            _cp_widgetlib.call_method('SetInputMode_UIOnlyEx',(pc,None,unreal.MouseLockMode.DO_NOT_LOCK,False))
        elif phase==11:
            _cp_check('modal_ui_aborts_orbit',not cam.get_editor_property('bOrbiting'))
            _cp_check('modal_ui_retains_input_isolation',nav.try_move_to_location(unreal.Vector(-1400,-1900,0))==unreal.TGClickMoveResult.UI_BLOCKED)
            pc.call_method('ApplyExplorationViewInput')
        elif phase==12:
            _cp_check('closing_ui_restores_camera_mode',cam.get_editor_property('bTopDownCameraEnabled') and not nav.get_editor_property('bUIBlocked') and pc.get_editor_property('show_mouse_cursor'))
            pc.call_method('ToggleExplorationView')
            _cp_end();return
        _cp['phase']+=1
    except Exception:_cp_end(traceback.format_exc())

_cp_handle=unreal.register_slate_post_tick_callback(_cp_tick)
levels.editor_request_begin_play()
print('Scheduled camera zoom/orbit and movement pace checks.')
