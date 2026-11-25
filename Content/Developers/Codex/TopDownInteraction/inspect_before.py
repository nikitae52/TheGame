import unreal
import json
from pathlib import Path

world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
data = {'map': world.get_path_name(), 'dirty_maps': [x.get_name() for x in unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()], 'dirty_content': [x.get_name() for x in unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()]}
data['recruiters'] = []
for actor in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.TGRecruiter):
    item = {'name': actor.get_name(), 'location': str(actor.get_actor_location()), 'components': []}
    for c in actor.get_components_by_class(unreal.PrimitiveComponent):
        item['components'].append({'name': c.get_name(), 'type': c.get_class().get_name(), 'visibility': str(c.get_collision_response_to_channel(unreal.CollisionChannel.ECC_VISIBILITY)), 'bounds': str(c.get_local_bounds()) if isinstance(c, unreal.BoxComponent) else '', 'profile': c.get_collision_profile_name()})
    data['recruiters'].append(item)
bp = unreal.load_asset('/Game/ThirdPerson/Blueprints/BP_ThirdPersonPlayerController')
graph = unreal.BlueprintGraphEditor.get_graph_editor_by_name(bp, 'EventGraph')
data['input_nodes'] = [{'name': n.get_name(), 'title': n.get_node_title()} for n in graph.list_all_nodes() if any(x in n.get_node_title() for x in ['Right Mouse', 'Orbit', 'Space', 'Click Navigation', 'Cancel'])]
Path(unreal.Paths.project_content_dir(), 'Developers/Codex/TopDownInteraction/before.json').write_text(json.dumps(data, indent=2, default=str), encoding='utf-8')
print(json.dumps(data, default=str))
