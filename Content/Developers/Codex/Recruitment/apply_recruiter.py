"""Give the existing NPC its native offer data, preserving its components and interaction graph."""
import unreal,json
from pathlib import Path
out=Path(unreal.Paths.project_content_dir())/'Developers/Codex/Recruitment'
assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()
bp=unreal.load_asset('/Game/Prototype/NPC/BP_RecruiterNPC')
assert not isinstance(unreal.get_default_object(bp.generated_class()),unreal.TGRecruiter),'Already applied; inspect first'
with unreal.ScopedEditorTransaction('Add actual recruitment offers to the existing NPC'):
    bp.modify()
    unreal.BlueprintEditorLibrary.reparent_blueprint(bp,unreal.TGRecruiter.static_class())
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    errors={g.get_name():[n.get_node_title() for n in unreal.BlueprintGraphEditor.get_graph_editor(g).list_nodes_with_errors()] for g in unreal.BlueprintEditorLibrary.list_graphs(bp)}
    assert not any(errors.values()),errors
    cdo=unreal.get_default_object(bp.generated_class())
    assert isinstance(cdo,unreal.TGRecruiter)
    offers=cdo.get_editor_property('Offers')
    assert [(str(o.get_editor_property('UnitId')),o.get_editor_property('UnitPrice')) for o in offers]==[('Human_Archer',40),('Human_Guard',60),('Human_Peasant',25)]
    assert unreal.EditorAssetLibrary.save_loaded_asset(bp,False)
    r={'errors':errors,'offers':[{'unit':str(o.get_editor_property('UnitId')),'price':o.get_editor_property('UnitPrice')} for o in offers],
       'dirty_maps':[p.get_path_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()]}
    (out/'applied.json').write_text(json.dumps(r,indent=2),encoding='utf-8')
print(json.dumps(r))
