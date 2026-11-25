import unreal
import shutil
import json
from pathlib import Path

out = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir())) / 'Developers/Codex/TopDownInteraction'
content = out.parents[2]
assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()
enemy = unreal.load_asset('/Game/Prototype/Encounters/BP_WorldEncounter')
controller = unreal.load_asset('/Game/ThirdPerson/Blueprints/BP_ThirdPersonPlayerController')
for bp, relative in [(enemy, 'Prototype/Encounters/BP_WorldEncounter.uasset'), (controller, 'ThirdPerson/Blueprints/BP_ThirdPersonPlayerController.uasset')]:
    backup = out / (bp.get_name() + '.before_hover_presentation.bak')
    assert not backup.exists(), 'Already applied / backed up'
    shutil.copy2(content / relative, backup)

with unreal.ScopedEditorTransaction('Enemy hover outline and third-person-only keyboard recruitment'):
    enemy.modify(); controller.modify()
    subsystem = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
    handles = subsystem.k2_gather_subobject_data_for_blueprint(enemy)
    params = unreal.AddNewSubobjectParams(parent_handle=handles[0], new_class=unreal.TGEnemyHoverComponent, blueprint_context=enemy)
    handle, reason = subsystem.add_new_subobject(params)
    assert unreal.SubobjectDataBlueprintFunctionLibrary.is_handle_valid(handle), str(reason)
    assert subsystem.rename_subobject(handle, unreal.Text('EnemyHover'))

    g = unreal.BlueprintGraphEditor.get_graph_editor_by_name(controller, 'EventGraph')
    old = next(n for n in g.list_all_nodes() if n.get_node_title() == 'OpenRecruitment')
    new = g.add_call_function_node('/Script/TheGame.TGExplorationHUDLibrary.OpenRecruitmentFromKeyboard')
    new.set_node_pos(old.get_node_pos())
    for name in ['execute', 'PlayerController', 'Recruiter']:
        pin = old.find_input_pin(name)
        for other in pin.list_connected_pins():
            assert pin.break_single_pin_link(other)
            assert other.try_create_connection(new.find_input_pin(name))
    for name in ['then', 'ReturnValue']:
        pin = old.find_output_pin(name)
        for other in pin.list_connected_pins():
            assert pin.break_single_pin_link(other)
            assert new.find_output_pin(name).try_create_connection(other)
    g.remove_nodes([old])
    g.add_comment_to_nodes('E: nearby recruitment in third person. Top-down recruitment uses RMB.', [new], 40)
    report = {}
    for bp in [enemy, controller]:
        unreal.BlueprintEditorLibrary.compile_blueprint(bp)
        errors = {graph.get_name(): [n.get_node_title() for n in unreal.BlueprintGraphEditor.get_graph_editor(graph).list_nodes_with_errors()] for graph in unreal.BlueprintEditorLibrary.list_graphs(bp)}
        assert not any(errors.values()), errors
        assert unreal.EditorAssetLibrary.save_loaded_asset(bp, False)
        report[bp.get_name()] = {'status': str(bp.get_editor_property('status')), 'errors': errors}
(out / 'hover_presentation_applied.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
print('EnemyHover component and keyboard-only recruitment handler saved.')
