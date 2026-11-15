"""Remove the old Tab toggle. Native HUD policy now reads held Alt, including during UIOnly."""
import unreal,json,shutil
from pathlib import Path
root=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())).resolve()
out=root/'Content/Developers/Codex/AltCursor'
assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()
file=root/'Content/ThirdPerson/Blueprints/BP_ThirdPersonPlayerController.uasset'
if not (out/'BP_ThirdPersonPlayerController.uasset.before.bak').exists():shutil.copy2(file,out/'BP_ThirdPersonPlayerController.uasset.before.bak')
bp=unreal.load_asset('/Game/ThirdPerson/Blueprints/BP_ThirdPersonPlayerController')
g=unreal.BlueprintGraphEditor.get_graph_editor_by_name(bp,'EventGraph')
tabs=[n for n in g.list_all_nodes() if isinstance(n,unreal.K2Node_InputKey) and n.get_node_title()=='Tab']
assert len(tabs)==1,'Expected existing Tab toggle; inspect before reapplying'
tab=tabs[0];actions=[p.get_owning_node() for p in tab.find_output_pin('Pressed').list_connected_pins()]
assert len(actions)==1 and actions[0].get_node_title()=='TogglePointerMode'
action=actions[0];owners=[p.get_owning_node() for p in action.find_input_pin('PlayerController').list_connected_pins()]
assert len(owners)==1
owner=owners[0]
assert all(p.get_owning_node()==action for output in owner.list_output_pins() for p in output.list_connected_pins())
with unreal.ScopedEditorTransaction('Replace Tab toggle with native held-Alt cursor policy'):
    bp.modify();g.remove_nodes([tab,action,owner])
    g.add_comment_node('CURRENT CURSOR INPUT | Hold Alt in third person; native HUD policy. Tab binding removed.',unreal.Vector2D(-50,6500),unreal.Vector2D(900,180))
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    errors={graph.get_name():[n.get_node_title() for n in unreal.BlueprintGraphEditor.get_graph_editor(graph).list_nodes_with_errors()] for graph in unreal.BlueprintEditorLibrary.list_graphs(bp)}
    assert not any(errors.values()),errors
    assert unreal.EditorAssetLibrary.save_loaded_asset(bp,False)
    (out/'applied.json').write_text(json.dumps({'errors':errors,'removed_tab':True,'pointer_input':'native held Alt'},indent=2),encoding='utf-8')
print('Removed Tab toggle, preserving P/V and the existing view-input synchronization callback.')
