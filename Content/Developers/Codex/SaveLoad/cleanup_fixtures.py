"""Discard only the temporary quest-rule compatibility test edit, never save it."""
import unreal
assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
dirty=unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()
assert all(p.get_name()=='/Game/Prototype/Quests/DA_Quest_ClearPatrols' for p in dirty),[p.get_name() for p in dirty]
if dirty:assert unreal.EditorLoadingAndSavingUtils.reload_packages(dirty,unreal.ReloadPackagesInteractionMode.ASSUME_POSITIVE)[0]
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()
print('Compatibility test asset edit discarded; editor clean.')
