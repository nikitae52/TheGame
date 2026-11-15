"""Add HUD keys to the existing exploration controller, without editing imported UI assets."""
import unreal,json
from pathlib import Path
out=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()))/'Developers/Codex/HUDIntegration'
assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()
bp=unreal.load_asset('/Game/ThirdPerson/Blueprints/BP_ThirdPersonPlayerController')
e=unreal.BlueprintEditorLibrary
eg=unreal.BlueprintGraphEditor.get_graph_editor_by_name(bp,'EventGraph')
assert not any(isinstance(n,unreal.K2Node_InputKey) and n.get_node_title() in ('P','Tab') for n in eg.list_all_nodes()),'HUD keys already exist; inspect first'
def pos(n,x,y):n.set_node_pos(unreal.IntPoint(x,y));return n
def call(g,path,x,y):return pos(g.add_call_function_node(path),x,y)
def wire(a,ap,b,bp):assert a.find_output_pin(ap).try_create_connection(b.find_input_pin(bp)),(a.get_node_title(),ap,b.get_node_title(),bp)
def selfnode(g,x,y):
    choices=[a for a in g.list_available_nodes([]) if 'Self-Reference' in a or 'referencetoself' in a.lower()]
    assert choices
    node=g.create_node_from_name(choices[0],unreal.Vector2D(x,y),[]);assert node
    return node
with unreal.ScopedEditorTransaction('Bind P army panel and Tab cursor access for the open-world HUD'):
    bp.modify()
    for key,method,y,text in [('P','ToggleArmyPanel',5700,'P | Show/hide the existing empty army panel'),
                              ('Tab','TogglePointerMode',6100,'Tab | Release/recapture cursor in third person; ignore modal UI')]:
        event=eg.create_node_from_name('Input|KeyboardEvents|'+key,unreal.Vector2D(0,y),[]);assert event
        action=call(eg,'/Script/TheGame.TGExplorationHUDLibrary.'+method,350,y)
        owner=selfnode(eg,0,y+160)
        wire(event,'Pressed',action,'execute');wire(owner,'self',action,'PlayerController')
        eg.add_comment_to_nodes(text,[event,action,owner],45)
    ag=unreal.BlueprintGraphEditor.get_graph_editor_by_name(bp,'ApplyExplorationViewInput')
    camera=next(n for n in ag.list_all_nodes() if n.get_node_title()=='SetTopDownCameraEnabled')
    assert not camera.find_then_pin().list_connected_pins()
    reset=call(ag,'/Script/TheGame.TGExplorationHUDLibrary.ResetPointerMode',2560,0)
    owner=selfnode(ag,2500,190)
    wire(camera,'then',reset,'execute');wire(owner,'self',reset,'PlayerController')
    ag.add_comment_to_nodes('Camera/menu policy applied: release the optional third-person HUD pointer lock',[reset,owner],45)
    e.compile_blueprint(bp)
    errors={gr.get_name():[n.get_node_title() for n in unreal.BlueprintGraphEditor.get_graph_editor(gr).list_nodes_with_errors()] for gr in e.list_graphs(bp)}
    r={'status':str(bp.get_editor_property('status')),'errors':errors}
    (out/'applied.json').write_text(json.dumps(r,indent=2),encoding='utf-8')
    assert not any(errors.values()),errors
    assert unreal.EditorAssetLibrary.save_loaded_asset(bp,False)
    e.refresh_open_editors_for_blueprint(bp)
print('P and Tab bindings compiled and saved. Imported HUD artwork/layout unchanged.')
