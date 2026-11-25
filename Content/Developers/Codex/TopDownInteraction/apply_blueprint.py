import unreal
import json
import shutil
from pathlib import Path

out = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir())) / 'Developers/Codex/TopDownInteraction'
assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
bp = unreal.load_asset('/Game/ThirdPerson/Blueprints/BP_ThirdPersonPlayerController')
g = unreal.BlueprintGraphEditor.get_graph_editor_by_name(bp, 'EventGraph')
assert not any(n.get_node_title() == 'StopCurrentAction' for n in g.list_all_nodes()), 'Already applied'
source = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir())) / 'ThirdPerson/Blueprints/BP_ThirdPersonPlayerController.uasset'
shutil.copy2(source, out / 'BP_ThirdPersonPlayerController.uasset.before.bak')

def wire(a, ap, b, bp):
    assert a.find_output_pin(ap).try_create_connection(b.find_input_pin(bp)), (ap, bp)

with unreal.ScopedEditorTransaction('Top-down stop, NPC right click and camera drag'):
    bp.modify()
    for old_name, new_name in [('BeginOrbit', 'BeginRightMouseAction'), ('EndOrbit', 'EndRightMouseAction')]:
        old = next(n for n in g.list_all_nodes() if n.get_node_title() == old_name)
        new = g.add_call_function_node('/Script/TheGame.TGExplorationCameraComponent.' + new_name)
        new.set_node_pos(old.get_node_pos())
        for name in ['execute', 'self']:
            pin = old.find_input_pin(name)
            for other in pin.list_connected_pins():
                assert pin.break_single_pin_link(other)
                assert other.try_create_connection(new.find_input_pin(name))
        for other in old.find_output_pin('then').list_connected_pins():
            assert old.find_output_pin('then').break_single_pin_link(other)
            assert new.find_output_pin('then').try_create_connection(other)
        g.remove_nodes([old])
    choices = [a for a in g.list_available_nodes([]) if a.endswith('|SpaceBar') and 'Debug' not in a]
    assert len(choices) == 1, choices
    event = g.create_node_from_name(choices[0], unreal.Vector2D(0, 4750), [])
    event.set_editor_property('consume_input', False)
    stop = g.add_call_function_node('/Script/TheGame.TGClickNavigationComponent.StopCurrentAction')
    stop.set_node_pos(unreal.IntPoint(350, 4750))
    nav = g.add_get_member_variable_node('ClickNavigation')
    nav.set_node_pos(unreal.IntPoint(0, 4920))
    wire(event, 'Pressed', stop, 'execute')
    wire(nav, 'ClickNavigation', stop, 'self')
    g.add_comment_to_nodes('Space: stop top-down movement and cancel queued NPC interaction. Third person jump is preserved.', [event, stop, nav], 40)
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    errors = {graph.get_name(): [n.get_node_title() for n in unreal.BlueprintGraphEditor.get_graph_editor(graph).list_nodes_with_errors()] for graph in unreal.BlueprintEditorLibrary.list_graphs(bp)}
    assert not any(errors.values()), errors
    assert unreal.EditorAssetLibrary.save_loaded_asset(bp, False)
    unreal.BlueprintEditorLibrary.refresh_open_editors_for_blueprint(bp)
    (out / 'applied.json').write_text(json.dumps({'status': str(bp.get_editor_property('status')), 'errors': errors}, indent=2), encoding='utf-8')
print('Controller compiled and saved: Space stop, RMB click / drag.')
