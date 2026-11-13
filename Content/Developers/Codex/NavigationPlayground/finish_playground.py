import unreal,json
from pathlib import Path
levels=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
assert '/Game/Prototype/NavigationTest/Maps/L_NavigationPlayground.' in world.get_path_name()
# A hidden viewport may not render an optional high-res capture. Release the
# pending task so the viewport never remains locked to the overview camera.
globals().pop('_nav_playground_capture',None)
unreal.SystemLibrary.collect_garbage()
levels.eject_pilot_level_actor()
levels.editor_invalidate_viewports()
assert levels.save_current_level()
print(json.dumps({'map':world.get_path_name(),'saved':True,'playing':levels.is_in_play_in_editor(),'dirty_maps':[p.get_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()]}))
