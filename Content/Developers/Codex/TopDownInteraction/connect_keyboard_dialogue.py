"""Route the existing E event to dialogue in third person, retaining the nearby-NPC guard."""
import unreal,json,zipfile,hashlib
from pathlib import Path
assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()
root=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
name='Content/ThirdPerson/Blueprints/BP_ThirdPersonPlayerController.uasset'
checkpoint=root/'docs/rollback/before_keyboard_dialogue_2026-11-21.zip'
assert not checkpoint.exists(),'Do not replace the pre-change checkpoint'
data=(root/name).read_bytes()
with zipfile.ZipFile(checkpoint,'x',zipfile.ZIP_DEFLATED) as z:
    z.writestr(name,data)
    z.writestr('manifest.json',json.dumps({'purpose':'Third-person E before routing to dialogue','files':{name:{'sha256':hashlib.sha256(data).hexdigest(),'size':len(data)}}},indent=2))
bp=unreal.load_asset('/Game/ThirdPerson/Blueprints/BP_ThirdPersonPlayerController')
g=unreal.BlueprintGraphEditor.get_graph_editor_by_name(bp,'EventGraph')
old=next(n for n in g.list_all_nodes() if n.get_node_title()=='OpenRecruitmentFromKeyboard')
incoming=old.find_input_pin('execute').list_connected_pins();assert len(incoming)==1
player=old.find_input_pin('PlayerController').list_connected_pins()[0]
recruiter=old.find_input_pin('Recruiter').list_connected_pins()[0]
point=old.get_node_pos()
def pos(n,x,y):n.set_node_pos(unreal.IntPoint(x,y));return n
def wire(a,ap,b,bp):assert a.find_output_pin(ap).try_create_connection(b.find_input_pin(bp)),(ap,bp)
with unreal.ScopedEditorTransaction('E opens the same recruiter dialogue in third person'):
    bp.modify();g.remove_nodes([old])
    branch=pos(g.add_branch_node(),point.x,point.y)
    camera=pos(g.add_get_member_variable_node('ExplorationCamera'),point.x-250,point.y+220)
    view=pos(g.add_get_member_variable_node('bTopDownCameraEnabled','/Script/TheGame.TGExplorationCameraComponent'),point.x,point.y+220)
    wire(camera,'ExplorationCamera',view,'self');wire(view,'bTopDownCameraEnabled',branch,'Condition')
    assert incoming[0].try_create_connection(branch.find_input_pin('execute'))
    hud=pos(g.add_call_function_node('/Script/TheGame.TGExplorationHUDLibrary.GetPresenter'),point.x+280,point.y+250)
    assert player.try_create_connection(hud.find_input_pin('PlayerController'))
    dialogue=pos(g.add_call_function_node('/Script/TheGame.TGExplorationHUDSubsystem.OpenDialogue'),point.x+580,point.y+70)
    wire(hud,'ReturnValue',dialogue,'self');wire(branch,'else',dialogue,'execute')
    assert recruiter.try_create_connection(dialogue.find_input_pin('Recruiter'))
    g.add_comment_to_nodes('E | Nearby recruiter dialogue in THIRD PERSON only. Top-down uses RMB > Talk.',[branch,camera,view,hud,dialogue],45)
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    errors={graph.get_name():[n.get_node_title() for n in unreal.BlueprintGraphEditor.get_graph_editor(graph).list_nodes_with_errors()] for graph in unreal.BlueprintEditorLibrary.list_graphs(bp)}
    assert not any(errors.values()),errors
    assert unreal.EditorAssetLibrary.save_loaded_asset(bp,False)
prompt=unreal.load_asset('/Game/Prototype/UI/WBP_InteractionPrompt')
tree=next(o for o in unreal.ObjectIterator(unreal.WidgetTree) if o.get_outer()==prompt)
print('EXISTING_PROMPT',[(unreal.Object.get_name(w),str(w.get_text())) for w in unreal.ObjectIterator(unreal.TextBlock) if w.get_outer()==tree])
print('KEYBOARD_DIALOGUE_CONNECTED',json.dumps(errors))
