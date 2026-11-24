"""All menu presentation, button binding, dispatch and dismissal live in editable graphs."""
import unreal
import json
from pathlib import Path

bp=unreal.load_asset('/Game/Prototype/UI/ContextMenu/WBP_WorldContextMenu')
E=unreal.BlueprintEditorLibrary
assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
assert 'PositionPopup' not in E.list_graph_names(bp), 'Graphs already installed'
out=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()))/'Developers/Codex/TopDownInteraction'

def pos(n,x,y): n.set_node_pos(unreal.IntPoint(x,y)); return n
def call(g,path,x,y): return pos(g.add_call_function_node(path),x,y)
def get(g,name,x,y): return pos(g.add_get_member_variable_node(name),x,y)
def put(g,name,x,y): return pos(g.add_set_member_variable_node(name),x,y)
def wire(a,ap,b,bp):
    p=a.find_output_pin(ap); q=b.find_input_pin(bp)
    assert p and q and p.try_create_connection(q),(a.get_node_title(),ap,b.get_node_title(),bp)
def value(n,p,v): assert n.find_input_pin(p).set_pin_value(v),(n.get_node_title(),p,v)
def unlink(pin):
    if pin:
        for other in list(pin.list_connected_pins()): assert pin.break_single_pin_link(other)
def comment(g,title,nodes): g.add_comment_to_nodes(title,nodes,45)
def selfnode(g,x,y): return g.create_node_from_name('Utilities|Self-Reference',unreal.Vector2D(x,y),[])
def variable(name,template_member):
    eg=unreal.BlueprintGraphEditor.get_graph_editor_by_name(bp,'EventGraph')
    node=eg.add_get_member_variable_node(template_member)
    t=node.find_output_pin(template_member).get_pin_type()
    assert E.add_member_variable(bp,name,t),name
    eg.remove_nodes([node])
def override(name):
    graph=E.add_function_override(bp,name);assert graph,name
    g=unreal.BlueprintGraphEditor.get_graph_editor(graph)
    for n in list(g.list_all_nodes()):
        if isinstance(n,unreal.K2Node_CallParentFunction):g.remove_nodes([n])
    entry=next(n for n in g.list_all_nodes() if isinstance(n,unreal.K2Node_FunctionEntry))
    result=next(n for n in g.list_all_nodes() if isinstance(n,unreal.K2Node_FunctionResult))
    unlink(entry.find_then_pin())
    for p in result.list_input_pins():unlink(p)
    return g,entry,result
def camera(g,x,y):
    owner=call(g,'/Script/UMG.Widget.GetOwningPlayer',x,y+160)
    comp=call(g,'/Script/Engine.Actor.GetComponentByClass',x+230,y+160)
    value(comp,'ComponentClass','/Script/TheGame.TGExplorationCameraComponent')
    wire(owner,'ReturnValue',comp,'self')
    return owner,comp
def event_action(name,action,y):
    g=unreal.BlueprintGraphEditor.get_graph_editor_by_name(bp,'EventGraph')
    entry=E.add_event_override(bp,name,unreal.IntPoint(0,y));assert entry,name
    owner,comp=camera(g,0,y)
    execute=call(g,'/Script/TheGame.TGExplorationCameraComponent.'+action,600,y)
    wire(comp,'ReturnValue',execute,'self')
    if 'execute' in [str(p.get_pin_name()) for p in comp.list_input_pins()]:wire(entry,'then',comp,'execute');wire(comp,'then',execute,'execute')
    else:wire(entry,'then',execute,'execute')
    comment(g,name+' - editable menu action routing',[entry,owner,comp,execute])

variable('ActiveActionButton','Btn_Recruit')
variable('ActiveCaption','Text_Recruit')
variable('PopupOffset','ScreenPosition')
E.compile_blueprint(bp)
unreal.get_default_object(bp.generated_class()).set_editor_property('PopupOffset',unreal.Vector2D(8,8))
E.set_blueprint_variable_instance_editable(bp,'PopupOffset',True)

# Pure accessors read the same Designer controls the player sees.
for name,member in [('GetActionButton','ActiveActionButton'),('GetActionText','ActiveCaption')]:
    g,entry,result=override(name)
    source=get(g,member,0,180)
    if name=='GetActionText':
        read=call(g,'/Script/UMG.TextBlock.GetText',260,180)
        wire(source,member,read,'self');wire(read,'ReturnValue',result,'ReturnValue')
    else:wire(source,member,result,'ReturnValue')
    if entry.find_then_pin() and result.find_execute_pin():wire(entry,'then',result,'execute')
    pos(result,650,0)

