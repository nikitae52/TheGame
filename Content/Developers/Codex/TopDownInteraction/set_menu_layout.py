"""Switch the two controller widget-class pins, retaining all menu logic and other settings."""
import unreal,json
from pathlib import Path
split=bool(globals().pop('_requested_split_context_menus'))
assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor(),'Stop Play first'
bp=unreal.load_asset('/Game/ThirdPerson/Blueprints/BP_ThirdPersonPlayerController')
g=unreal.BlueprintGraphEditor.get_graph_editor_by_name(bp,'EventGraph')
known=['/Game/Prototype/UI/ContextMenu/'+n+'.'+n+'_C' for n in ['WBP_WorldContextMenu','WBP_RecruiterContextMenu','WBP_EnemyContextMenu']]
nodes=[n for n in g.list_all_nodes() if isinstance(n,unreal.K2Node_CreateWidget) and n.find_input_pin('Class').get_pin_value() in known]
assert len(nodes)==2,'Expected separate recruiter/enemy creation branches'
with unreal.ScopedEditorTransaction('Switch combined / separate context-menu layouts'):
    bp.modify()
    for node in nodes:
        incoming=node.find_input_pin('execute').list_connected_pins()
        assert len(incoming)==1 and isinstance(incoming[0].get_owning_node(),unreal.K2Node_DynamicCast),'Creation branch was edited; select widget class manually'
        role='Recruiter' if str(incoming[0].get_pin_name())=='then' else 'Enemy'
        name='WBP_'+role+'ContextMenu' if split else 'WBP_WorldContextMenu'
        asset=unreal.load_asset('/Game/Prototype/UI/ContextMenu/'+name);assert asset
        assert node.find_input_pin('Class').set_pin_value(asset.generated_class().get_path_name())
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    assert not any(unreal.BlueprintGraphEditor.get_graph_editor(x).list_nodes_with_errors() for x in unreal.BlueprintEditorLibrary.list_graphs(bp))
    assert unreal.EditorAssetLibrary.save_loaded_asset(bp,False)
print('Context-menu layouts: '+('separate recruiter / enemy Designers' if split else 'previous combined Designer'))
