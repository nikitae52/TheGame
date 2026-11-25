"""Read-only final verification of split layouts, saved selection and rollback evidence."""
import unreal,json,zipfile,hashlib
from pathlib import Path
E=unreal.BlueprintEditorLibrary
assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
root=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
out=root/'Content/Developers/Codex/TopDownInteraction'
checks={};assets={};errors={}
names=['WBP_ContextMenuBase','WBP_RecruiterContextMenu','WBP_EnemyContextMenu']
menus=[unreal.load_asset('/Game/Prototype/UI/ContextMenu/'+n) for n in names]
for bp in menus:
    name=bp.get_name()
    tree=next(o for o in unreal.ObjectIterator(unreal.WidgetTree) if o.get_outer()==bp)
    controls={unreal.Object.get_name(w):w for w in unreal.ObjectIterator(unreal.Widget) if w.get_outer()==tree}
    functions={unreal.Object.get_name(o) for o in unreal.ObjectIterator(unreal.Object) if o.get_outer()==bp.generated_class() and o.get_class().get_name()=='Function'}
    assets[name]={'controls':sorted(controls),'functions':sorted(functions),'graphs':[str(n) for n in E.list_graph_names(bp)]}
    if name=='WBP_ContextMenuBase':
        checks['base_has_no_designer_controls']=not controls
        checks['common_logic_owned_by_base']=all(n in functions for n in ['InitializeMenu','ChooseAction','RequestClose','GetActionButton','GetActionText','PositionPopup','OnPreviewKeyDown','OnMouseButtonDown'])
        checks['temporary_debug_nodes_removed']=not any('Print String' in n.get_node_title() for g in E.list_graphs(bp) for n in unreal.BlueprintGraphEditor.get_graph_editor(g).list_all_nodes())
    else:
        role='Recruit' if 'Recruiter' in name else 'Attack'
        expected={'ContextRoot','Btn_Dismiss','Popup','MenuContent','Title_'+role,'Btn_'+role,'Text_'+role}
        if role=='Recruit':expected.update(['Btn_Talk','Text_Talk'])
        checks[name+'_only_own_controls']=set(controls)==expected
        checks[name+'_own_caption']=str(controls['Text_'+role].get_text())==('Нанять войска' if role=='Recruit' else 'Атаковать')
        checks[name+'_inherits_base']=unreal.MathLibrary.class_is_child_of(bp.generated_class(),menus[0].generated_class())
        checks[name+'_inherits_functions']=not any(n in functions for n in ['InitializeMenu','ChooseAction','RequestClose','PositionPopup'])
    checks[name+'_designer_mode']=bool(unreal.get_default_object(bp.generated_class()).get_editor_property('bDesignerMenu'))
controller=unreal.load_asset('/Game/ThirdPerson/Blueprints/BP_ThirdPersonPlayerController')
for bp in menus+[controller]:
    errors[bp.get_name()]={g.get_name():[n.get_node_title() for n in unreal.BlueprintGraphEditor.get_graph_editor(g).list_nodes_with_errors()] for g in E.list_graphs(bp)}
checks['no_graph_errors']=not any(v for graphs in errors.values() for v in graphs.values())
g=unreal.BlueprintGraphEditor.get_graph_editor_by_name(controller,'EventGraph')
classes=[n.find_input_pin('Class').get_pin_value() for n in g.list_all_nodes() if isinstance(n,unreal.K2Node_CreateWidget)]
checks['controller_creates_separate_classes']=all(bp.generated_class().get_path_name() in classes for bp in menus[1:])
checks['controller_no_longer_creates_combined_menu']=not any('WBP_WorldContextMenu' in c for c in classes)
lib=unreal.SubobjectDataBlueprintFunctionLibrary
camera=next(lib.get_object_for_blueprint(lib.get_data(h),controller) for h in unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem).k2_gather_subobject_data_for_blueprint(controller) if isinstance(lib.get_object_for_blueprint(lib.get_data(h),controller),unreal.TGExplorationCameraComponent))
checks['blueprint_mode_saved_enabled']=bool(camera.get_editor_property('bUseBlueprintContextMenu'))
with zipfile.ZipFile(root/'docs/rollback/context_menu_before_split_2026-11-21.zip') as z:
    manifest=json.loads(z.read('manifest.json'))
    checks['split_checkpoint_integrity']=z.testzip() is None and all(hashlib.sha256(z.read(n)).hexdigest()==v['sha256'] for n,v in manifest['files'].items())
    original='Content/Prototype/UI/ContextMenu/WBP_WorldContextMenu.uasset'
    checks['combined_asset_unchanged']=hashlib.sha256((root/original).read_bytes()).hexdigest()==manifest['files'][original]['sha256']
for report in ['separate_menus_runtime.json','combined_menu_rollback_runtime.json']:
    data=json.loads((out/report).read_text(encoding='utf-8'))
    checks[report]=data['passed'] and data['checks']['action_button_delegate_bound'] and data['checks']['outside_button_delegate_bound']
checks['no_dirty_maps']=not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()
checks['no_dirty_assets']=not unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()
report={'checks':checks,'passed':all(checks.values()),'assets':assets,'errors':errors}
(out/'separate_menu_verification.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
assert report['passed'],report
print('SEPARATE_MENUS_VERIFIED',len(checks),'checks')
unreal.get_editor_subsystem(unreal.AssetEditorSubsystem).open_editor_for_assets(menus[1:])
