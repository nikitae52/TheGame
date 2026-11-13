"""Inspect current editor state before creating a separate navigation test map."""
import unreal,json
from pathlib import Path
world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
loading=unreal.EditorLoadingAndSavingUtils
r={'world':world.get_path_name(),'playing':unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor(),'dirty_maps':[p.get_name() for p in loading.get_dirty_map_packages()],'dirty_assets':[p.get_name() for p in loading.get_dirty_content_packages()]}
out=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()))/'Developers/Codex/NavigationPlayground'
r['factory_api']={name:str(getattr(unreal,name).__doc__)[:1500] for name in ('BlueprintFactory','WorldFactory','EditorLevelLibrary')}
r['helpers']={name:str(getattr(unreal.LevelEditorSubsystem,name).__doc__) for name in ('new_level','save_current_level','load_level')}
(out/'editor_before.json').write_text(json.dumps(r,indent=2),encoding='utf-8')
print(json.dumps({k:v for k,v in r.items() if k not in ('factory_api','helpers')}))
