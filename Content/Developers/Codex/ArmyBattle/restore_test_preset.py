"""Discard only this test's unsaved scenario mutation; never save or replace the source asset."""
import unreal
assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()
assert [p.get_path_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()]==['/Game/BattleConstructor/Scenarios/DA_BattleDemo_Automatic']
asset=unreal.load_asset('/Game/BattleConstructor/Scenarios/DA_BattleDemo_Automatic')
assert len(asset.get_editor_property('Battle').get_editor_property('Enemies'))==0
print(unreal.EditorLoadingAndSavingUtils.reload_packages([asset.get_outer()],unreal.ReloadPackagesInteractionMode.ASSUME_POSITIVE))
restored=unreal.load_asset('/Game/BattleConstructor/Scenarios/DA_BattleDemo_Automatic')
assert len(restored.get_editor_property('Battle').get_editor_property('Enemies'))==3
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()
print('Original automatic preset restored from its unchanged file; three authored enemies present.')
