import unreal,json,hashlib
from pathlib import Path
root=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())).resolve()
out=root/'Content/Developers/Codex/Recruitment'
before=json.loads((out/'before.json').read_text(encoding='utf-8'))
bp=unreal.load_asset('/Game/Prototype/NPC/BP_RecruiterNPC')
cdo=unreal.get_default_object(bp.generated_class())
r={'playing':unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor(),
   'dirty_content':[p.get_path_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()],
   'dirty_maps':[p.get_path_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()],
   'ui_and_table_unchanged':{p:hashlib.sha256((root/p).read_bytes()).hexdigest()==h for p,h in before['hashes'].items() if 'BP_RecruiterNPC' not in p},
   'npc_is_native_recruiter':isinstance(cdo,unreal.TGRecruiter),
   'npc_offers':[(str(o.get_editor_property('UnitId')),o.get_editor_property('UnitPrice')) for o in cdo.get_editor_property('Offers')],
   'errors':{g.get_name():[n.get_node_title() for n in unreal.BlueprintGraphEditor.get_graph_editor(g).list_nodes_with_errors()] for g in unreal.BlueprintEditorLibrary.list_graphs(bp)},
   'runtime_passed':json.loads((out/'runtime.json').read_text(encoding='utf-8'))['passed']}
r['passed']=not r['playing'] and not r['dirty_content'] and not r['dirty_maps'] and all(r['ui_and_table_unchanged'].values()) and r['npc_is_native_recruiter'] and r['npc_offers']==[('Human_Archer',40),('Human_Guard',60),('Human_Peasant',25)] and not any(r['errors'].values()) and r['runtime_passed']
(out/'verification.json').write_text(json.dumps(r,indent=2),encoding='utf-8')
assert r['passed'],r
print(json.dumps(r))
