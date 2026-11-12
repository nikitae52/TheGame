"""Remove only the agent's last additions and verify against the pre-edit live graph."""
import unreal,json
from pathlib import Path
out=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir())).resolve()/'Developers/Codex/EncounterSetup'
baseline=json.loads((out/'inspection.json').read_text(encoding='utf-8'))
original=next(g for g in baseline['graphs'] if g['name']=='EventGraph')
added=json.loads((out/'reaggro_applied.json').read_text(encoding='utf-8'))['new_nodes']
level=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
assert not level.is_in_play_in_editor(), 'Stop Play before reverting'
bp=unreal.load_asset('/Game/Prototype/Encounters/BP_WorldEncounter')
g=unreal.BlueprintGraphEditor.get_graph_editor_by_name(bp,'EventGraph')
e=unreal.BlueprintEditorLibrary
nodes={n.get_name():n for n in g.list_all_nodes()}
original_names={n['name'] for n in original['nodes']}
added_names={n['name'] for n in added}
assert not original_names.intersection(added_names)
# The earlier ObjectIterator audit can include an already detached, unconnected
# node pending garbage collection. Do not recreate such a deleted editor object.
detached=[n for n in original['nodes'] if n['name'] not in nodes and n['name']=='K2Node_IfThenElse_3' and n['class']=='K2Node_IfThenElse' and all(not p['links'] for p in n['pins'])]
original['nodes']=[n for n in original['nodes'] if n not in detached]
original_names={n['name'] for n in original['nodes']}
assert original_names.issubset(nodes) and set(nodes).issubset(original_names|added_names), 'Graph has subsequent edits; do not overwrite them'
for n in added:
    if n['name'] in nodes: assert nodes[n['name']].get_node_title()==n['title']
def snapshot():
    return {n.get_name():{'class':n.get_class().get_name(),'pins':{str(p.get_pin_name()):{'value':p.get_pin_value(),'links':sorted(c.get_owning_node().get_name()+'.'+str(c.get_pin_name()) for c in p.list_connected_pins())} for p in n.list_all_pins()}} for n in g.list_all_nodes()}
expected={n['name']:{'class':n['class'],'pins':{p['name']:{'value':p['value'],'links':sorted(p['links'])} for p in n['pins']}} for n in original['nodes']}
with unreal.ScopedEditorTransaction('Restore manual encounter return logic before agent reaggro changes'):
    bp.modify()
    g.remove_nodes([nodes[n['name']] for n in added if n['name'] in nodes])
    for c in g.list_comment_nodes():
        if c.get_comment_text()=='RE-AGGRO: player < 1000 cm during return | Return: home > 1000 AND player > 1200':
            g.remove_comment_node(c)
    assert nodes['K2Node_PromotableOperator_1'].find_result_pin().try_create_connection(nodes['K2Node_IfThenElse_2'].find_input_pin('Condition'))
    assert nodes['K2Node_CallFunction_6'].find_then_pin().try_create_connection(nodes['K2Node_AIMoveTo_1'].find_execute_pin())
    actual=snapshot()
    differences={name:{'expected':expected.get(name),'actual':actual.get(name)} for name in set(expected)|set(actual) if expected.get(name)!=actual.get(name)}
    if differences:
        (out/'rollback_differences.json').write_text(json.dumps(differences,indent=2),encoding='utf-8')
    assert not differences,'Graph differs from the pre-edit snapshot; inspect rollback_differences.json'
    e.compile_blueprint(bp)
    assert not g.list_nodes_with_errors(), 'Blueprint compile errors'
    assert snapshot()==expected, 'Compile altered the restored graph'
    assert unreal.EditorAssetLibrary.save_loaded_asset(bp,False)
e.refresh_open_editors_for_blueprint(bp)
result={'restored':True,'matches_pre_edit_graph':True,'original_nodes':len(original_names),'removed_agent_nodes':len(added_names),'status':str(bp.get_editor_property('status'))}
(out/'rollback_verification.json').write_text(json.dumps(result,indent=2),encoding='utf-8')
print(json.dumps(result))
