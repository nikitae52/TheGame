import unreal,json,zipfile,hashlib
from pathlib import Path
root=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
out=root/'Content/Developers/Codex/TopDownInteraction'
bp=unreal.load_asset('/Game/ThirdPerson/Blueprints/BP_ThirdPersonPlayerController')
g=unreal.BlueprintGraphEditor.get_graph_editor_by_name(bp,'EventGraph')
nodes=g.list_all_nodes()
report=json.loads((out/'dialogue_runtime.json').read_text(encoding='utf-8'))
required=['third_person_e_opens_same_dialogue','third_person_e_does_not_open_shop','topdown_e_does_not_open_dialogue','third_person_e_outside_zone_does_nothing','third_person_cursor_and_input_restored']
checks={'runtime_passed':report['passed'],'keyboard_and_input_checks_passed':all(report['checks'].get(n) for n in required),'old_keyboard_hire_call_removed':not any(n.get_node_title()=='OpenRecruitmentFromKeyboard' for n in nodes),'no_graph_errors':not any(unreal.BlueprintGraphEditor.get_graph_editor(x).list_nodes_with_errors() for x in unreal.BlueprintEditorLibrary.list_graphs(bp))}
prompt=unreal.load_asset('/Game/Prototype/UI/WBP_InteractionPrompt')
tree=next(o for o in unreal.ObjectIterator(unreal.WidgetTree) if o.get_outer()==prompt)
checks['talk_prompt_saved']=any(str(w.get_text())=='E — поговорить' for w in unreal.ObjectIterator(unreal.TextBlock) if w.get_outer()==tree)
with zipfile.ZipFile(root/'docs/rollback/before_keyboard_dialogue_2026-11-21.zip') as z:
    manifest=json.loads(z.read('manifest.json'))
    checks['controller_checkpoint_verified']=z.testzip() is None and all(hashlib.sha256(z.read(n)).hexdigest()==v['sha256'] for n,v in manifest['files'].items())
checks['original_prompt_backed_up']=(root/'docs/rollback/WBP_InteractionPrompt_before_keyboard_dialogue_2026-11-21.uasset.bak').is_file()
checks['no_dirty_maps']=not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()
checks['no_dirty_assets']=not unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()
result={'passed':all(checks.values()),'checks':checks,'runtime_checks':len(report['checks'])}
(out/'keyboard_dialogue_verification.json').write_text(json.dumps(result,indent=2),encoding='utf-8')
assert result['passed'],result
print('KEYBOARD_DIALOGUE_VERIFIED',json.dumps(result))
