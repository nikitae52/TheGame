"""Check real navigation connectivity of the playground and capture its overview."""
import unreal,json
from pathlib import Path
out=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()))/'Developers/Codex/NavigationPlayground'
created=json.loads((out/'created.json').read_text(encoding='utf-8'))
world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
assert '/Game/Prototype/NavigationTest/Maps/L_NavigationPlayground.' in world.get_path_name()
assert not unreal.NavigationSystemV1.is_navigation_being_built(world)
targets={k:unreal.Vector(*v) for k,v in created['targets'].items()}
report={'world':world.get_path_name(),'checks':{},'projection':{}}
for name,point in targets.items():
    projected=unreal.NavigationSystemV1.project_point_to_navigation(world,point,None,None,unreal.Vector(100,100,120))
    report['projection'][name]=None if projected is None else [projected.x,projected.y,projected.z]
for name,start,end,reachable in (
    ('wall_detour',targets['start'],targets['detour'],True),
    ('narrow_passage',targets['passage_entry'],targets['passage_exit'],True),
    ('closed_courtyard',targets['start'],targets['courtyard'],False),
    ('isolated_island',targets['start'],targets['island'],False),
):
    path=unreal.NavigationSystemV1.find_path_to_location_synchronously(world,start,end)
    valid=bool(path and path.is_valid())
    partial=bool(path and path.is_partial())
    full=valid and not partial
    report['checks'][name]={'expected_reachable':reachable,'valid':valid,'partial':partial,'fully_reachable':full,'passed':full==reachable,'points':[[p.x,p.y,p.z] for p in path.path_points] if path else []}
report['all_targets_on_navmesh']=all(p is not None for p in report['projection'].values())
report['passed']=all(c['passed'] for c in report['checks'].values()) and report['all_targets_on_navmesh']
actors=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
camera=next(a for a in actors.get_all_level_actors() if a.get_actor_label()=='OverviewCamera_EditorOnly')
settings=world.get_world_settings()
gm=unreal.get_default_object(settings.get_editor_property('default_game_mode'))
report['game_mode_defaults']={'pawn':gm.default_pawn_class.get_path_name(),'controller':gm.player_controller_class.get_path_name()}
assert unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).save_current_level()
(out/'verification.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
assert report['passed'],json.dumps(report)
unreal.AutomationLibrary.finish_loading_before_screenshot()
_nav_playground_capture=unreal.AutomationLibrary.take_high_res_screenshot(1600,1000,str(out/'overview.png'),camera=camera,delay=0.5)
print(json.dumps({'passed':report['passed'],'checks':report['checks'],'all_targets_on_navmesh':report['all_targets_on_navmesh']}))
