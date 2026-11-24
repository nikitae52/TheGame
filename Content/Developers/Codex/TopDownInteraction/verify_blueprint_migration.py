import unreal
import json
import zipfile
import hashlib
from pathlib import Path

assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
root=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
out=root/'Content/Developers/Codex/TopDownInteraction'
menu=unreal.load_asset('/Game/Prototype/UI/ContextMenu/WBP_WorldContextMenu')
controller=unreal.load_asset('/Game/ThirdPerson/Blueprints/BP_ThirdPersonPlayerController')
tree=next(o for o in unreal.ObjectIterator(unreal.WidgetTree) if o.get_outer()==menu)
controls={unreal.Object.get_name(o):o for o in unreal.ObjectIterator(unreal.Widget) if o.get_outer()==tree}
required=['Popup','Btn_Recruit','Btn_Attack','Btn_Dismiss','Text_Recruit','Text_Attack','Title_Recruit','Title_Attack']
functions={unreal.Object.get_name(o) for o in unreal.ObjectIterator(unreal.Object) if o.get_outer()==menu.generated_class() and o.get_class().get_name()=='Function'}
lib=unreal.SubobjectDataBlueprintFunctionLibrary
camera=next(lib.get_object_for_blueprint(lib.get_data(h),controller) for h in unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem).k2_gather_subobject_data_for_blueprint(controller) if isinstance(lib.get_object_for_blueprint(lib.get_data(h),controller),unreal.TGExplorationCameraComponent))
checks={
    'designer_controls_saved':all(n in controls for n in required),
    'designer_mode_enabled':unreal.get_default_object(menu.generated_class()).get_editor_property('bDesignerMenu'),
    'blueprint_mode_saved_as_default':camera.get_editor_property('bUseBlueprintContextMenu'),
    'ui_logic_owned_by_blueprint':all(n in functions for n in ['ChooseAction','RequestClose','OnPreviewKeyDown','OnMouseButtonDown','GetActionButton','GetActionText','PositionPopup','Btn_Recruit_Clicked','Btn_Attack_Clicked','Btn_Dismiss_Clicked']),
    'designer_captions_editable':str(controls['Text_Recruit'].get_text())=='Нанять войска' and str(controls['Text_Attack'].get_text())=='Атаковать',
}
errors={}
for bp in [menu,controller]:
    errors[bp.get_name()]={g.get_name():[n.get_node_title() for n in unreal.BlueprintGraphEditor.get_graph_editor(g).list_nodes_with_errors()] for g in unreal.BlueprintEditorLibrary.list_graphs(bp)}
checks['blueprints_compile_without_errors']=not any(v for graphs in errors.values() for v in graphs.values())
graph=unreal.BlueprintGraphEditor.get_graph_editor_by_name(controller,'EventGraph')
checks['controller_opens_designer_widget']=any(isinstance(n,unreal.K2Node_CreateWidget) and n.find_input_pin('Class').get_pin_value()==menu.generated_class().get_path_name() for n in graph.list_all_nodes())
checks['controller_receives_context_request']=any('On Context Menu Requested' in n.get_node_title() for n in graph.list_all_nodes())
with zipfile.ZipFile(root/'docs/rollback/context_menu_before_blueprint_2026-11-21.zip') as archive:
    manifest=json.loads(archive.read('manifest.json'))
    checks['pre_migration_backup_integrity']=archive.testzip() is None and all(hashlib.sha256(archive.read(name)).hexdigest()==item['sha256'] for name,item in manifest['files'].items())
for name in ['blueprint_menu_runtime.json','native_menu_rollback_runtime.json']:
    checks[name.removesuffix('.json')]=json.loads((out/name).read_text(encoding='utf-8'))['passed']
checks['no_unsaved_maps']=not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()
checks['no_unsaved_assets']=not unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()
report={'checks':checks,'passed':all(checks.values()),'errors':errors,'blueprint_functions':sorted(functions),'designer_controls':sorted(controls)}
(out/'blueprint_migration_verification.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
assert report['passed'],report
print('BLUEPRINT_MIGRATION_VERIFIED',json.dumps(checks))
