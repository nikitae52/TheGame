"""Attach native full-path navigation to the existing exploration controller."""
import unreal,json
from pathlib import Path
root=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())).resolve()
out=root/'Content/Developers/Codex/ClickNavigation'
assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()
assert hasattr(unreal,'TGClickNavigationComponent'), 'Build/load the native component first'
bp=unreal.load_asset('/Game/ThirdPerson/Blueprints/BP_ThirdPersonPlayerController')
e=unreal.BlueprintEditorLibrary
ag=unreal.BlueprintGraphEditor.get_graph_editor_by_name(bp,'ApplyExplorationViewInput')
assert not any('Navigation' in n.get_node_title() for n in ag.list_all_nodes()), 'Already attached; inspect instead of running again'

def wire(a,ap,b,bp):
    source=a.find_output_pin(ap);target=b.find_input_pin(bp)
    assert source and target and source.try_create_connection(target),(a.get_node_title(),ap,b.get_node_title(),bp)
def pos(n,x,y): n.set_node_pos(unreal.IntPoint(x,y));return n
def call(g,path,x,y):return pos(g.add_call_function_node(path),x,y)
def get(g,name,x,y):return pos(g.add_get_member_variable_node(name),x,y)

def material(name,color):
    folder='/Game/Prototype/Navigation/Materials'
    assert not unreal.EditorAssetLibrary.does_asset_exist(folder+'/'+name)
    m=unreal.AssetToolsHelpers.get_asset_tools().create_asset(name,folder,unreal.Material,unreal.MaterialFactoryNew())
    m.set_editor_property('shading_model',unreal.MaterialShadingModel.MSM_UNLIT)
    c=unreal.MaterialEditingLibrary.create_material_expression(m,unreal.MaterialExpressionConstant3Vector)
    c.set_editor_property('constant',unreal.LinearColor(*color,1))
    assert unreal.MaterialEditingLibrary.connect_material_property(c,'',unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    unreal.MaterialEditingLibrary.recompile_material(m)
    assert unreal.EditorAssetLibrary.save_loaded_asset(m,False)
    return m

green=material('M_ClickMoveAccepted',(0.06,0.8,0.18))
red=material('M_ClickMoveRejected',(1.0,0.045,0.025))
with unreal.ScopedEditorTransaction('Add click navigation and modal UI cancellation'):
    bp.modify()
    subsystem=unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
    handles=subsystem.k2_gather_subobject_data_for_blueprint(bp)
    params=unreal.AddNewSubobjectParams(parent_handle=handles[0],new_class=unreal.TGClickNavigationComponent,blueprint_context=bp)
    handle,reason=subsystem.add_new_subobject(params)
    assert unreal.SubobjectDataBlueprintFunctionLibrary.is_handle_valid(handle),str(reason)
    assert subsystem.rename_subobject(handle,unreal.Text('ClickNavigation'))
    obj=unreal.SubobjectDataBlueprintFunctionLibrary.get_object_for_blueprint(unreal.SubobjectDataBlueprintFunctionLibrary.get_data(handle),bp)
    assert isinstance(obj,unreal.TGClickNavigationComponent)
    obj.set_editor_property('accepted_marker_material',green)
    obj.set_editor_property('rejected_marker_material',red)
    e.compile_blueprint(bp)
    # Apply the movement mode alongside the existing cursor and input policy.
    focus=next(n for n in ag.list_all_nodes() if n.get_node_title()=='SetFocusToGameViewport')
    assert not focus.find_then_pin().list_connected_pins()
    enabled=call(ag,'/Script/TheGame.TGClickNavigationComponent.SetNavigationEnabled',1510,0)
    nav=get(ag,'ClickNavigation',1400,300)
    mode=get(ag,'IsTopDownView',1500,180)
    wire(nav,'ClickNavigation',enabled,'self');wire(mode,'IsTopDownView',enabled,'bEnabled')
    wire(focus,'then',enabled,'execute')
    unblock=call(ag,'/Script/TheGame.TGClickNavigationComponent.SetUIBlocked',1820,0)
    wire(nav,'ClickNavigation',unblock,'self');wire(enabled,'then',unblock,'execute')
    assert unblock.find_input_pin('bBlocked').set_pin_value('false')
    ag.add_comment_node('NAVIGATION MODE | Top-down: click movement, no WASD. UI close restores the mode without stacking locks.',unreal.Vector2D(1350,-140),unreal.Vector2D(850,650))

    eg=unreal.BlueprintGraphEditor.get_graph_editor_by_name(bp,'EventGraph')
    choices=[n for n in eg.list_available_nodes([]) if n.endswith('|LeftMouseButton') and 'Debug' not in n]
    assert len(choices)==1,choices
    mouse=eg.create_node_from_name(choices[0],unreal.Vector2D(0,2350),[])
    request=call(eg,'/Script/TheGame.TGClickNavigationComponent.TryMoveToCursor',350,2350)
    eventnav=get(eg,'ClickNavigation',0,2540)
    wire(mouse,'Pressed',request,'execute');wire(eventnav,'ClickNavigation',request,'self')
    eg.add_comment_node('LMB | Top-down only. Reject UI, walls and incomplete paths; valid clicks replace the route.',unreal.Vector2D(-50,2240),unreal.Vector2D(850,500))
    # Opening the modal recruitment window cancels navigation immediately.
    create=next(n for n in eg.list_all_nodes() if n.get_node_title()=='Create Widget' and any('WBP_RecruitmentMenu' in p.get_pin_value() for p in n.list_input_pins()))
    sources=create.find_execute_pin().list_connected_pins()
    assert len(sources)==1
    p=create.get_node_pos()
    blocked=call(eg,'/Script/TheGame.TGClickNavigationComponent.SetUIBlocked',p.x,p.y-260)
    blocknav=get(eg,'ClickNavigation',p.x-230,p.y-130)
    assert blocked.find_input_pin('bBlocked').set_pin_value('true')
    wire(blocknav,'ClickNavigation',blocked,'self')
    source=sources[0]
    assert source.break_single_pin_link(create.find_execute_pin())
    assert source.try_create_connection(blocked.find_execute_pin())
    wire(blocked,'then',create,'execute')
    e.compile_blueprint(bp)
    errors={graph.get_name():[n.get_node_title() for n in unreal.BlueprintGraphEditor.get_graph_editor(graph).list_nodes_with_errors()] for graph in e.list_graphs(bp)}
    r={'status':str(bp.get_editor_property('status')),'errors':errors,'component':obj.get_path_name(),'left_mouse_action':choices[0]}
    (out/'applied.json').write_text(json.dumps(r,indent=2),encoding='utf-8')
    assert not any(errors.values()),errors
    assert unreal.EditorAssetLibrary.save_loaded_asset(bp,False)
    e.refresh_open_editors_for_blueprint(bp)
print('ClickNavigation component, LMB and modal input wiring compiled and saved.')
