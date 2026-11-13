"""Extend the user's existing return graph; retain the manual nodes and settings."""
import unreal,json,shutil
from pathlib import Path
root=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir())).resolve()
out=root/'Developers/Codex/EncounterSetup'
level=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
assert not level.is_in_play_in_editor(), 'Stop Play before editing'
bp=unreal.load_asset('/Game/Prototype/Encounters/BP_WorldEncounter')
g=unreal.BlueprintGraphEditor.get_graph_editor_by_name(bp,'EventGraph')
e=unreal.BlueprintEditorLibrary
nodes={n.get_name():n for n in g.list_all_nodes()}
for required in ('K2Node_IfThenElse_4','K2Node_AIMoveTo_1','K2Node_VariableSet_2','K2Node_CallFunction_6'):
    assert required in nodes, required
assert not nodes['K2Node_IfThenElse_4'].find_output_pin('then').list_connected_pins(), 'Reaggro already wired'
backup=out/'BP_WorldEncounter.before_reaggro.bak'
if not backup.exists(): shutil.copy2(root/'Prototype/Encounters/BP_WorldEncounter.uasset',backup)
player=nodes['K2Node_CallFunction_1']
is_returning=nodes['K2Node_VariableGet_2']
chase=nodes['K2Node_AIMoveTo_0']
return_move=nodes['K2Node_AIMoveTo_1']
return_done=nodes['K2Node_VariableSet_2']
return_retry=nodes['K2Node_CallFunction_6']
new=[]
def call(path,pos):
    n=g.add_call_function_node(path); assert n,path
    n.set_node_pos(unreal.IntPoint(*pos)); new.append(n); return n
def branch(pos):
    n=g.add_branch_node(); n.set_node_pos(unreal.IntPoint(*pos)); new.append(n); return n
def link(a,b): assert a.try_create_connection(b), 'Pin connection failed'
with unreal.ScopedEditorTransaction('Resume encounter chase when hero approaches during retreat'):
    bp.modify()
    distance=call('/Script/Engine.Actor.GetDistanceTo',(1250,-800))
    link(player.find_result_pin(),distance.find_input_pin('OtherActor'))
    close=call('/Script/Engine.KismetMathLibrary.Less_DoubleDouble',(1580,-800))
    link(distance.find_result_pin(),close.find_input_pin('A'))
    assert close.find_input_pin('B').set_pin_value('1000.0')
    far=call('/Script/Engine.KismetMathLibrary.Greater_DoubleDouble',(1580,-580))
    link(distance.find_result_pin(),far.find_input_pin('A'))
    assert far.find_input_pin('B').set_pin_value('1200.0')
    can_return=call('/Script/Engine.KismetMathLibrary.BooleanAND',(1880,-440))
    old_distance=nodes['K2Node_PromotableOperator_1']
    old_return_branch=nodes['K2Node_IfThenElse_2']
    assert old_distance.find_result_pin().break_single_pin_link(old_return_branch.find_input_pin('Condition'))
    link(old_distance.find_result_pin(),can_return.find_input_pin('A'))
    link(far.find_result_pin(),can_return.find_input_pin('B'))
    link(can_return.find_result_pin(),old_return_branch.find_input_pin('Condition'))
    # Check continuously while returning; independent of BeginOverlap events.
    reacquire=branch((1880,-850))
    link(nodes['K2Node_IfThenElse_4'].find_output_pin('then'),reacquire.find_execute_pin())
    link(close.find_result_pin(),reacquire.find_input_pin('Condition'))
    resume=g.add_set_member_variable_node('IsReturning')
    resume.set_node_pos(unreal.IntPoint(2180,-850)); new.append(resume)
    assert resume.find_input_pin('IsReturning').set_pin_value('false')
    link(reacquire.find_output_pin('then'),resume.find_execute_pin())
    link(resume.find_then_pin(),chase.find_execute_pin())
    # Aborting the home movement reports failure. Cancel its delayed retry once chasing.
    retry_guard=branch((1880,200))
    assert return_retry.find_then_pin().break_single_pin_link(return_move.find_execute_pin())
    link(return_retry.find_then_pin(),retry_guard.find_execute_pin())
    link(is_returning.find_result_pin(),retry_guard.find_input_pin('Condition'))
    link(retry_guard.find_output_pin('then'),return_move.find_execute_pin())
    # Recheck the actual detection sphere on arrival, including an already overlapping hero.
    detection=g.add_get_member_variable_node('DetectionZone')
    detection.set_node_pos(unreal.IntPoint(1250,650)); new.append(detection)
    overlapping=call('/Script/Engine.PrimitiveComponent.IsOverlappingActor',(1580,650))
    link(detection.find_result_pin(),overlapping.find_self_pin())
    link(player.find_result_pin(),overlapping.find_input_pin('Other'))
    arrival_guard=branch((1880,500))
    link(return_done.find_then_pin(),arrival_guard.find_execute_pin())
    link(overlapping.find_result_pin(),arrival_guard.find_input_pin('Condition'))
    link(arrival_guard.find_output_pin('then'),nodes['K2Node_CallFunction_0'].find_execute_pin())
    g.add_comment_node('RE-AGGRO: player < 1000 cm during return | Return: home > 1000 AND player > 1200',unreal.Vector2D(1200,-980),unreal.Vector2D(1390,780))
    e.compile_blueprint(bp)
    errors=g.list_nodes_with_errors()
    assert not errors, [n.error_msg for n in errors]
    assert unreal.EditorAssetLibrary.save_loaded_asset(bp,False)
e.refresh_open_editors_for_blueprint(bp)
unreal.get_editor_subsystem(unreal.AssetEditorSubsystem).open_editor_for_assets([bp])
r={'status':str(bp.get_editor_property('status')),'new_nodes':[{'name':n.get_name(),'title':n.get_node_title()} for n in new],'rules':{'home_limit_cm':1000,'lose_hero_cm':1200,'reaggro_hero_cm':1000},'compiler_errors':[]}
(out/'reaggro_applied.json').write_text(json.dumps(r,indent=2),encoding='utf-8')
print(json.dumps(r))
