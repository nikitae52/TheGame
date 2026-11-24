import unreal
import json
from pathlib import Path
assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
print('MATERIAL_LOCATIONS', str(unreal.BlendableLocation.__dict__))
print('SCENE_IDS', str(unreal.SceneTextureId.__dict__))
for path in ['/Game/Prototype/Encounters/BP_WorldEncounter', '/Game/ThirdPerson/Blueprints/BP_ThirdPersonPlayerController']:
    bp = unreal.load_asset(path)
    g = unreal.BlueprintGraphEditor.get_graph_editor_by_name(bp, 'EventGraph')
    if 'Controller' in path:
        for n in g.list_all_nodes():
            if n.get_node_title() == 'OpenRecruitment':
                print('E_CALL', n.get_name(), [(str(p.get_pin_name()), [(x.get_owning_node().get_name(),x.get_owning_node().get_node_title(),str(x.get_pin_name())) for x in p.list_connected_pins()]) for p in n.list_all_pins()])
    else:
        lib=unreal.SubobjectDataBlueprintFunctionLibrary
        for h in unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem).k2_gather_subobject_data_for_blueprint(bp):
            o=lib.get_object_for_blueprint(lib.get_data(h),bp)
            if isinstance(o,unreal.CapsuleComponent): print('ENEMY_CAPSULE',o.get_name(),str(o.get_collision_response_to_channel(unreal.CollisionChannel.ECC_VISIBILITY)))
print('DIRTY', [x.get_name() for x in unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()], [x.get_name() for x in unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()])
