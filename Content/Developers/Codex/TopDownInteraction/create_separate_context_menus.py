"""Preserve each role's existing style in independent Designers, inheriting only shared graphs."""
import unreal,json
from pathlib import Path
E=unreal.BlueprintEditorLibrary
assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()
base=unreal.load_asset('/Game/Prototype/UI/ContextMenu/WBP_ContextMenuBase')
source='/Game/Prototype/UI/ContextMenu/WBP_WorldContextMenu'
report={}
def wire(a,ap,b,bp):assert a.find_output_pin(ap).try_create_connection(b.find_input_pin(bp)),(ap,bp)
for name,role,other in [('WBP_RecruiterContextMenu','Recruit','Attack'),('WBP_EnemyContextMenu','Attack','Recruit')]:
    path='/Game/Prototype/UI/ContextMenu/'+name
    assert not unreal.EditorAssetLibrary.does_asset_exist(path),path
    bp=unreal.EditorAssetLibrary.duplicate_asset(source,path);assert bp
    bp.modify()
    old_offset=unreal.get_default_object(bp.generated_class()).get_editor_property('PopupOffset').copy()
    for graph in list(E.list_graphs(bp)):
        if graph.get_name()!='EventGraph':E.remove_function_graph(bp,graph.get_name())
    g=unreal.BlueprintGraphEditor.get_graph_editor_by_name(bp,'EventGraph')
    entry=next(n for n in g.list_all_nodes() if n.get_node_title()=='Event Construct')
    g.remove_nodes([n for n in g.list_all_nodes() if n!=entry])
    E.remove_unused_variables(bp)
    E.compile_blueprint(bp)
    E.reparent_blueprint(bp,base.generated_class())
    tree=unreal.TGWidgetEditingLibrary.get_designer_tree(bp)
    controls={unreal.Object.get_name(w):w for w in unreal.ObjectIterator(unreal.Widget) if w.get_outer()==tree}
    for i,control_name in enumerate(['Title_'+other,'Btn_'+other,'Text_'+other]):
        widget=controls[control_name]
        widget.remove_from_parent()
        assert widget.rename(name+'_Removed_'+control_name,unreal.find_object(None,'/Engine/Transient'))
    controls['Title_'+role].set_visibility(unreal.SlateVisibility.VISIBLE)
    controls['Btn_'+role].set_visibility(unreal.SlateVisibility.VISIBLE)
    E.compile_blueprint(bp)
    unreal.get_default_object(bp.generated_class()).set_editor_property('PopupOffset',old_offset)
    g=unreal.BlueprintGraphEditor.get_graph_editor_by_name(bp,'EventGraph')
    entry=next(n for n in g.list_all_nodes() if n.get_node_title()=='Event Construct')
    entry.set_node_pos(unreal.IntPoint(0,0))
    initialize=g.add_call_function_node(base.generated_class().get_path_name()+':InitializeMenu')
    initialize.set_node_pos(unreal.IntPoint(450,0))
    wire(entry,'then',initialize,'execute')
    nodes=[entry,initialize]
    for i,(control,param) in enumerate([('Popup','Popup'),('Btn_'+role,'ActionButton'),('Text_'+role,'Caption'),('Btn_Dismiss','DismissButton')]):
        ref=g.add_get_member_variable_node(control);ref.set_node_pos(unreal.IntPoint(0,180+i*130))
        wire(ref,control,initialize,param);nodes.append(ref)
    g.add_comment_to_nodes('This Designer owns only '+role+'. Shared initialization / input / placement are inherited from WBP_ContextMenuBase.',nodes,45)
    E.compile_blueprint(bp)
    errors={graph.get_name():[n.get_node_title() for n in unreal.BlueprintGraphEditor.get_graph_editor(graph).list_nodes_with_errors()] for graph in E.list_graphs(bp)}
    assert not any(errors.values()),errors
    assert unreal.EditorAssetLibrary.save_loaded_asset(bp,False)
    report[path]={'parent':base.generated_class().get_path_name(),'errors':errors,'role':role,'opposite_controls_removed':True,'own_functions':[str(n) for n in E.list_graph_names(bp)]}
out=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()))/'Developers/Codex/TopDownInteraction'
(out/'separate_menu_assets.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
print(json.dumps(report))