# Position uses the actual Designer canvas-slot size, not a C++ hardcoded width/height.
g=unreal.BlueprintGraphEditor.create_and_edit_function_graph(bp,'PositionPopup')
entry=next(n for n in g.list_all_nodes() if isinstance(n,unreal.K2Node_FunctionEntry))
pop=get(g,'Popup',0,200)
slot=call(g,'/Script/UMG.WidgetLayoutLibrary.SlotAsCanvasSlot',220,200);wire(pop,'Popup',slot,'Widget')
size=call(g,'/Script/UMG.CanvasPanelSlot.GetSize',450,200);wire(slot,'ReturnValue',size,'self')
view=call(g,'/Script/UMG.WidgetLayoutLibrary.GetViewportSize',0,450)
scale=call(g,'/Script/UMG.WidgetLayoutLibrary.GetViewportScale',0,620)
norm=call(g,'/Script/Engine.KismetMathLibrary.Divide_Vector2DFloat',450,450)
wire(view,'ReturnValue',norm,'A');wire(scale,'ReturnValue',norm,'B')
limit=call(g,'/Script/Engine.KismetMathLibrary.Subtract_Vector2DVector2D',700,450)
wire(norm,'ReturnValue',limit,'A');wire(size,'ReturnValue',limit,'B')
screen=get(g,'ScreenPosition',0,800);offset=get(g,'PopupOffset',0,970)
add=call(g,'/Script/Engine.KismetMathLibrary.Add_Vector2DVector2D',250,800)
wire(screen,'ScreenPosition',add,'A');wire(offset,'PopupOffset',add,'B')
desired=call(g,'/Script/Engine.KismetMathLibrary.Divide_Vector2DFloat',500,800)
wire(add,'ReturnValue',desired,'A');wire(scale,'ReturnValue',desired,'B')
coords=call(g,'/Script/Engine.KismetMathLibrary.BreakVector2D',800,800);wire(desired,'ReturnValue',coords,'InVec')
bounds=call(g,'/Script/Engine.KismetMathLibrary.BreakVector2D',950,450);wire(limit,'ReturnValue',bounds,'InVec')
make=call(g,'/Script/Engine.KismetMathLibrary.MakeVector2D',1600,450)
for axis,y in [('X',450),('Y',780)]:
    maximum=call(g,'/Script/Engine.KismetMathLibrary.FMax',1200,y)
    value(maximum,'A','0.0');wire(bounds,axis,maximum,'B')
    clamp=call(g,'/Script/Engine.KismetMathLibrary.FClamp',1400,y)
    wire(coords,axis,clamp,'Value');value(clamp,'Min','0.0');wire(maximum,'ReturnValue',clamp,'Max')
    wire(clamp,'ReturnValue',make,axis)
place=call(g,'/Script/UMG.CanvasPanelSlot.SetPosition',1900,0)
wire(entry,'then',place,'execute');wire(slot,'ReturnValue',place,'self');wire(make,'ReturnValue',place,'InPosition')
comment(g,'Position popup: mouse + editable offset; clamp to viewport using Designer Popup size',g.list_all_nodes())
E.compile_blueprint(bp)

# Override the two public actions: the bridge only owns input and deferred execution.
event_action('ChooseAction','ExecuteContextAction',1600)
event_action('RequestClose','CloseContextMenu',2100)

# Bind Designer buttons in Construct. Each custom event is visible and can be edited.
g=unreal.BlueprintGraphEditor.get_graph_editor_by_name(bp,'EventGraph')
construct=next(n for n in g.list_all_nodes() if n.get_node_title()=='Event Construct')
assert construct
last=construct;last_pin='then';binding_nodes=[construct]
for i,(member,handler) in enumerate([('Btn_Recruit','ChooseAction'),('Btn_Attack','ChooseAction'),('Btn_Dismiss','RequestClose')]):
    ref=get(g,member,i*360,220)
    bind=g.create_node_from_name('Button|Event|BindEventtoOnClicked',unreal.Vector2D(i*360+200,0),[ref.find_output_pin(member)],unreal.Button.static_class())
    assert bind,member
    wire(ref,member,bind,'self');wire(last,last_pin,bind,'execute')
    event=pos(g.add_custom_event_node(member+'_Clicked'),i*360,440)
    wire(event,'OutputDelegate',bind,'Delegate')
    action=call(g,'/Script/TheGame.TGWorldContextMenu.'+handler,i*360+200,440)
    wire(event,'then',action,'execute')
    last=bind;last_pin='then';binding_nodes.extend([ref,bind,event,action])
