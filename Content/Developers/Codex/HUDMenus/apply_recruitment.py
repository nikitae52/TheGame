"""Replace only the existing nearby-NPC E launcher with the new menu presenter."""
import unreal,json,hashlib,shutil
from pathlib import Path
root=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())).resolve()
out=root/'Content/Developers/Codex/HUDMenus'
assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()
file=root/'Content/ThirdPerson/Blueprints/BP_ThirdPersonPlayerController.uasset'
if not (out/'BP_ThirdPersonPlayerController.uasset.before.bak').exists():shutil.copy2(file,out/'BP_ThirdPersonPlayerController.uasset.before.bak')
bp=unreal.load_asset('/Game/ThirdPerson/Blueprints/BP_ThirdPersonPlayerController')
g=unreal.BlueprintGraphEditor.get_graph_editor_by_name(bp,'EventGraph')
nodes={n.get_name():n for n in g.list_all_nodes()}
assert nodes['K2Node_CreateWidget_1'].find_input_pin('Class').get_pin_value()=='/Game/Prototype/UI/WBP_RecruitmentMenu.WBP_RecruitmentMenu_C'
with unreal.ScopedEditorTransaction('Open the handout recruitment shop through the exploration presenter'):
    bp.modify()
    g.remove_nodes([nodes[n] for n in ('K2Node_CallFunction_9','K2Node_CreateWidget_1','K2Node_CallFunction_7','K2Node_VariableSet_0','K2Node_CallFunction_8')])
    call=g.add_call_function_node('/Script/TheGame.TGExplorationHUDLibrary.OpenRecruitment')
    call.set_node_pos(unreal.IntPoint(1150,650))
    for source,sp,dest,dp in [(nodes['K2Node_MacroInstance_3'],'Is Valid',call,'execute'),(nodes['K2Node_Self_1'],'self',call,'PlayerController'),(nodes['K2Node_VariableGet_1'],'CurrentRecruiter',call,'Recruiter')]:
        assert source.find_output_pin(sp).try_create_connection(dest.find_input_pin(dp))
    g.add_comment_to_nodes('E near a recruiter | handout shop, modal input and shared close/restore',[call],45)
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    errors={gr.get_name():[n.get_node_title() for n in unreal.BlueprintGraphEditor.get_graph_editor(gr).list_nodes_with_errors()] for gr in unreal.BlueprintEditorLibrary.list_graphs(bp)}
    assert not any(errors.values()),errors
    assert unreal.EditorAssetLibrary.save_loaded_asset(bp,False)
    hashes={str(p.relative_to(root)):hashlib.sha256(p.read_bytes()).hexdigest() for p in (root/'Content/UI/WBP_Spellbook.uasset',root/'Content/UI/RecruitmentShop/WBP_RecruitmentShop.uasset',root/'Content/UI/OpenWorld/WBP_OpenWorldUI.uasset')}
    (out/'applied.json').write_text(json.dumps({'status':str(bp.get_editor_property('status')),'errors':errors,'widget_hashes':hashes},indent=2),encoding='utf-8')
print('Saved E -> handout recruitment shop; widget art and original battle book unchanged.')
