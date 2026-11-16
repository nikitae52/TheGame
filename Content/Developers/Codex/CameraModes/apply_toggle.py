"""Add V camera switching using visible Blueprint functions. No C++ changes."""
import unreal, json
from pathlib import Path

out=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()))/'Developers/Codex/CameraModes'
assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
bp=unreal.load_asset('/Game/ThirdPerson/Blueprints/BP_ThirdPersonPlayerController')
menu=unreal.load_asset('/Game/Prototype/UI/WBP_RecruitmentMenu')
e=unreal.BlueprintEditorLibrary
bpclass=bp.generated_class().get_path_name()

def wire(a,ap,b,bp):
    source=a.find_output_pin(ap)
    target=b.find_input_pin(bp)
    assert source and target and source.try_create_connection(target), (a.get_node_title(),ap,b.get_node_title(),bp)

def value(node,pin,val):
    assert node.find_input_pin(pin).set_pin_value(val),(node.get_node_title(),pin,val)

def pos(n,x,y):
    n.set_node_pos(unreal.IntPoint(x,y)); return n

def call(g,path,x,y): return pos(g.add_call_function_node(path),x,y)
def get(g,name,x,y,cls=''): return pos(g.add_get_member_variable_node(name,cls),x,y)
def setvar(g,name,x,y,cls=''): return pos(g.add_set_member_variable_node(name,cls),x,y)
def selfnode(g,x,y):
    choices=[s for s in g.list_available_nodes([]) if 'Self-Reference' in s or 'referencetoself' in s.lower()]
    assert choices, 'No self-reference action in this graph'
    n=g.create_node_from_name(choices[0],unreal.Vector2D(x,y),[])
    assert n, choices
    return n

