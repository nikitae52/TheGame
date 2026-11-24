import unreal
import json
from pathlib import Path

assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
bp=unreal.load_asset('/Game/ThirdPerson/Blueprints/BP_ThirdPersonPlayerController')
menu=unreal.load_asset('/Game/Prototype/UI/ContextMenu/WBP_WorldContextMenu')
g=unreal.BlueprintGraphEditor.get_graph_editor_by_name(bp,'EventGraph')
assert not any('OnContextMenuRequested' in n.get_node_title() for n in g.list_all_nodes()),'Already connected'
lib=unreal.SubobjectDataBlueprintFunctionLibrary
camera=next(lib.get_object_for_blueprint(lib.get_data(h),bp) for h in unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem).k2_gather_subobject_data_for_blueprint(bp) if isinstance(lib.get_object_for_blueprint(lib.get_data(h),bp),unreal.TGExplorationCameraComponent))
def pos(n,x,y):n.set_node_pos(unreal.IntPoint(x,y));return n
def wire(a,ap,b,bp):assert a.find_output_pin(ap).try_create_connection(b.find_input_pin(bp)),(ap,bp)
with unreal.ScopedEditorTransaction('Open editable context menu from controller Blueprint'):
    bp.modify();camera.modify();camera.set_editor_property('bUseBlueprintContextMenu',True)
    event=pos(g.add_component_bound_event_node(camera,'OnContextMenuRequested'),0,5700)
    create=g.create_node_from_name('UserInterface|CreateWidget',unreal.Vector2D(400,5700),[])
    assert create.find_input_pin('Class').set_pin_value(menu.generated_class().get_path_name())
    owner=g.create_node_from_name('Variables|Getareferencetoself',unreal.Vector2D(0,6000),[])
    comp=pos(g.add_get_member_variable_node('ExplorationCamera'),700,6050)
    activate=pos(g.add_call_function_node('/Script/TheGame.TGExplorationCameraComponent.ActivateContextMenu'),950,5700)
    wire(event,'then',create,'execute');wire(owner,'self',create,'OwningPlayer')
    wire(create,'then',activate,'execute');wire(create,'ReturnValue',activate,'Widget')
    wire(comp,'ExplorationCamera',activate,'self');wire(event,'Target',activate,'Target');wire(event,'ScreenPosition',activate,'ScreenPosition')
    g.add_comment_to_nodes('RMB context menu: Create editable WBP_WorldContextMenu. Disable Use Blueprint Context Menu on ExplorationCamera to restore native UI.',[event,create,owner,comp,activate],50)
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    errors={graph.get_name():[n.get_node_title() for n in unreal.BlueprintGraphEditor.get_graph_editor(graph).list_nodes_with_errors()] for graph in unreal.BlueprintEditorLibrary.list_graphs(bp)}
    assert not any(errors.values()),errors
    assert unreal.EditorAssetLibrary.save_loaded_asset(bp,False)
out=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()))/'Developers/Codex/TopDownInteraction'
(out/'blueprint_menu_connected.json').write_text(json.dumps({'errors':errors,'widget':menu.get_path_name(),'blueprint_mode':True},indent=2),encoding='utf-8')
print('Controller now creates the editable WBP menu; native fallback remains selectable.')
