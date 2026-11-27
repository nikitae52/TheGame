"""Place pawn-only barriers inside the collision terrain's exposed perimeter."""
import math
import runpy
from pathlib import Path

import unreal


def place_mountain_boundaries():
    source = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))/'LevelReferences/build_terrain.py'
    cliff_edge = runpy.run_path(str(source))['cliff_edge']
    # Follow the valley lip closely at the overlook and keep the cave's return ledge inside.
    east = [(cliff_edge(y)-1.25,y) for y in range(-116,98,3)]
    east.append((cliff_edge(98)-1.25,98))
    perimeter = [(-89,-116),*east,(-89,98)]
    actor_api = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    actors = {actor.get_actor_label():actor for actor in actor_api.get_all_level_actors()}
    barriers = []
    for index,((ax,ay),(bx,by)) in enumerate(zip(perimeter,perimeter[1:]+perimeter[:1]),1):
        label = f'MT_EdgeBarrier_{index:02d}'
        yaw = math.degrees(math.atan2(by-ay,bx-ax))
        location = unreal.Vector((ax+bx)*50,(ay+by)*50,3000)
        rotation = unreal.Rotator(yaw=yaw)
        actor = actors.get(label) or actor_api.spawn_actor_from_class(unreal.TriggerBox,location,rotation)
        assert actor,label
        actor.modify()
        actor.set_actor_label(label)
        actor.set_folder_path('MountainTraverse/00 Setup/Edge Barriers')
        actor.set_actor_location_and_rotation(location,rotation,False,True)
        actor.set_actor_hidden_in_game(True)
        box = actor.get_component_by_class(unreal.BoxComponent)
        box.modify()
        box.set_box_extent(unreal.Vector(math.hypot(bx-ax,by-ay)*50+44,38,10000),True)
        box.set_editor_property('generate_overlap_events',False)
        box.set_collision_enabled(unreal.CollisionEnabled.QUERY_ONLY)
        box.set_collision_response_to_all_channels(unreal.CollisionResponseType.ECR_IGNORE)
        box.set_collision_response_to_channel(unreal.CollisionChannel.ECC_PAWN,unreal.CollisionResponseType.ECR_BLOCK)
        box.set_editor_property('can_ever_affect_navigation',True)
        barriers.append(actor)
    return barriers
