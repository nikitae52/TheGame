"""Discard only known test-induced poison asset changes; never save them."""
import unreal
assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
dirty=unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()
allowed={'/Game/Blueprints/Spells/Spell_Effects/BP_Effect_Poison1T','/Game/Blueprints/Spells/Spell_Effects/BP_Effect_Poison'}
assert all(p.get_name() in allowed for p in dirty),[p.get_name() for p in dirty]
if dirty:assert unreal.EditorLoadingAndSavingUtils.reload_packages(dirty,unreal.ReloadPackagesInteractionMode.ASSUME_POSITIVE)[0]
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()
print('Quest test fixtures discarded; editor map and assets clean.')
