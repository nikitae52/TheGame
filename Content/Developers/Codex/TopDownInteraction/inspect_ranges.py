import unreal
import json
from pathlib import Path

_ranges_out = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir())) / 'Developers/Codex/TopDownInteraction'
_ranges_levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
assert not _ranges_levels.is_in_play_in_editor(), 'PIE is running'
_ranges_world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
report = {'map': _ranges_world.get_path_name(), 'dirty_maps': [p.get_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()], 'dirty_assets': [p.get_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()], 'blueprints': {}, 'actors': []}
for path in ['/Game/Prototype/NPC/BP_RecruiterNPC', '/Game/Prototype/Encounters/BP_WorldEncounter']:
    bp = unreal.load_asset(path)
    components = []
    lib = unreal.SubobjectDataBlueprintFunctionLibrary
    for handle in unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem).k2_gather_subobject_data_for_blueprint(bp):
        obj = lib.get_object_for_blueprint(lib.get_data(handle), bp)
        if isinstance(obj, unreal.SphereComponent):
            components.append({'name': obj.get_name(), 'path': obj.get_path_name(), 'radius': obj.get_unscaled_sphere_radius(), 'scaled_radius': obj.get_scaled_sphere_radius(), 'location': str(obj.get_editor_property('relative_location')), 'scale': str(obj.get_editor_property('relative_scale3d'))})
    g = unreal.BlueprintGraphEditor.get_graph_editor_by_name(bp, 'EventGraph')
    relevant = []
    for n in g.list_all_nodes():
        if any(s in n.get_node_title() for s in ['AI Move', 'Sphere', 'Radius', 'Begin Overlap']):
            relevant.append({'name': n.get_name(), 'title': n.get_node_title(), 'pins': [{'name': str(p.get_pin_name()), 'value': p.get_pin_value(), 'links': [x.get_owning_node().get_node_title() for x in p.list_connected_pins()]} for p in n.list_all_pins()]})
    report['blueprints'][path] = {'components': components, 'nodes': relevant}
for actor in unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors():
    if actor.get_class().get_name() not in ['BP_RecruiterNPC_C', 'BP_WorldEncounter_C']: continue
    spheres = [{'name': c.get_name(), 'radius': c.get_unscaled_sphere_radius(), 'scaled_radius': c.get_scaled_sphere_radius()} for c in actor.get_components_by_class(unreal.SphereComponent)]
    report['actors'].append({'name': actor.get_name(), 'label': actor.get_actor_label(), 'spheres': spheres})
(_ranges_out / 'ranges_before.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
print(json.dumps(report))
