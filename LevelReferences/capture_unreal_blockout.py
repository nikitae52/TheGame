"""Capture the saved blockout from its review cameras inside Unreal Editor."""
from pathlib import Path
import unreal

mt_capture_dir=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()))/'MountainTraverse'
mt_capture_levels=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
mt_capture_editor=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
assert not mt_capture_levels.is_in_play_in_editor()
assert 'L_MountainTraverse_Blockout' in mt_capture_editor.get_editor_world().get_path_name()
mt_cameras={a.get_actor_label():a for a in unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors() if isinstance(a,unreal.CameraActor)}
mt_shots=iter([('CAM_01_Overview','Overview.png'),('CAM_02_Overlook','Overlook.png'),('CAM_03_Approach','Approach.png')])
mt_task=None
unreal.AutomationLibrary.finish_loading_before_screenshot()


def mt_capture(_dt):
    global mt_task
    if mt_task and not mt_task.is_task_done():
        return
    shot=next(mt_shots,None)
    if not shot:
        overview=mt_cameras['CAM_01_Overview']
        mt_capture_editor.set_level_viewport_camera_info(overview.get_actor_location(),overview.get_actor_rotation())
        unreal.unregister_slate_post_tick_callback(mt_capture_handle)
        print('Mountain Traverse review screenshots saved')
        return
    label,file=shot
    mt_task=unreal.AutomationLibrary.take_high_res_screenshot(1400,900,str(mt_capture_dir/file),camera=mt_cameras[label],delay=0.45)


mt_capture_handle=unreal.register_slate_post_tick_callback(mt_capture)
