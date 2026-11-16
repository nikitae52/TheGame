import unreal, json
from pathlib import Path
out = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir())) / 'Developers/Codex/CameraModes'
r = {}
for cname in ('BlueprintEditorLibrary','BlueprintGraphEditor','SubobjectDataSubsystem','SubobjectDataBlueprintFunctionLibrary','Object','EditorLevelLibrary','LevelEditorSubsystem','PlayerController'):
    cls=getattr(unreal,cname)
    r[cname]={n:str(getattr(cls,n).__doc__) for n in dir(cls) if not n.startswith('_') and any(s in n for s in ('type','graph_editor','subobject','data','call_method','play','simulate','input_key','input_mode'))}
bp=unreal.load_asset('/Game/ThirdPerson/Blueprints/BP_ThirdPersonPlayerController')
g=unreal.BlueprintGraphEditor.get_graph_editor_by_name(bp,'EventGraph')
r['actions']=[s for s in g.list_available_nodes([]) if any(t in s.lower() for t in ('settargetarmlength','gettargetarmlength','setbshowmousecursor','getcomponentbyclass','casttospringarm','stopmovement','setignorelook','resetignorelook'))]
hero=unreal.load_asset('/Game/Tests/GilbertLumi/IdleStance01/System/BP_Gilbert_LocomotionPlayer')
sub=unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
r['subobjects']=[]
for h in sub.k2_gather_subobject_data_for_blueprint(hero):
    d=unreal.SubobjectDataBlueprintFunctionLibrary.get_data(h)
    obj=unreal.SubobjectDataBlueprintFunctionLibrary.get_object(d)
    entry={'name':obj.get_name(),'class':obj.get_class().get_name()}
    if isinstance(obj, unreal.SpringArmComponent):
        entry['properties']={n:str(obj.get_editor_property(n)) for n in ('target_arm_length','use_pawn_control_rotation','do_collision_test','probe_channel','probe_size','relative_rotation','enable_camera_lag')}
    r['subobjects'].append(entry)
menu=unreal.load_asset('/Game/Prototype/UI/WBP_RecruitmentMenu')
mg=unreal.BlueprintGraphEditor.get_graph_editor_by_name(menu,'EventGraph')
r['menu']=[{'name':n.get_name(),'title':n.get_node_title(),'pins':[{'name':str(p.get_pin_name()),'value':p.get_pin_value(),'links':[c.get_owning_node().get_name()+'.'+str(c.get_pin_name()) for c in p.list_connected_pins()]} for p in n.list_all_pins()]} for n in mg.list_all_nodes()]
(out/'api.json').write_text(json.dumps(r,indent=2),encoding='utf-8')
print('API and menu snapshot saved. Spring arms:',[x for x in r['subobjects'] if x['class']=='SpringArmComponent'])
