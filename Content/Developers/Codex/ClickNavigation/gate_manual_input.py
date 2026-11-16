"""Block player locomotion actions in top-down without blocking navigation acceleration."""
import unreal,json,shutil
from pathlib import Path
root=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())).resolve()
out=root/'Content/Developers/Codex/ClickNavigation'
assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()
path='/Game/Tests/GilbertLumi/IdleStance01/System/BP_Gilbert_LocomotionPlayer'
bp=unreal.load_asset(path)
dest=out/'BP_Gilbert_LocomotionPlayer.uasset.before.bak'
if not dest.exists():shutil.copy2(root/'Content/Tests/GilbertLumi/IdleStance01/System/BP_Gilbert_LocomotionPlayer.uasset',dest)
e=unreal.BlueprintEditorLibrary

def wire(a,ap,b,bp):
    assert a.find_output_pin(ap).try_create_connection(b.find_input_pin(bp)),(a.get_node_title(),ap,b.get_node_title(),bp)
def pos(n,x,y):n.set_node_pos(unreal.IntPoint(x,y));return n
def add_gate(g,source,position):
    old=source.list_connected_pins()
    assert len(old)==1,'Manual input execution chain changed; inspect first'
    target=old[0]
    x,y=position
    branch=pos(g.add_branch_node(),x,y)
    controller=pos(g.add_call_function_node('/Script/Engine.Pawn.GetController'),x-300,y+180)
    allowed=pos(g.add_call_function_node('/Script/TheGame.TGClickNavigationComponent.IsManualMovementAllowed'),x,y+180)
    wire(controller,'ReturnValue',allowed,'Controller')
    wire(allowed,'ReturnValue',branch,'Condition')
    assert source.break_single_pin_link(target)
    assert source.try_create_connection(branch.find_execute_pin())
    assert branch.find_then_pin().try_create_connection(target)
    return [branch,controller,allowed]

mg=unreal.BlueprintGraphEditor.get_graph_editor_by_name(bp,'Move')
assert not any(n.get_node_title()=='IsManualMovementAllowed' for n in mg.list_all_nodes()),'Already gated'
with unreal.ScopedEditorTransaction('Gate manual movement and jumping in top-down view'):
    bp.modify()
    entry=next(n for n in mg.list_all_nodes() if isinstance(n,unreal.K2Node_FunctionEntry))
    p=entry.get_node_pos()
    nodes=add_gate(mg,entry.find_then_pin(),(p.x+230,p.y-220))
    mg.add_comment_to_nodes('THIRD PERSON ONLY | Block WASD / stick input, keep navigation acceleration available',nodes,45)
    eg=unreal.BlueprintGraphEditor.get_graph_editor_by_name(bp,'EventGraph')
    jump=next(n for n in eg.list_all_nodes() if n.get_node_title()=='EnhancedInputAction IA_Jump')
    p=jump.get_node_pos()
    nodes=add_gate(eg,jump.find_output_pin('Started'),(p.x+340,p.y-270))
    eg.add_comment_to_nodes('THIRD PERSON ONLY | Do not interrupt a navigation route with the manual jump montage',nodes,45)
    e.compile_blueprint(bp)
    errors={gr.get_name():[n.get_node_title() for n in unreal.BlueprintGraphEditor.get_graph_editor(gr).list_nodes_with_errors()] for gr in e.list_graphs(bp)}
    (out/'hero_gate.json').write_text(json.dumps({'status':str(bp.get_editor_property('status')),'errors':errors},indent=2),encoding='utf-8')
    assert not any(errors.values()),errors
    assert unreal.EditorAssetLibrary.save_loaded_asset(bp,False)
    e.refresh_open_editors_for_blueprint(bp)
print('Manual Move and IA_Jump gated; navigation can still accelerate the hero.')
