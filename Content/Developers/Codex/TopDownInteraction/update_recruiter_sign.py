"""Remove the obsolete keyboard hint from the navigation playground's debug sign."""
import unreal
import shutil
from pathlib import Path
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
assert not levels.is_in_play_in_editor()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
assert 'L_NavigationPlayground.' in world.get_path_name()
out = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir())) / 'Developers/Codex/TopDownInteraction'
backup = out / 'L_NavigationPlayground.before_hover_presentation.bak'
if not backup.exists(): shutil.copy2(out.parents[2] / 'Prototype/NavigationTest/Maps/L_NavigationPlayground.umap', backup)
sign = next(a for a in unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors() if a.get_actor_label() == 'Navigation_Recruiter_Label')
sign.modify(); sign.text_render.modify()
sign.text_render.set_text('RECRUITER')
assert levels.save_current_level()
print('Removed [E] from the navigation playground recruiter sign.')
