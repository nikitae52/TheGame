import unreal,json,hashlib
from pathlib import Path
root=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())).resolve()
out=root/'Content/Developers/Codex/ArmyBattle'
before=json.loads((out/'before.json').read_text(encoding='utf-8'))
scenario=unreal.load_asset('/Game/BattleConstructor/Scenarios/DA_BattleDemo_Automatic')
request=scenario.get_editor_property('Battle')
poison=unreal.get_default_object(unreal.load_class(None,'/Script/TheGame.TGEffect_Poison'))
r={'playing':unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor(),
   'dirty_maps':[p.get_path_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()],
   'dirty_content':[p.get_path_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()],
   'asset_hashes_match':{p:hashlib.sha256((root/p).read_bytes()).hexdigest()==h for p,h in before['hashes'].items()},
   'original_preset_enemies':[(str(s.get_editor_property('SquadId')),str(s.get_editor_property('UnitId')),s.get_editor_property('Count')) for s in request.get_editor_property('Enemies')],
   'poison_defaults_restored':poison.get_editor_property('MinDamage')==2 and poison.get_editor_property('MaxDamage')==6,
   'runtime_passed':json.loads((out/'runtime.json').read_text(encoding='utf-8'))['passed']}
r['passed']=not r['playing'] and not r['dirty_maps'] and not r['dirty_content'] and all(r['asset_hashes_match'].values()) and r['original_preset_enemies']==[('Enemy_Guard','Human_Guard',12),('Enemy_Peasant','Human_Peasant',25),('Enemy_Archers','Human_Archer',8)] and r['poison_defaults_restored'] and r['runtime_passed']
(out/'verification.json').write_text(json.dumps(r,indent=2),encoding='utf-8')
assert r['passed'],r
print(json.dumps(r))
