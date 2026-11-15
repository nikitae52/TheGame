"""Bridge native view restoration to the existing controller Blueprint variables."""
import unreal,json
from pathlib import Path
out=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()))/'Developers/Codex/TravelIntegration'
assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()
bp=unreal.load_asset('/Game/ThirdPerson/Blueprints/BP_ThirdPersonPlayerController')
gm=unreal.load_asset('/Game/Prototype/NavigationTest/Blueprints/BP_NavigationPlaygroundGameMode')
e=unreal.BlueprintEditorLibrary

def pos(n,x,y):n.set_node_pos(unreal.IntPoint(x,y));return n
def call(g,path,x,y):return pos(g.add_call_function_node(path),x,y)
def wire(a,ap,b,bp):
    assert a.find_output_pin(ap).try_create_connection(b.find_input_pin(bp)),(a.get_node_title(),ap,b.get_node_title(),bp)
tg=unreal.BlueprintGraphEditor.get_graph_editor_by_name(bp,'ToggleExplorationView')
assert not any(n.get_node_title()=='PrepareViewToggle' for n in tg.list_all_nodes()),'Already installed'
sub=unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
camera=next(unreal.SubobjectDataBlueprintFunctionLibrary.get_object_for_blueprint(unreal.SubobjectDataBlueprintFunctionLibrary.get_data(h),bp)
            for h in sub.k2_gather_subobject_data_for_blueprint(bp)
            if isinstance(unreal.SubobjectDataBlueprintFunctionLibrary.get_object_for_blueprint(unreal.SubobjectDataBlueprintFunctionLibrary.get_data(h),bp),unreal.TGExplorationCameraComponent))
sensitivity=camera.get_editor_property('orbit_sensitivity')
with unreal.ScopedEditorTransaction('Restore camera modes across battle travel'):
    bp.modify();gm.modify()
    entry=next(n for n in tg.list_all_nodes() if isinstance(n,unreal.K2Node_FunctionEntry))
    links=entry.find_then_pin().list_connected_pins();assert len(links)==1
    target=links[0]
    prepare=call(tg,'/Script/TheGame.TGExplorationCameraComponent.PrepareViewToggle',180,-250)
    comp=pos(tg.add_get_member_variable_node('ExplorationCamera'),-50,-100)
    wire(comp,'ExplorationCamera',prepare,'self')
    assert entry.find_then_pin().break_single_pin_link(target)
    wire(entry,'then',prepare,'execute');assert prepare.find_then_pin().try_create_connection(target)
    tg.add_comment_to_nodes('Capture the third-person settings BEFORE V changes the camera',[prepare,comp],40)

    eg=unreal.BlueprintGraphEditor.get_graph_editor_by_name(bp,'EventGraph')
    restored=pos(eg.add_component_bound_event_node(camera,'OnViewStateRestored'),0,4700)
    assert restored
    choices=[a for a in eg.list_available_nodes([]) if 'breaktgexplorationviewstate' in ''.join(c.lower() for c in a if c.isalnum())]
    assert len(choices)==1,choices
    state=eg.create_node_from_name(choices[0],unreal.Vector2D(0,4950),[])
    assert state
    struct_input=state.find_input_pin_by_index(0)
    assert restored.find_output_pin('ViewState').try_create_connection(struct_input)
    mode=pos(eg.add_set_member_variable_node('IsTopDownView'),390,4700)
    rotation=pos(eg.add_set_member_variable_node('SavedThirdPersonRotation'),690,4700)
    length=pos(eg.add_set_member_variable_node('SavedThirdPersonArmLength'),1050,4700)
    apply=call(eg,bp.generated_class().get_path_name()+':ApplyExplorationViewInput',1420,4700)
    topdown=state.find_output_pin('bTopDown')
    if not topdown:topdown=state.find_output_pin('TopDown')
    assert topdown.try_create_connection(mode.find_input_pin('IsTopDownView'))
    wire(state,'ThirdPersonRotation',rotation,'SavedThirdPersonRotation')
    wire(state,'ThirdPersonArmLength',length,'SavedThirdPersonArmLength')
    wire(restored,'then',mode,'execute');wire(mode,'then',rotation,'execute')
    wire(rotation,'then',length,'execute');wire(length,'then',apply,'execute')
    eg.add_comment_to_nodes('AFTER TRAVEL | Synchronize mode + third-person cache, then restore cursor and movement policy',[restored,state,mode,rotation,length,apply],50)

    # Use the shared delayed exploration initialization on the playground too.
    e.reparent_blueprint(gm,unreal.JRPGExplorationGameMode)
    e.compile_blueprint(gm)
    cdo=unreal.get_default_object(gm.generated_class())
    cdo.set_editor_property('bShowExplorationOverlay',False)
    e.compile_blueprint(gm);e.compile_blueprint(bp)
    r={'orbit_sensitivity_preserved':sensitivity,'blueprints':{}}
    for asset in (bp,gm):
        errors={g.get_name():[n.get_node_title() for n in unreal.BlueprintGraphEditor.get_graph_editor(g).list_nodes_with_errors()] for g in e.list_graphs(asset)}
        r['blueprints'][asset.get_name()]={'status':str(asset.get_editor_property('status')),'errors':errors}
        assert not any(errors.values()),errors
        assert unreal.EditorAssetLibrary.save_loaded_asset(asset,False)
        e.refresh_open_editors_for_blueprint(asset)
    (out/'applied.json').write_text(json.dumps(r,indent=2),encoding='utf-8')
print('Camera restore event and playground exploration GameMode compiled and saved. Sensitivity:',sensitivity)
