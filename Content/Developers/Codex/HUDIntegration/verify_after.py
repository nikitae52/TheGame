"""Read-only verification of saved bindings and unchanged imported HUD assets."""
import unreal,json,hashlib
from pathlib import Path
root=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())).resolve()
out=root/'Content/Developers/Codex/HUDIntegration'
before=json.loads((out/'before.json').read_text(encoding='utf-8'))
bp=unreal.load_asset('/Game/ThirdPerson/Blueprints/BP_ThirdPersonPlayerController')
graphs={g.get_name():unreal.BlueprintGraphEditor.get_graph_editor(g) for g in unreal.BlueprintEditorLibrary.list_graphs(bp)}
keys={k:[n.get_name() for n in graphs['EventGraph'].list_all_nodes() if isinstance(n,unreal.K2Node_InputKey) and n.get_node_title()==k] for k in ('P','Tab')}
r={'playing':unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor(),
   'editor_map':str(unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world().get_path_name()),
   'dirty_maps':[p.get_path_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()],
   'dirty_content':[p.get_path_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()],
   'controller_status':str(bp.get_editor_property('status')),'key_bindings':keys,
   'blueprint_errors':{n:[x.get_node_title() for x in g.list_nodes_with_errors()] for n,g in graphs.items()},
   'imported_widget_hash_matches':{p:hashlib.sha256((root/p).read_bytes()).hexdigest()==h for p,h in before['asset_hashes'].items()}}
r['runtime_passed']=json.loads((out/'runtime.json').read_text(encoding='utf-8'))['passed']
r['passed']=not r['playing'] and not r['dirty_maps'] and not r['dirty_content'] and all(len(v)==1 for v in keys.values()) and not any(r['blueprint_errors'].values()) and all(r['imported_widget_hash_matches'].values()) and r['runtime_passed']
(out/'verification.json').write_text(json.dumps(r,indent=2),encoding='utf-8')
assert r['passed'],r
print(json.dumps(r))
