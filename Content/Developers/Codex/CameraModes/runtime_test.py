"""PIE integration checks for the saved camera Blueprint, without asset mutations."""
import unreal, json, time, traceback
from pathlib import Path
out=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()))/'Developers/Codex/CameraModes'
level=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
assert not level.is_in_play_in_editor()
world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages(), 'Do not switch away from an unsaved map'
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages(), 'Do not test unsaved assets'
_cam_previous_world=world.get_path_name().split('.')[0]
assert level.load_level('/Game/Prototype/NavigationTest/Maps/L_NavigationPlayground')
_cam_test={'started':time.monotonic(),'phase':0,'samples':[],'checks':{},'original_world':_cam_previous_world}
_cam_test_handle=None

def _cam_snapshot(pc,hero,boom):
    rotation=pc.get_control_rotation()
    view=pc.player_camera_manager.get_camera_location()
    return {'mode':pc.get_editor_property('IsTopDownView'),
            'cursor':pc.get_editor_property('show_mouse_cursor'),
            'ignore_look':pc.is_look_input_ignored(),
            'arm':boom.get_editor_property('target_arm_length'),
            'rotation':[rotation.pitch,rotation.yaw,rotation.roll],
            'camera':[view.x,view.y,view.z],
            'collision':boom.get_editor_property('do_collision_test'),
            'camera_channel':str(boom.get_editor_property('probe_channel'))}

def _cam_finish(error=None):
    global _cam_test_handle
    if error: _cam_test['error']=error
    _cam_test['passed']=not error and all(_cam_test['checks'].values())
    (out/'runtime.json').write_text(json.dumps(_cam_test,indent=2),encoding='utf-8')
    unreal.unregister_slate_post_tick_callback(_cam_test_handle)
    level.editor_request_end_play()
    print('CAMERA_TOGGLE_RUNTIME:',_cam_test['passed'],json.dumps(_cam_test['checks']))

def _cam_tick(dt):
    try:
        world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
        if not world:
            if time.monotonic()-_cam_test['started']>45: raise RuntimeError('No PIE world')
            return
        pc=unreal.GameplayStatics.get_player_controller(world,0)
        hero=unreal.GameplayStatics.get_player_character(world,0)
        if not pc or not hero: return
        boom=hero.get_component_by_class(unreal.SpringArmComponent)
        assert boom, 'Hero camera boom missing'
        now=unreal.GameplayStatics.get_time_seconds(world)
        if 'ready' not in _cam_test: _cam_test['ready']=now
        if now-_cam_test.get('last',_cam_test['ready'])<0.65: return
        _cam_test['last']=now
        sample=_cam_snapshot(pc,hero,boom)
        phase=_cam_test['phase']
        sample['phase']=phase
        _cam_test['samples'].append(sample)
        if phase==0:
            _cam_test['checks']['starts_in_third_person']=not sample['mode'] and not sample['cursor'] and not sample['ignore_look']
            pc.set_control_rotation(unreal.Rotator(pitch=-17,yaw=37,roll=0))
            boom.set_editor_property('target_arm_length',317.0)
            pc.call_method('ToggleExplorationView')
        elif phase==1:
            _cam_test['checks']['topdown_settings']=sample['mode'] and sample['cursor'] and sample['ignore_look'] and abs(sample['arm']-1100)<0.1 and abs(unreal.MathLibrary.normalize_axis(sample['rotation'][0])+60)<0.1 and abs(sample['rotation'][1]-37)<0.1
            _cam_test['checks']['camera_collision_enabled']=sample['collision'] and 'CAMERA' in sample['camera_channel']
            # Locomotion's normal look input must not rotate the view in top-down.
            hero.add_controller_yaw_input(45.0)
            hero.add_controller_pitch_input(20.0)
            # Closing menus reapplies only cursor/input mode, never stacks a look lock.
            for _ in range(3): pc.call_method('ApplyExplorationViewInput')
        elif phase==2:
            _cam_test['checks']['look_blocked_in_topdown']=abs(unreal.MathLibrary.normalize_axis(sample['rotation'][0])+60)<0.1 and abs(sample['rotation'][1]-37)<0.1
            _cam_test['checks']['input_restore_keeps_topdown_cursor']=sample['cursor'] and sample['mode']
            pc.call_method('ToggleExplorationView')
        elif phase==3:
            _cam_test['checks']['third_person_restored']=not sample['mode'] and not sample['cursor'] and not sample['ignore_look'] and abs(sample['arm']-317)<0.1 and abs(unreal.MathLibrary.normalize_axis(sample['rotation'][0])+17)<0.1 and abs(sample['rotation'][1]-37)<0.1
            # Repeated round trips must release exactly the lock acquired by each entry.
            for _ in range(4): pc.call_method('ToggleExplorationView')
        elif phase==4:
            _cam_test['checks']['repeated_toggles_restore_state']=not sample['mode'] and not sample['ignore_look'] and not sample['cursor'] and abs(sample['arm']-317)<0.1
            hero.add_controller_yaw_input(5.0)
        elif phase==5:
            _cam_test['checks']['third_person_look_resumes']=abs(sample['rotation'][1]-37)>0.1
            _cam_finish()
            return
        _cam_test['phase']+=1
    except Exception: _cam_finish(traceback.format_exc())

_cam_test_handle=unreal.register_slate_post_tick_callback(_cam_tick)
level.editor_request_begin_play()
print('Scheduled PIE camera mode checks on L_NavigationPlayground.')
