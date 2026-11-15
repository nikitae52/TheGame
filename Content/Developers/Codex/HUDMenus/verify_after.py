import unreal,json,hashlib
from pathlib import Path
root=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())).resolve()
out=root/'Content/Developers/Codex/HUDMenus'
baseline=json.loads((out/'applied.json').read_text(encoding='utf-8'))
bp=unreal.load_asset('/Game/ThirdPerson/Blueprints/BP_ThirdPersonPlayerController')
r={'playing':unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor(),
   'dirty_maps':[p.get_path_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()],
   'dirty_content':[p.get_path_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()],
   'controller_status':str(bp.get_editor_property('status')),
   'errors':{g.get_name():[n.get_node_title() for n in unreal.BlueprintGraphEditor.get_graph_editor(g).list_nodes_with_errors()] for g in unreal.BlueprintEditorLibrary.list_graphs(bp)},
   'book_shop_hud_unchanged':{p:hashlib.sha256((root/p).read_bytes()).hexdigest()==h for p,h in baseline['widget_hashes'].items()},
   'runtime_passed':json.loads((out/'runtime.json').read_text(encoding='utf-8'))['passed']}
r['passed']=not r['playing'] and not r['dirty_maps'] and not r['dirty_content'] and not any(r['errors'].values()) and all(r['book_shop_hud_unchanged'].values()) and r['runtime_passed']
(out/'verification.json').write_text(json.dumps(r,indent=2),encoding='utf-8')
assert r['passed'],r
print(json.dumps(r))
