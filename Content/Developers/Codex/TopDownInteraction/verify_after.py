import unreal
import json
from pathlib import Path

out = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir())) / 'Developers/Codex/TopDownInteraction'
assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
bp = unreal.load_asset('/Game/ThirdPerson/Blueprints/BP_ThirdPersonPlayerController')
g = unreal.BlueprintGraphEditor.get_graph_editor_by_name(bp, 'EventGraph')
nodes = g.list_all_nodes()
space = next(n for n in nodes if n.get_node_title() == 'Space Bar')
right = next(n for n in nodes if n.get_node_title() == 'Right Mouse Button')
def targets(node, pin):
    return [p.get_owning_node().get_node_title() for p in node.find_output_pin(pin).list_connected_pins()]
checks = {
    'space_bound_to_stop': targets(space, 'Pressed') == ['StopCurrentAction'],
    'space_does_not_consume_character_input': not space.get_editor_property('consume_input'),
    'rmb_press_bound_to_action': targets(right, 'Pressed') == ['BeginRightMouseAction'],
    'rmb_release_bound_to_action': targets(right, 'Released') == ['EndRightMouseAction'],
    'hover_material_saved': unreal.EditorAssetLibrary.does_asset_exist('/Game/Prototype/Interaction/M_NPCHover'),
    'no_dirty_maps': not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages(),
    'no_dirty_assets': not unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages(),
}
errors = {graph.get_name(): [n.get_node_title() for n in unreal.BlueprintGraphEditor.get_graph_editor(graph).list_nodes_with_errors()] for graph in unreal.BlueprintEditorLibrary.list_graphs(bp)}
checks['blueprint_without_errors'] = not any(errors.values())
checks['keyboard_uses_third_person_handler'] = any(n.get_node_title() == 'OpenRecruitmentFromKeyboard' for n in nodes)
checks['custom_depth_stencil_enabled'] = unreal.SystemLibrary.get_console_variable_int_value('r.CustomDepth') == 3
enemy = unreal.load_asset('/Game/Prototype/Encounters/BP_WorldEncounter')
lib = unreal.SubobjectDataBlueprintFunctionLibrary
checks['enemy_has_hover_component'] = any(isinstance(lib.get_object_for_blueprint(lib.get_data(h), enemy), unreal.TGEnemyHoverComponent) for h in unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem).k2_gather_subobject_data_for_blueprint(enemy))
checks['enemy_blueprint_without_errors'] = not any(unreal.BlueprintGraphEditor.get_graph_editor(g).list_nodes_with_errors() for g in unreal.BlueprintEditorLibrary.list_graphs(enemy))
report = {'checks': checks, 'errors': errors, 'passed': all(checks.values())}
(out / 'verification.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
assert report['passed'], report
print('TOP_DOWN_INTERACTION_VERIFICATION', json.dumps(report))
