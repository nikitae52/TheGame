"""Reduce NPC interaction / combat proximity, including placed instance overrides."""
import unreal
import json
import shutil
from pathlib import Path

out = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir())) / 'Developers/Codex/TopDownInteraction'
content = out.parents[2]
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
assert not levels.is_in_play_in_editor()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()
original_map = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world().get_path_name().split('.')[0]
report = {'recruiter_radius': 120, 'battle_radius': 90, 'chase_acceptance': 20, 'blueprints': {}, 'maps': {}}
for path, component, radius in [('/Game/Prototype/NPC/BP_RecruiterNPC', 'InterractionZone', 120), ('/Game/Prototype/Encounters/BP_WorldEncounter', 'BattleTrigger', 90)]:
    bp = unreal.load_asset(path)
    source = content / (path.removeprefix('/Game/') + '.uasset')
    backup = out / (source.stem + '.before_ranges.bak')
    assert not backup.exists(), 'Already backed up / applied'
    shutil.copy2(source, backup)
    bp.modify()
    changed = set()
    lib = unreal.SubobjectDataBlueprintFunctionLibrary
    for handle in unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem).k2_gather_subobject_data_for_blueprint(bp):
        obj = lib.get_object_for_blueprint(lib.get_data(handle), bp)
        if isinstance(obj, unreal.SphereComponent) and obj.get_name() == component + '_GEN_VARIABLE' and obj.get_path_name() not in changed:
            obj.modify()
            obj.set_sphere_radius(radius, False)
            changed.add(obj.get_path_name())
    assert changed, component
    if component == 'BattleTrigger':
        graph = unreal.BlueprintGraphEditor.get_graph_editor_by_name(bp, 'EventGraph')
        chase = [n for n in graph.list_all_nodes() if isinstance(n, unreal.K2Node_AIMoveTo) and n.find_input_pin('TargetActor').list_connected_pins()]
        assert len(chase) == 1
        assert chase[0].find_input_pin('AcceptanceRadius').set_pin_value('20.0')
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    errors = {g.get_name(): [n.get_node_title() for n in unreal.BlueprintGraphEditor.get_graph_editor(g).list_nodes_with_errors()] for g in unreal.BlueprintEditorLibrary.list_graphs(bp)}
    assert not any(errors.values()), errors
    assert unreal.EditorAssetLibrary.save_loaded_asset(bp, False)
    report['blueprints'][path] = {'component': component, 'radius': radius, 'errors': errors}

for path in ['/Game/Prototype/NavigationTest/Maps/L_NavigationPlayground', '/Game/Prototype/Maps/L_Exploration']:
    source = content / (path.removeprefix('/Game/') + '.umap')
    backup = out / (source.stem + '.before_ranges.bak')
    assert not backup.exists()
    shutil.copy2(source, backup)
    current = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world().get_path_name().split('.')[0]
    if current != path: assert levels.load_level(path)
    actors = []
    for actor in unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors():
        if actor.get_class().get_name() not in ['BP_RecruiterNPC_C', 'BP_WorldEncounter_C']: continue
        for sphere in actor.get_components_by_class(unreal.SphereComponent):
            target = {'InterractionZone': 120, 'BattleTrigger': 90}.get(sphere.get_name())
            if target is None: continue
            actor.modify(); sphere.modify()
            sphere.set_sphere_radius(target, False)
            actors.append({'actor': actor.get_actor_label(), 'component': sphere.get_name(), 'radius': sphere.get_unscaled_sphere_radius()})
    assert actors, path
    assert levels.save_current_level()
    report['maps'][path] = actors
if original_map != path: assert levels.load_level(original_map)
(out / 'ranges_applied.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
print(json.dumps(report))
