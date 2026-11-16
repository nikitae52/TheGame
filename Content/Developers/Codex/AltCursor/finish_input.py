"""Finish compilation/save after the removal succeeded and comment API lookup interrupted apply_input."""
import unreal,json
from pathlib import Path
out=Path(unreal.Paths.project_content_dir())/'Developers/Codex/AltCursor'
assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()
assert all(p.get_path_name()=='/Game/ThirdPerson/Blueprints/BP_ThirdPersonPlayerController' for p in unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages())
bp=unreal.load_asset('/Game/ThirdPerson/Blueprints/BP_ThirdPersonPlayerController')
g=unreal.BlueprintGraphEditor.get_graph_editor_by_name(bp,'EventGraph')
assert not any(isinstance(n,unreal.K2Node_InputKey) and n.get_node_title()=='Tab' for n in g.list_all_nodes())
g.add_comment_node('CURRENT CURSOR INPUT | Hold Alt in third person; native HUD policy. Tab binding removed.',unreal.Vector2D(-50,6500),unreal.Vector2D(900,180))
unreal.BlueprintEditorLibrary.compile_blueprint(bp)
errors={graph.get_name():[n.get_node_title() for n in unreal.BlueprintGraphEditor.get_graph_editor(graph).list_nodes_with_errors()] for graph in unreal.BlueprintEditorLibrary.list_graphs(bp)}
assert not any(errors.values()),errors
assert unreal.EditorAssetLibrary.save_loaded_asset(bp,False)
(out/'applied.json').write_text(json.dumps({'errors':errors,'removed_tab':True,'pointer_input':'native held Alt'},indent=2),encoding='utf-8')
print('Tab removed, controller compiled and saved; no dirty assets remain.')