with unreal.ScopedEditorTransaction('Add V third-person / top-down exploration camera switch'):
    bp.modify(); menu.modify()
    # Each function owns its input/camera policy; existing locomotion and NPC wiring remain in place.
    tg=unreal.BlueprintGraphEditor.get_graph_editor_by_name(bp,'ToggleExplorationView')
    assert not any(isinstance(n,unreal.K2Node_InputKey) and n.get_node_title()=='V' for n in unreal.BlueprintGraphEditor.get_graph_editor_by_name(bp,'EventGraph').list_all_nodes()), 'Toggle already installed'
    tg.remove_nodes([n for n in tg.list_all_nodes() if not isinstance(n,unreal.K2Node_FunctionEntry)])
    for comment in tg.list_comment_nodes(): tg.remove_comment_node(comment)
    entry=pos(next(n for n in tg.list_all_nodes() if isinstance(n,unreal.K2Node_FunctionEntry)),0,0)
    pawn=call(tg,'/Script/Engine.Controller.K2_GetPawn',0,180)
    component=call(tg,'/Script/Engine.Actor.GetComponentByClass',230,180)
    value(component,'ComponentClass','/Script/Engine.SpringArmComponent')
    wire(pawn,'ReturnValue',component,'self')
    valid=call(tg,'/Script/Engine.KismetSystemLibrary.IsValid',480,180)
    wire(component,'ReturnValue',valid,'Object')
    guard=pos(tg.add_branch_node(),480,0)
    wire(entry,'then',guard,'execute'); wire(valid,'ReturnValue',guard,'Condition')
    cache=setvar(tg,'ExplorationCameraBoom',740,0)
    wire(component,'ReturnValue',cache,'ExplorationCameraBoom'); wire(guard,'then',cache,'execute')
    stop=call(tg,'/Script/Engine.Controller.StopMovement',1010,0); wire(cache,'then',stop,'execute')
    branch=pos(tg.add_branch_node(),1240,0)
    mode=get(tg,'IsTopDownView',1020,180)
    wire(stop,'then',branch,'execute'); wire(mode,'IsTopDownView',branch,'Condition')
    boom=get(tg,'ExplorationCameraBoom',1460,650)
    savedrotation=get(tg,'SavedThirdPersonRotation',1910,-230)
    savedlength=get(tg,'SavedThirdPersonArmLength',1700,-180)

    # TRUE: restore the exact camera settings captured on entering top-down.
    backmode=setvar(tg,'IsTopDownView',1460,-420); value(backmode,'IsTopDownView','false')
    backarm=setvar(tg,'TargetArmLength',1720,-420,'/Script/Engine.SpringArmComponent')
    backrot=call(tg,'/Script/Engine.Controller.SetControlRotation',1970,-420)
    backlook=call(tg,'/Script/Engine.Controller.SetIgnoreLookInput',2240,-420); value(backlook,'bNewLookInput','false')
    backinput=call(tg,bpclass+':ApplyExplorationViewInput',2520,-420)
    wire(branch,'then',backmode,'execute'); wire(backmode,'then',backarm,'execute')
    wire(boom,'ExplorationCameraBoom',backarm,'self'); wire(savedlength,'SavedThirdPersonArmLength',backarm,'TargetArmLength')
    wire(backarm,'then',backrot,'execute'); wire(savedrotation,'SavedThirdPersonRotation',backrot,'NewRotation')
    wire(backrot,'then',backlook,'execute'); wire(backlook,'then',backinput,'execute')

    # FALSE: remember third-person state, then apply a fixed high-angle view.
    currentrot=call(tg,'/Script/Engine.Controller.GetControlRotation',1430,280)
    saverot=setvar(tg,'SavedThirdPersonRotation',1460,100)
    wire(branch,'else',saverot,'execute'); wire(currentrot,'ReturnValue',saverot,'SavedThirdPersonRotation')
    currentarm=get(tg,'TargetArmLength',1710,300,'/Script/Engine.SpringArmComponent')
    wire(boom,'ExplorationCameraBoom',currentarm,'self')
    savearm=setvar(tg,'SavedThirdPersonArmLength',1730,100)
    wire(saverot,'then',savearm,'execute'); wire(currentarm,'TargetArmLength',savearm,'SavedThirdPersonArmLength')
    topmode=setvar(tg,'IsTopDownView',2010,100); value(topmode,'IsTopDownView','true')
    wire(savearm,'then',topmode,'execute')
    toparm=setvar(tg,'TargetArmLength',2260,100,'/Script/Engine.SpringArmComponent')
    length=get(tg,'TopDownArmLength',2200,330)
    wire(topmode,'then',toparm,'execute'); wire(boom,'ExplorationCameraBoom',toparm,'self')
    wire(length,'TopDownArmLength',toparm,'TargetArmLength')
    breakrot=call(tg,'/Script/Engine.KismetMathLibrary.BreakRotator',2500,580)
    wire(savedrotation,'SavedThirdPersonRotation',breakrot,'InRot')
    pitch=get(tg,'TopDownPitch',2500,340)
    makerot=call(tg,'/Script/Engine.KismetMathLibrary.MakeRotator',2740,340)
    wire(pitch,'TopDownPitch',makerot,'Pitch'); wire(breakrot,'Yaw',makerot,'Yaw')
    toprot=call(tg,'/Script/Engine.Controller.SetControlRotation',2990,100)
    wire(toparm,'then',toprot,'execute'); wire(makerot,'ReturnValue',toprot,'NewRotation')
    toplook=call(tg,'/Script/Engine.Controller.SetIgnoreLookInput',3260,100); value(toplook,'bNewLookInput','true')
    topinput=call(tg,bpclass+':ApplyExplorationViewInput',3540,100)
    wire(toprot,'then',toplook,'execute'); wire(toplook,'then',topinput,'execute')
    tg.add_comment_node('VALIDATE CAMERA | Stop any existing navigation request',unreal.Vector2D(-60,-100),unreal.Vector2D(1420,560))
    tg.add_comment_node('RETURN TO THIRD PERSON | Restore saved angle + distance; release our look-input lock',unreal.Vector2D(1410,-540),unreal.Vector2D(1450,490))
    tg.add_comment_node('ENTER TOP DOWN | Save original camera; pitch -60, distance 1100; keep WASD for now',unreal.Vector2D(1410,0),unreal.Vector2D(2490,840))

    ag=unreal.BlueprintGraphEditor.get_graph_editor_by_name(bp,'ApplyExplorationViewInput')
    ag.remove_nodes([n for n in ag.list_all_nodes() if not isinstance(n,unreal.K2Node_FunctionEntry)])
    for comment in ag.list_comment_nodes(): ag.remove_comment_node(comment)
    aentry=pos(next(n for n in ag.list_all_nodes() if isinstance(n,unreal.K2Node_FunctionEntry)),0,0)
    cursor=setvar(ag,'bShowMouseCursor',250,0,'/Script/Engine.PlayerController')
    amode=get(ag,'IsTopDownView',0,180)
    wire(aentry,'then',cursor,'execute'); wire(amode,'IsTopDownView',cursor,'bShowMouseCursor')
    abranch=pos(ag.add_branch_node(),520,0)
    wire(cursor,'then',abranch,'execute'); wire(amode,'IsTopDownView',abranch,'Condition')
    gu=call(ag,'/Script/UMG.WidgetBlueprintLibrary.SetInputMode_GameAndUIEx',800,-150)
    go=call(ag,'/Script/UMG.WidgetBlueprintLibrary.SetInputMode_GameOnly',800,250)
    this=selfnode(ag,520,430)
    for n in (gu,go): wire(this,'self',n,'PlayerController')
    value(gu,'bHideCursorDuringCapture','false'); value(gu,'InMouseLockMode','DoNotLock')
    wire(abranch,'then',gu,'execute'); wire(abranch,'else',go,'execute')
    focus=call(ag,'/Script/UMG.WidgetBlueprintLibrary.SetFocusToGameViewport',1200,0)
    wire(gu,'then',focus,'execute'); wire(go,'then',focus,'execute')
    ag.add_comment_node('INPUT POLICY | Also called after closing recruitment UI. Look-input lock changes ONLY during a toggle.',unreal.Vector2D(-50,-300),unreal.Vector2D(1550,1000))

    eg=unreal.BlueprintGraphEditor.get_graph_editor_by_name(bp,'EventGraph')
    assert not any(isinstance(n,unreal.K2Node_InputKey) and n.get_node_title()=='V' for n in eg.list_all_nodes())
    v=eg.create_node_from_name('Input|KeyboardEvents|V',unreal.Vector2D(0,1800),[])
    assert v
    toggle=call(eg,bpclass+':ToggleExplorationView',300,1800)
    wire(v,'Pressed',toggle,'execute')
    eg.add_comment_node('V | Toggle third-person / top-down exploration camera',unreal.Vector2D(-50,1700),unreal.Vector2D(760,330))

    # Existing close behavior is retained as a fallback, then corrected for the active view.
    mg=unreal.BlueprintGraphEditor.get_graph_editor_by_name(menu,'EventGraph')
    oldmode=next(n for n in mg.list_all_nodes() if n.get_node_title()=='SetInputMode_GameOnly')
    owner=next(n for n in mg.list_all_nodes() if n.get_node_title()=='GetOwningPlayer')
    assert not oldmode.find_then_pin().list_connected_pins()
    cast=mg.create_node_from_name('Utilities|Casting|CastToBP_ThirdPersonPlayerController',unreal.Vector2D(1150,100),[])
    assert cast
    apply=call(mg,bpclass+':ApplyExplorationViewInput',1510,100)
    wire(oldmode,'then',cast,'execute'); wire(owner,'ReturnValue',cast,'Object')
    outpin=next(p for p in cast.list_output_pins() if str(p.get_pin_name()).startswith('As'))
    assert outpin.try_create_connection(apply.find_input_pin('self'))
    wire(cast,'then',apply,'execute')
    mg.add_comment_node('Restore cursor / input mode for the selected exploration view after closing the menu',unreal.Vector2D(1100,-20),unreal.Vector2D(1000,420))

    e.compile_blueprint(bp); e.compile_blueprint(menu)
    errors={}
    for asset in (bp,menu):
        errors[asset.get_name()]=[{'graph':graph.get_name(),'nodes':[n.get_node_title() for n in unreal.BlueprintGraphEditor.get_graph_editor(graph).list_nodes_with_errors()]} for graph in e.list_graphs(asset) if unreal.BlueprintGraphEditor.get_graph_editor(graph).list_nodes_with_errors()]
    (out/'compile.json').write_text(json.dumps({'errors':errors,'status':{a.get_name():str(a.get_editor_property('status')) for a in (bp,menu)}},indent=2),encoding='utf-8')
    assert not any(errors.values()), errors
    for asset in (bp,menu): assert unreal.EditorAssetLibrary.save_loaded_asset(asset,False)
    for asset in (bp,menu): e.refresh_open_editors_for_blueprint(asset)
print('V camera switch and menu input restoration compiled and saved. No C++ changes.')
