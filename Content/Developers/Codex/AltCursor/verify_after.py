import unreal,json
from pathlib import Path
out=Path(unreal.Paths.project_content_dir())/'Developers/Codex/AltCursor'
bp=unreal.load_asset('/Game/ThirdPerson/Blueprints/BP_ThirdPersonPlayerController')
g=unreal.BlueprintGraphEditor.get_graph_editor_by_name(bp,'EventGraph')
r={'playing':unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor(),
   'dirty_maps':[p.get_path_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()],
   'dirty_content':[p.get_path_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()],
   'keys':[n.get_node_title() for n in g.list_all_nodes() if isinstance(n,unreal.K2Node_InputKey)],
   'errors':{gr.get_name():[n.get_node_title() for n in unreal.BlueprintGraphEditor.get_graph_editor(gr).list_nodes_with_errors()] for gr in unreal.BlueprintEditorLibrary.list_graphs(bp)},
   'runtime_passed':json.loads((out/'runtime.json').read_text(encoding='utf-8'))['passed']}
r['passed']=not r['playing'] and not r['dirty_maps'] and not r['dirty_content'] and 'Tab' not in r['keys'] and 'P' in r['keys'] and 'V' in r['keys'] and not any(r['errors'].values()) and r['runtime_passed']
(out/'verification.json').write_text(json.dumps(r,indent=2),encoding='utf-8')
assert r['passed'],r
print(json.dumps(r))
