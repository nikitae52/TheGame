import unreal,json
from pathlib import Path
out=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()))/'Developers/Codex/ClickNavigation'
levels=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
assert not levels.is_in_play_in_editor()
e=unreal.BlueprintEditorLibrary
r={'blueprints':{},'checks':{}}
paths=['/Game/ThirdPerson/Blueprints/BP_ThirdPersonPlayerController',
       '/Game/Tests/GilbertLumi/IdleStance01/System/BP_Gilbert_LocomotionPlayer',
       '/Game/Prototype/UI/WBP_RecruitmentMenu']
for path in paths:
    bp=unreal.load_asset(path)
    graphs={}
    errors={}
    for graph in e.list_graphs(bp):
        g=unreal.BlueprintGraphEditor.get_graph_editor(graph)
        errors[graph.get_name()]=[n.get_node_title() for n in g.list_nodes_with_errors()]
        graphs[graph.get_name()]=[{'name':n.get_name(),'title':n.get_node_title(),'pins':[{'name':str(p.get_pin_name()),'value':p.get_pin_value(),'links':[c.get_owning_node().get_name()+'.'+str(c.get_pin_name()) for c in p.list_connected_pins()]} for p in n.list_all_pins()]} for n in g.list_all_nodes()]
    r['blueprints'][path]={'status':str(bp.get_editor_property('status')),'errors':errors,'graphs':graphs}
    r['checks'][bp.get_name()+'_compiles']=not any(errors.values()) and bp.get_editor_property('status')==unreal.BlueprintStatus.BS_UP_TO_DATE

controller=unreal.load_asset(paths[0])
eg=unreal.BlueprintGraphEditor.get_graph_editor_by_name(controller,'EventGraph')
normalize=lambda s:''.join(c.lower() for c in s if c.isalnum())
def event_calls(key,func):
    n=next(n for n in eg.list_all_nodes() if isinstance(n,unreal.K2Node_InputKey) and normalize(n.get_node_title())==normalize(key))
    links=n.find_output_pin('Pressed').list_connected_pins()
    return len(links)==1 and normalize(links[0].get_owning_node().get_node_title())==normalize(func)
r['checks']['lmb_calls_cursor_navigation']=event_calls('Left Mouse Button','TryMoveToCursor')
r['checks']['v_still_calls_camera_toggle']=event_calls('V','ToggleExplorationView')
subsystem=unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
components=[]
for h in subsystem.k2_gather_subobject_data_for_blueprint(controller):
    obj=unreal.SubobjectDataBlueprintFunctionLibrary.get_object_for_blueprint(unreal.SubobjectDataBlueprintFunctionLibrary.get_data(h),controller)
    if isinstance(obj,unreal.TGClickNavigationComponent):components.append(obj)
r['checks']['one_navigation_component']=len(components)==1
if components:
    r['checks']['marker_materials_assigned']=bool(components[0].get_editor_property('accepted_marker_material') and components[0].get_editor_property('rejected_marker_material'))
for name in ('runtime','cursor_ui_runtime'):
    report=json.loads((out/(name+'.json')).read_text(encoding='utf-8'))
    r[name]={'passed':report['passed'],'checks':report['checks']}
    r['checks'][name+'_passed']=report['passed']
r['world']=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world().get_path_name()
r['dirty_maps']=[p.get_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()]
r['dirty_assets']=[p.get_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()]
r['checks']['no_unsaved_game_assets']=not r['dirty_maps'] and not r['dirty_assets']
r['passed']=all(r['checks'].values())
(out/'verification.json').write_text(json.dumps(r,indent=2),encoding='utf-8')
print(json.dumps({k:v for k,v in r.items() if k not in ('blueprints','runtime','cursor_ui_runtime')}))
assert r['passed'],'Final verification failed'
