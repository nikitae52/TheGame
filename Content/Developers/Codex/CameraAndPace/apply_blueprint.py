"""Attach camera controls and route pace selection to the existing Blueprints."""
import unreal,json
from pathlib import Path
out=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()))/'Developers/Codex/CameraAndPace'
assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()
assert hasattr(unreal,'TGExplorationCameraComponent')
controller=unreal.load_asset('/Game/ThirdPerson/Blueprints/BP_ThirdPersonPlayerController')
hero=unreal.load_asset('/Game/Tests/GilbertLumi/IdleStance01/System/BP_Gilbert_LocomotionPlayer')
e=unreal.BlueprintEditorLibrary

def pos(n,x,y):n.set_node_pos(unreal.IntPoint(x,y));return n
def call(g,path,x,y):return pos(g.add_call_function_node(path),x,y)
def get(g,name,x,y):return pos(g.add_get_member_variable_node(name),x,y)
def wire(a,ap,b,bp):
    assert a.find_output_pin(ap).try_create_connection(b.find_input_pin(bp)),(a.get_node_title(),ap,b.get_node_title(),bp)

ag=unreal.BlueprintGraphEditor.get_graph_editor_by_name(controller,'ApplyExplorationViewInput')
assert not any('TopDownCameraEnabled' in n.get_node_title() for n in ag.list_all_nodes()),'Already installed'
with unreal.ScopedEditorTransaction('Add wheel zoom, RMB orbit and accepted-command movement pace'):
    controller.modify();hero.modify()
    subsystem=unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
    handles=subsystem.k2_gather_subobject_data_for_blueprint(controller)
    params=unreal.AddNewSubobjectParams(parent_handle=handles[0],new_class=unreal.TGExplorationCameraComponent,blueprint_context=controller)
    h,reason=subsystem.add_new_subobject(params)
    assert unreal.SubobjectDataBlueprintFunctionLibrary.is_handle_valid(h),str(reason)
    assert subsystem.rename_subobject(h,unreal.Text('ExplorationCamera'))
    e.compile_blueprint(controller)
    unblock=next(n for n in ag.list_all_nodes() if n.get_node_title()=='SetUIBlocked')
    assert not unblock.find_then_pin().list_connected_pins()
    enabled=call(ag,'/Script/TheGame.TGExplorationCameraComponent.SetTopDownCameraEnabled',2200,0)
    camera=get(ag,'ExplorationCamera',2150,180)
    mode=get(ag,'IsTopDownView',2150,290)
    wire(unblock,'then',enabled,'execute');wire(camera,'ExplorationCamera',enabled,'self');wire(mode,'IsTopDownView',enabled,'bEnabled')
    ag.add_comment_to_nodes('Enable camera zoom / orbit with the top-down mode', [enabled,camera,mode],45)

    eg=unreal.BlueprintGraphEditor.get_graph_editor_by_name(controller,'EventGraph')
    actions=eg.list_available_nodes([])
    for key,steps,y in [('MouseScrollUp','1.0',3000),('MouseScrollDown','-1.0',3380)]:
        # UE calls the discrete wheel keys MouseScrollUp / MouseScrollDown in the action menu.
        alternatives={'MouseScrollUp':('MouseScrollUp','MouseWheelUp'),'MouseScrollDown':('MouseScrollDown','MouseWheelDown')}[key]
        choices=[a for a in actions if any(a.endswith('|'+k) for k in alternatives) and 'Debug' not in a]
        assert len(choices)==1,choices
        event=eg.create_node_from_name(choices[0],unreal.Vector2D(0,y),[])
        zoom=call(eg,'/Script/TheGame.TGExplorationCameraComponent.ZoomCamera',350,y)
        comp=get(eg,'ExplorationCamera',0,y+160)
        wire(event,'Pressed',zoom,'execute');wire(comp,'ExplorationCamera',zoom,'self')
        assert zoom.find_input_pin('WheelSteps').set_pin_value(steps)
        eg.add_comment_to_nodes('Wheel: zoom toward / away from the hero; scene input only',[event,zoom,comp],40)
    choices=[a for a in actions if a.endswith('|RightMouseButton') and 'Debug' not in a]
    assert len(choices)==1,choices
    right=eg.create_node_from_name(choices[0],unreal.Vector2D(0,3800),[])
    begin=call(eg,'/Script/TheGame.TGExplorationCameraComponent.BeginOrbit',350,3800)
    end=call(eg,'/Script/TheGame.TGExplorationCameraComponent.EndOrbit',350,4040)
    comp=get(eg,'ExplorationCamera',0,4210)
    wire(right,'Pressed',begin,'execute');wire(right,'Released',end,'execute')
    for n in (begin,end):wire(comp,'ExplorationCamera',n,'self')
    eg.add_comment_to_nodes('Hold RMB: orbit camera. Release: restore cursor for click movement.',[right,begin,end,comp],45)

    # Resolve navigation pace BEFORE the existing montage stop (0 speed) decision.
    hg=unreal.BlueprintGraphEditor.get_graph_editor_by_name(hero,'EventGraph')
    selectors=[]
    for n in hg.list_all_nodes():
        if n.get_node_title()=='SelectFloat':
            links=n.find_input_pin('bPickA').list_connected_pins()
            if len(links)==1 and links[0].get_owning_node().get_node_title()=='IsInputKeyDown':selectors.append(n)
    assert len(selectors)==1,selectors
    shift=selectors[0]
    dest=shift.find_result_pin().list_connected_pins()
    assert len(dest)==1 and str(dest[0].get_pin_name())=='B'
    p=shift.get_node_pos()
    owner=call(hg,'/Script/Engine.Pawn.GetController',p.x-250,p.y-350)
    pace=call(hg,'/Script/TheGame.TGClickNavigationComponent.ResolveMovementSpeed',p.x,p.y-240)
    assert shift.find_result_pin().break_single_pin_link(dest[0])
    wire(shift,'ReturnValue',pace,'ManualSpeed');wire(owner,'ReturnValue',pace,'Controller')
    assert pace.find_result_pin().try_create_connection(dest[0])
    hg.add_comment_to_nodes('Click navigation: run by default; Ctrl-click walks. Manual Shift policy retained in third person.',[owner,pace],45)
    for bp in (controller,hero):e.compile_blueprint(bp)
    report={}
    for bp in (controller,hero):
        errors={g.get_name():[n.get_node_title() for n in unreal.BlueprintGraphEditor.get_graph_editor(g).list_nodes_with_errors()] for g in e.list_graphs(bp)}
        report[bp.get_name()]={'status':str(bp.get_editor_property('status')),'errors':errors}
        assert not any(errors.values()),errors
    (out/'applied.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
    for bp in (controller,hero):
        assert unreal.EditorAssetLibrary.save_loaded_asset(bp,False)
        e.refresh_open_editors_for_blueprint(bp)
print('Wheel / RMB camera controls and per-command run/walk speed compiled and saved.')
