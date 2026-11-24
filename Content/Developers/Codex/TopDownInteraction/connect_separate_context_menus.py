import unreal,json
from pathlib import Path
assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
bp=unreal.load_asset('/Game/ThirdPerson/Blueprints/BP_ThirdPersonPlayerController')
recruit=unreal.load_asset('/Game/Prototype/UI/ContextMenu/WBP_RecruiterContextMenu')
enemy=unreal.load_asset('/Game/Prototype/UI/ContextMenu/WBP_EnemyContextMenu')
g=unreal.BlueprintGraphEditor.get_graph_editor_by_name(bp,'EventGraph')
old=next(n for n in g.list_all_nodes() if isinstance(n,unreal.K2Node_CreateWidget) and n.find_input_pin('Class').get_pin_value()=='/Game/Prototype/UI/ContextMenu/WBP_WorldContextMenu.WBP_WorldContextMenu_C')
activate=old.find_output_pin('then').list_connected_pins()[0].get_owning_node()
event=old.find_input_pin('execute').list_connected_pins()[0].get_owning_node()
owner_pin=old.find_input_pin('OwningPlayer').list_connected_pins()[0]
camera_pin=activate.find_input_pin('self').list_connected_pins()[0]
def pos(n,x,y):n.set_node_pos(unreal.IntPoint(x,y));return n
def wire(a,ap,b,bp):assert a.find_output_pin(ap).try_create_connection(b.find_input_pin(bp)),(a.get_node_title(),ap,b.get_node_title(),bp)
with unreal.ScopedEditorTransaction('Separate recruiter / enemy context menu Designers'):
    bp.modify()
    g.remove_nodes([old,activate])
    cast=g.create_node_from_name('Utilities|Casting|CastToTGRecruiter',unreal.Vector2D(350,5700),[])
    assert cast
    wire(event,'then',cast,'execute');wire(event,'Target',cast,'Object')
    nodes=[cast]
    for role,asset,outpin,y in [('Recruiter',recruit,'then',5700),('Enemy',enemy,'CastFailed',6100)]:
        create=g.create_node_from_name('UserInterface|CreateWidget',unreal.Vector2D(750,y),[])
        assert create.find_input_pin('Class').set_pin_value(asset.generated_class().get_path_name())
        assert owner_pin.try_create_connection(create.find_input_pin('OwningPlayer'))
        action=pos(g.add_call_function_node('/Script/TheGame.TGExplorationCameraComponent.ActivateContextMenu'),1250,y)
        assert camera_pin.try_create_connection(action.find_input_pin('self'))
        wire(cast,outpin,create,'execute');wire(create,'then',action,'execute');wire(create,'ReturnValue',action,'Widget')
        wire(event,'Target',action,'Target');wire(event,'ScreenPosition',action,'ScreenPosition')
        g.add_comment_to_nodes(role+' owns a separate Designer; shared behavior is inherited from WBP_ContextMenuBase.',[create,action],40)
        nodes.extend([create,action])
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    errors={graph.get_name():[n.get_node_title() for n in unreal.BlueprintGraphEditor.get_graph_editor(graph).list_nodes_with_errors()] for graph in unreal.BlueprintEditorLibrary.list_graphs(bp)}
    assert not any(errors.values()),errors
    assert unreal.EditorAssetLibrary.save_loaded_asset(bp,False)
out=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()))/'Developers/Codex/TopDownInteraction'
(out/'separate_menu_controller.json').write_text(json.dumps({'errors':errors,'recruiter_class':recruit.generated_class().get_path_name(),'enemy_class':enemy.generated_class().get_path_name()},indent=2),encoding='utf-8')
print('Controller chooses independent recruiter / enemy Widget Blueprints.')
