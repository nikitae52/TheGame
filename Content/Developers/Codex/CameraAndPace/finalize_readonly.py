import unreal,json
from pathlib import Path
out=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()))/'Developers/Codex/CameraAndPace'
assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
e=unreal.BlueprintEditorLibrary
controller=unreal.load_asset('/Game/ThirdPerson/Blueprints/BP_ThirdPersonPlayerController')
hero=unreal.load_asset('/Game/Tests/GilbertLumi/IdleStance01/System/BP_Gilbert_LocomotionPlayer')
r={'checks':{},'graphs':{}}
normalize=lambda s:''.join(c.lower() for c in s if c.isalnum())
for bp in (controller,hero):
    r['graphs'][bp.get_name()]={}
    errors=[]
    for gr in e.list_graphs(bp):
        g=unreal.BlueprintGraphEditor.get_graph_editor(gr)
        errors.extend(n.get_node_title() for n in g.list_nodes_with_errors())
        r['graphs'][bp.get_name()][gr.get_name()]=[{'name':n.get_name(),'title':n.get_node_title(),'pins':[{'name':str(p.get_pin_name()),'value':p.get_pin_value(),'links':[c.get_owning_node().get_name()+'.'+str(c.get_pin_name()) for c in p.list_connected_pins()]} for p in n.list_all_pins()]} for n in g.list_all_nodes()]
    r['checks'][bp.get_name()+'_compiles']=not errors and bp.get_editor_property('status')==unreal.BlueprintStatus.BS_UP_TO_DATE
eg=unreal.BlueprintGraphEditor.get_graph_editor_by_name(controller,'EventGraph')
def bindings(key,pin,func,value=None):
    node=next(n for n in eg.list_all_nodes() if isinstance(n,unreal.K2Node_InputKey) and normalize(n.get_node_title())==normalize(key))
    links=node.find_output_pin(pin).list_connected_pins()
    return len(links)==1 and normalize(links[0].get_owning_node().get_node_title())==normalize(func) and (value is None or abs(float(links[0].get_owning_node().find_input_pin('WheelSteps').get_pin_value())-value)<0.01)
r['checks']['wheel_up_zooms_in']=bindings('Mouse Wheel Up','Pressed','ZoomCamera',1)
r['checks']['wheel_down_zooms_out']=bindings('Mouse Wheel Down','Pressed','ZoomCamera',-1)
r['checks']['rmb_press_begins_orbit']=bindings('Right Mouse Button','Pressed','BeginOrbit')
r['checks']['rmb_release_ends_orbit']=bindings('Right Mouse Button','Released','EndOrbit')
r['checks']['lmb_keeps_navigation']=bindings('Left Mouse Button','Pressed','TryMoveToCursor')
runtime=json.loads((out/'runtime.json').read_text(encoding='utf-8'))
r['checks']['runtime_passed']=runtime['passed']
r['runtime_checks']=runtime['checks']
r['world']=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world().get_path_name()
r['dirty_maps']=[p.get_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()]
r['dirty_assets']=[p.get_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()]
r['checks']['all_game_assets_saved']=not r['dirty_maps'] and not r['dirty_assets']
r['passed']=all(r['checks'].values())
(out/'verification.json').write_text(json.dumps(r,indent=2),encoding='utf-8')
print(json.dumps({k:v for k,v in r.items() if k not in ('graphs','runtime_checks')}))
assert r['passed'],'Final camera / pace verification failed'
