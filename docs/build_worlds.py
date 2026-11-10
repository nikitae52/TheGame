"""Prepare maps in the integration copy only. Run with UnrealEditor-Cmd's Python commandlet."""
import json
from pathlib import Path
import unreal

project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())).resolve()
assert project.name == 'JRPGPrototype', project
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
assets = unreal.AssetToolsHelpers.get_asset_tools()
worlds = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
exploration_map = '/Game/Prototype/Maps/L_Exploration'
battle_map = '/Game/TopDown/Lvl_TopDown'

def material(name, color, roughness=0.8):
    folder = '/Game/Prototype/Materials'
    path = folder + '/' + name
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        return unreal.load_asset(path)
    result = assets.create_asset(name, folder, unreal.Material, unreal.MaterialFactoryNew())
    vector = unreal.MaterialEditingLibrary.create_material_expression(result, unreal.MaterialExpressionConstant3Vector)
    vector.set_editor_property('constant', unreal.LinearColor(*color, 1))
    unreal.MaterialEditingLibrary.connect_material_property(vector, '', unreal.MaterialProperty.MP_BASE_COLOR)
    scalar = unreal.MaterialEditingLibrary.create_material_expression(result, unreal.MaterialExpressionConstant)
    scalar.set_editor_property('r', roughness)
    unreal.MaterialEditingLibrary.connect_material_property(scalar, '', unreal.MaterialProperty.MP_ROUGHNESS)
    unreal.MaterialEditingLibrary.recompile_material(result)
    unreal.EditorAssetLibrary.save_loaded_asset(result, False)
    return result

ground = material('M_Ground', (0.11, 0.19, 0.12))
stone = material('M_Stone', (0.22, 0.27, 0.28))
path_material = material('M_Path', (0.35, 0.29, 0.19))
foliage = material('M_Foliage', (0.045, 0.15, 0.095))
wood = material('M_Wood', (0.14, 0.08, 0.04))
enemy_material = material('M_Enemy', (0.6, 0.07, 0.035), 0.35)
enemy_material.set_editor_property('used_with_skeletal_mesh', True)
unreal.MaterialEditingLibrary.recompile_material(enemy_material)
unreal.EditorAssetLibrary.save_loaded_asset(enemy_material, False)
cube = unreal.load_asset('/Engine/BasicShapes/Cube')
cylinder = unreal.load_asset('/Engine/BasicShapes/Cylinder')
sphere = unreal.load_asset('/Engine/BasicShapes/Sphere')

def shape(name, location, scale, mesh, mat, collision=True):
    actor = actors.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(*location))
    actor.set_actor_label(name)
    actor.static_mesh_component.set_static_mesh(mesh)
    actor.static_mesh_component.set_material(0, mat)
    actor.static_mesh_component.set_collision_enabled(
        unreal.CollisionEnabled.QUERY_AND_PHYSICS if collision else unreal.CollisionEnabled.NO_COLLISION)
    actor.set_actor_scale3d(unreal.Vector(*scale))
    actor.set_editor_property('tags', ['mcp.placement.ok'])
    return actor

if not unreal.EditorAssetLibrary.does_asset_exist(exploration_map):
    assert levels.new_level(exploration_map)
    world = worlds.get_editor_world()
    world.get_world_settings().set_editor_property('default_game_mode', unreal.load_class(None, '/Script/TheGame.JRPGExplorationGameMode'))
    shape('Meadow', (500, 0, -12), (34, 30, 0.24), cube, ground)
    # Slightly raised path with no collision; the character stays on a single flat surface.
    shape('Trail', (500, 0, 0.2), (27, 2.8, 0.004), cube, path_material, False)
    for sign in [-1, 1]:
        shape('BoundarySide', (500, sign * 1470, 65), (34, 0.45, 1.3), cube, stone)
        shape('BoundaryEnd', (500 + sign * 1670, 0, 65), (0.45, 29.4, 1.3), cube, stone)
    for i, (x, y) in enumerate([(-500, -650), (-300, 800), (400, -800), (800, 700), (1350, -650), (1700, 600)]):
        shape('TreeTrunk_%02d' % i, (x, y, 110), (0.55, 0.55, 2.2), cylinder, wood)
        shape('TreeCrown_%02d' % i, (x, y, 300), (3.1, 3.1, 3.6), sphere, foliage, False)
    for i, (x, y) in enumerate([(300, 340), (1000, -350), (1400, 480), (-500, 430)]):
        shape('Rock_%02d' % i, (x, y, 38), (1.2, 0.9, 0.8), sphere, stone)
    shape('EncounterMarker', (650, 0, 1), (2.35, 2.35, 0.02), cylinder, enemy_material, False)
    enemy_class = unreal.load_class(None, '/Script/TheGame.JRPGWorldEnemy')
    assert enemy_class
    enemy = actors.spawn_actor_from_class(enemy_class, unreal.Vector(650, 0, 95))
    enemy.set_actor_label('TrainingGuard_Encounter')
    enemy.set_editor_property('tags', ['mcp.placement.ok'])
    start = actors.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(0, 0, 65), unreal.Rotator(pitch=-12, yaw=0))
    start.set_actor_label('Gilbert_ExplorationStart')
    sun = actors.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, -300, 800), unreal.Rotator(pitch=-48, yaw=-30))
    sun.light_component.set_mobility(unreal.ComponentMobility.MOVABLE)
    sun.light_component.set_intensity(5)
    sky = actors.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0, 0, 250))
    sky.light_component.set_mobility(unreal.ComponentMobility.MOVABLE)
    sky.light_component.set_editor_property('real_time_capture', True)
    actors.spawn_actor_from_class(unreal.SkyAtmosphere, unreal.Vector())
    actors.spawn_actor_from_class(unreal.ExponentialHeightFog, unreal.Vector())
    volume = actors.spawn_actor_from_class(unreal.PostProcessVolume, unreal.Vector())
    volume.set_editor_property('unbound', True)
    settings = volume.get_editor_property('settings')
    settings.set_editor_property('override_auto_exposure_min_brightness', True)
    settings.set_editor_property('override_auto_exposure_max_brightness', True)
    settings.set_editor_property('auto_exposure_min_brightness', 0.0)
    settings.set_editor_property('auto_exposure_max_brightness', 0.0)
    volume.set_editor_property('settings', settings)
    assert levels.save_current_level()

assert levels.load_level(battle_map)
battle_world = worlds.get_editor_world()
battle_world.get_world_settings().set_editor_property('default_game_mode', unreal.load_class(None, '/Script/TheGame.JRPGPrototypeBattleGameMode'))
# Save only this cloned map and its loaded external actors; source FriendGame is untouched.
assert levels.save_current_level()
battle_actors = actors.get_all_level_actors()
units = [a for a in battle_actors if isinstance(a, unreal.TGUnit)]
grids = [a for a in battle_actors if isinstance(a, unreal.TGHexGridManager)]
report = {
    'project': str(project),
    'exploration_map': exploration_map,
    'battle_map': battle_map,
    'battle_units_loaded_in_editor': len(units),
    'battle_grids_loaded_in_editor': len(grids),
    'note': 'World Partition may load additional external actors at runtime.',
}
assert levels.load_level(exploration_map)
worlds.set_level_viewport_camera_info(unreal.Vector(-380, -300, 300), unreal.Rotator(pitch=-22, yaw=25))
report['exploration_actors'] = len(actors.get_all_level_actors())
(project / 'docs' / 'map_preparation.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
print('JRPG_MAPS_PREPARED ' + json.dumps(report))
