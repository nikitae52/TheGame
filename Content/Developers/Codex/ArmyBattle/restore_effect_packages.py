"""Discard only editor dirty flags/default propagation caused by the native poison CDO test fixture."""
import unreal,json
from pathlib import Path
assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()
allowed={'/Game/Blueprints/Spells/Spell_Effects/BP_Effect_Poison1T','/Game/Blueprints/Spells/Spell_Effects/BP_Effect_Poison'}
packages=list(unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages())
assert all(p.get_path_name() in allowed for p in packages),[p.get_path_name() for p in packages]
if packages:print(unreal.EditorLoadingAndSavingUtils.reload_packages(packages,unreal.ReloadPackagesInteractionMode.ASSUME_POSITIVE))
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()
Path(unreal.Paths.project_content_dir()+'Developers/Codex/ArmyBattle/cleanup.json').write_text(json.dumps({'discarded_test_packages':[p for p in allowed],'clean':True},indent=2),encoding='utf-8')
print('Poison blueprint defaults restored from unchanged files; no dirty content remains.')
