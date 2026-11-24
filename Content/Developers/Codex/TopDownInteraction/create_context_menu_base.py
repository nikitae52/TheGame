"""Keep shared graphs from the current menu, remove its layout, add a generic initializer."""
import unreal,json
from pathlib import Path
E=unreal.BlueprintEditorLibrary
assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()
source='/Game/Prototype/UI/ContextMenu/WBP_WorldContextMenu'
path='/Game/Prototype/UI/ContextMenu/WBP_ContextMenuBase'
assert not unreal.EditorAssetLibrary.does_asset_exist(path)
bp=unreal.EditorAssetLibrary.duplicate_asset(source,path);assert bp
bp.modify()
def pos(n,x,y):n.set_node_pos(unreal.IntPoint(x,y));return n
def call(g,p,x,y):return pos(g.add_call_function_node(p),x,y)
def get(g,n,x,y):return pos(g.add_get_member_variable_node(n),x,y)
def wire(a,ap,b,bp):assert a.find_output_pin(ap).try_create_connection(b.find_input_pin(bp)),(a.get_node_title(),ap,b.get_node_title(),bp)
def typed(g,member):
    n=g.add_get_member_variable_node(member)
    t=n.find_output_pin(member).get_pin_type().copy()
    g.remove_nodes([n]);return t
eg=unreal.BlueprintGraphEditor.get_graph_editor_by_name(bp,'EventGraph')
popup_type=typed(eg,'Popup');dismiss_type=typed(eg,'Btn_Dismiss')
assert E.add_member_variable(bp,'MenuPopup',popup_type)
assert E.add_member_variable(bp,'MenuDismissButton',dismiss_type)
E.compile_blueprint(bp)

# Preserve the actual action graphs and their connected dependencies.
roots=[n for n in eg.list_all_nodes() if n.get_node_title() in ['Event ChooseAction','Event RequestClose']]
assert len(roots)==2
keep={n.get_name():n for n in roots};pending=list(roots)
while pending:
    n=pending.pop()
    for p in n.list_all_pins():
        for linked in p.list_connected_pins():
            other=linked.get_owning_node()
            if other.get_name() not in keep:keep[other.get_name()]=other;pending.append(other)
eg.remove_nodes([n for n in eg.list_all_nodes() if n.get_name() not in keep])
eg.add_comment_to_nodes('Shared action / close routing - inherited by both independent menu Designers',list(keep.values()),45)

pg=unreal.BlueprintGraphEditor.get_graph_editor_by_name(bp,'PositionPopup')
old=next(n for n in pg.list_all_nodes() if n.get_node_title()=='Get Popup')
new=get(pg,'MenuPopup',old.get_node_pos().x,old.get_node_pos().y)
for other in list(old.find_output_pin('Popup').list_connected_pins()):
    assert old.find_output_pin('Popup').break_single_pin_link(other)
    assert new.find_output_pin('MenuPopup').try_create_connection(other)
pg.remove_nodes([old])

g=unreal.BlueprintGraphEditor.create_and_edit_function_graph(bp,'InitializeMenu')
entry=next(n for n in g.list_all_nodes() if isinstance(n,unreal.K2Node_FunctionEntry))
for name,t in [('Popup',popup_type),('ActionButton',typed(eg,'ActiveActionButton')),('Caption',typed(eg,'ActiveCaption')),('DismissButton',dismiss_type)]:
    assert g.add_graph_input_parameter(name,t)
last=entry
for i,(variable,parameter) in enumerate([('MenuPopup','Popup'),('ActiveActionButton','ActionButton'),('ActiveCaption','Caption'),('MenuDismissButton','DismissButton')]):
    node=pos(g.add_set_member_variable_node(variable),250+i*250,0)
    wire(last,'then',node,'execute');wire(entry,parameter,node,variable);last=node
for i,(member,handler) in enumerate([('ActiveActionButton','ChooseAction'),('MenuDismissButton','RequestClose')]):
    ref=get(g,member,1300+i*600,220)
    bind=g.create_node_from_name('Button|Event|BindEventtoOnClicked',unreal.Vector2D(1500+i*600,0),[ref.find_output_pin(member)],unreal.Button.static_class())
    wire(ref,member,bind,'self');wire(last,'then',bind,'execute')
    delegate=g.create_node_from_name('EventDispatchers|CreateEvent',unreal.Vector2D(1300+i*600,450),[bind.find_input_pin('Delegate')])
    wire(delegate,'OutputDelegate',bind,'Delegate')
    E.set_create_delegate_function(delegate,handler)
    last=bind
place=call(g,bp.generated_class().get_path_name()+':PositionPopup',2650,0)
wire(last,'then',place,'execute')
g.add_comment_to_nodes('Shared initialization: accept child Designer controls, bind action / dismissal, position popup',g.list_all_nodes(),45)

# Empty parent layout is essential: each child can own its complete UMG hierarchy.
tree=unreal.TGWidgetEditingLibrary.get_designer_tree(bp)
unreal.TGWidgetEditingLibrary.set_designer_root(tree,None)
for i,widget in enumerate(list(unreal.ObjectIterator(unreal.Widget))):
    if widget.get_outer()==tree:
        transient=unreal.find_object(None,'/Engine/Transient');assert transient
        widget.rename('SplitBaseUnused_'+str(i)+'_'+unreal.Object.get_name(widget),transient)
E.compile_blueprint(bp)
errors={graph.get_name():[n.get_node_title() for n in unreal.BlueprintGraphEditor.get_graph_editor(graph).list_nodes_with_errors()] for graph in E.list_graphs(bp)}
assert not any(errors.values()),errors
assert unreal.EditorAssetLibrary.save_loaded_asset(bp,False)
out=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()))/'Developers/Codex/TopDownInteraction'
(out/'split_menu_base.json').write_text(json.dumps({'asset':path,'errors':errors,'designer_empty':True},indent=2),encoding='utf-8')
print('Shared Blueprint base saved with empty Designer and inherited initialization / action / close / positioning graphs.')
