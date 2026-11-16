import unreal,json,hashlib
from pathlib import Path
root=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())).resolve()
out=root/'Content/Developers/Codex/HeroState'
before=json.loads((out/'before.json').read_text(encoding='utf-8'))
r={'playing':unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor(),
   'editor_map':unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world().get_path_name(),
   'dirty_content':[p.get_path_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()],
   'dirty_maps':[p.get_path_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()],
   'asset_hashes_match':{p:hashlib.sha256((root/p).read_bytes()).hexdigest()==h for p,h in before['asset_hashes'].items()},
   'runtime_passed':json.loads((out/'runtime.json').read_text(encoding='utf-8'))['passed']}
r['passed']=not r['playing'] and not r['dirty_content'] and not r['dirty_maps'] and all(r['asset_hashes_match'].values()) and r['runtime_passed']
(out/'verification.json').write_text(json.dumps(r,indent=2),encoding='utf-8')
assert r['passed'],r
print(json.dumps(r))
