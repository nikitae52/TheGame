import unreal,json
from pathlib import Path
out=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()))/'Developers/Codex/EncounterSetup'
level=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
assert not level.is_in_play_in_editor()
bp=unreal.load_asset('/Game/Prototype/Encounters/BP_WorldEncounter')
g=unreal.BlueprintGraphEditor.get_graph_editor_by_name(bp,'EventGraph')
assert not g.list_nodes_with_errors()
assert len(g.list_nodes_of_class(unreal.K2Node_AIMoveTo))==1
cdo=unreal.get_default_object(bp.generated_class())
actors=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
enemy=next(a for a in actors.get_all_level_actors() if a.get_class()==bp.generated_class())
nav=next(a for a in actors.get_all_level_actors() if isinstance(a,unreal.NavMeshBoundsVolume))
world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
assert not unreal.NavigationSystemV1.is_navigation_being_built(world)
path=unreal.NavigationSystemV1.find_path_to_location_synchronously(world,enemy.get_actor_location(),unreal.Vector(0,0,0),enemy)
assert path and path.is_valid() and not path.is_partial()
assert unreal.EditorAssetLibrary.save_loaded_asset(bp,False)
assert level.save_current_level()
unreal.BlueprintEditorLibrary.refresh_open_editors_for_blueprint(bp)
unreal.get_editor_subsystem(unreal.AssetEditorSubsystem).open_editor_for_assets([bp])
r={'status':str(bp.get_editor_property('status')),'speed':cdo.character_movement.max_walk_speed,'nav_path_valid':path.is_valid(),'nav_path_partial':path.is_partial(),'nav_points':len(path.path_points),'runtime_passed':json.loads((out/'runtime_test.json').read_text())['passed']}
(out/'verification.json').write_text(json.dumps(r,indent=2),encoding='utf-8')
print(json.dumps(r))
