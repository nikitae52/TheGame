"""Place the practice fight on the first uphill trail from camp."""
import unreal


def place_training_encounter(trail_point):
    assets = unreal.EditorAssetLibrary
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    folder = '/Game/Prototype/MountainTraverse/Encounters'
    name = 'DA_MT_Training'
    scenario = assets.load_asset(f'{folder}/{name}') if assets.does_asset_exist(f'{folder}/{name}') else None
    if scenario is None:
        factory = unreal.DataAssetFactory()
        factory.set_editor_property('data_asset_class', unreal.TGBattleScenario.static_class())
        scenario = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, unreal.TGBattleScenario, factory)
    base = assets.load_asset('/Game/BattleConstructor/Scenarios/DA_BattleDemo_Automatic')
    battle = base.get_editor_property('battle')
    battle.set_editor_property('encounter_id', 'MT_Training')
    battle.set_editor_property('allies', [])
    battle.set_editor_property('enemies', [unreal.TGBattleSquad(squad_id='Training_Peasant', unit_id='Human_Peasant', count=1)])
    scenario.set_editor_property('battle', battle)
    assert assets.save_loaded_asset(scenario, False)

    label = 'Mountain_TrainingEncounter'
    existing = {actor.get_actor_label(): actor for actor in actors.get_all_level_actors()}
    spawn_location = trail_point + unreal.Vector(0, 0, 85)
    rotation = unreal.Rotator(yaw=-114)
    training = existing.get(label)
    if training is None:
        training = actors.spawn_actor_from_class(unreal.TGTrainingEncounter, spawn_location, rotation)
        training.set_actor_label(label)
        training.set_folder_path('MountainTraverse/06 Gameplay')
    else:
        training.set_actor_location_and_rotation(spawn_location, rotation, False, True)
    target = training.get_component_by_class(unreal.TGEnemyHoverComponent)
    target.set_editor_property('battle_scenario', scenario)
    template = assets.load_blueprint_class('/Game/Prototype/Encounters/BP_WorldEncounter')
    model = unreal.get_default_object(template).get_editor_property('mesh').skeletal_mesh_asset
    mesh = training.get_editor_property('mesh')
    mesh.set_skeletal_mesh_asset(model)
    scale = 160 / (2 * model.get_bounds().box_extent.z)
    mesh.set_relative_scale3d(unreal.Vector(scale, scale, scale))
    idle = assets.load_asset('/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle')
    mesh.set_animation_mode(unreal.AnimationMode.ANIMATION_SINGLE_NODE)
    mesh.set_editor_property('animation_data', unreal.SingleAnimationPlayData(
        anim_to_play=idle, saved_looping=True, saved_playing=True))
    return training