comment(g,'Bind Designer buttons: hire, attack, click outside',binding_nodes)
branch=pos(g.add_branch_node(),1350,0);wire(last,last_pin,branch,'execute')
mode=get(g,'bAttackAction',1100,220);wire(mode,'bAttackAction',branch,'Condition')
position=call(g,bp.generated_class().get_path_name()+':PositionPopup',3500,0)
for attack,y,outpin in [(True,0,'then'),(False,700,'else')]:
    chain=branch;chain_pin=outpin;nodes=[]
    for i,member in enumerate(['Btn_Recruit','Btn_Attack','Title_Recruit','Title_Attack']):
        ref=get(g,member,1600+i*400,y+180)
        vis=call(g,'/Script/UMG.Widget.SetVisibility',1600+i*400,y)
        wire(ref,member,vis,'self')
        is_attack=member.endswith('Attack')
        value(vis,'InVisibility','Visible' if is_attack==attack else 'Collapsed')
        wire(chain,chain_pin,vis,'execute');chain=vis;chain_pin='then';nodes.extend([ref,vis])
    suffix='Attack' if attack else 'Recruit'
    for i,(variable_name,control) in enumerate([('ActiveActionButton','Btn_'+suffix),('ActiveCaption','Text_'+suffix)]):
        ref=get(g,control,3200,y+180+i*180)
        assign=put(g,variable_name,3200+i*260,y)
        wire(ref,control,assign,variable_name);wire(chain,chain_pin,assign,'execute')
        chain=assign;chain_pin='then';nodes.extend([ref,assign])
    wire(chain,chain_pin,position,'execute')
    comment(g,('Enemy' if attack else 'Recruiter')+' presentation - edit captions/styles in Designer',nodes)

# Keyboard and RMB dismissal are Blueprint overrides, not native UI handlers.
for name,mouse in [('OnPreviewKeyDown',False),('OnMouseButtonDown',True)]:
    g,entry,result=override(name)
    branch=pos(g.add_branch_node(),600,0);wire(entry,'then',branch,'execute')
    key=call(g,'/Script/Engine.KismetInputLibrary.'+('PointerEvent_GetEffectingButton' if mouse else 'GetKey'),0,200)
    wire(entry,'MouseEvent' if mouse else 'InKeyEvent',key,'Input')
    comparisons=[]
    for i,keyname in enumerate(['RightMouseButton'] if mouse else ['Escape','SpaceBar']):
        equal=call(g,'/Script/Engine.KismetInputLibrary.EqualEqual_KeyKey',250,200+i*200)
        wire(key,'ReturnValue',equal,'A');value(equal,'B',keyname);comparisons.append(equal)
    if mouse:wire(comparisons[0],'ReturnValue',branch,'Condition')
    else:
        both=call(g,'/Script/Engine.KismetMathLibrary.BooleanOR',470,250)
        wire(comparisons[0],'ReturnValue',both,'A');wire(comparisons[1],'ReturnValue',both,'B');wire(both,'ReturnValue',branch,'Condition')
    close=call(g,'/Script/TheGame.TGWorldContextMenu.RequestClose',850,0);wire(branch,'then',close,'execute')
    handled=call(g,'/Script/UMG.WidgetBlueprintLibrary.Handled',850,200)
    wire(close,'then',result,'execute');wire(handled,'ReturnValue',result,'ReturnValue');pos(result,1150,0)
    other=pos(g.add_return_node(),1150,450)
    unhandled=call(g,'/Script/UMG.WidgetBlueprintLibrary.Unhandled',850,450)
    wire(branch,'else',other,'execute');wire(unhandled,'ReturnValue',other,'ReturnValue')
    comment(g,'Dismiss context on '+('RMB' if mouse else 'Escape / Space')+'; let other input continue',g.list_all_nodes())

E.compile_blueprint(bp)
errors={graph.get_name():[n.get_node_title() for n in unreal.BlueprintGraphEditor.get_graph_editor(graph).list_nodes_with_errors()] for graph in E.list_graphs(bp)}
(out/'blueprint_menu_graphs.json').write_text(json.dumps({'errors':errors},indent=2),encoding='utf-8')
assert not any(errors.values()),errors
assert unreal.EditorAssetLibrary.save_loaded_asset(bp,False)
print('Saved editable menu Blueprint graphs: Construct, actions, keyboard/mouse close, positioning, getters.')
