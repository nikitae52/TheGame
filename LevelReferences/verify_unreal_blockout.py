"""Unreal Editor Python. Check terrain collision, route connectivity and a Play run."""
import json
import time
import traceback
from pathlib import Path
import unreal

mt_out = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()))/'MountainTraverse'
mt_levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
mt_actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
mt_editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
mt_world = mt_editor.get_editor_world()
assert 'L_MountainTraverse_Blockout' in mt_world.get_path_name()
assert not mt_levels.is_in_play_in_editor()
mt_points = {name:unreal.Vector(*pos) for name,pos in json.loads((mt_out/'landmarks.json').read_text()).items()}
mt_checks = {'world':mt_world.get_path_name(),'ground':{},'routes':{},'play':{}}
mt_pairs = [
    ('Camp_Start','Camp_Recruiter'), ('Camp_Start','Camp_DigNPC'), ('Camp_DigNPC','Dig_Shelf'),
    ('Camp_Start','Encounter_A'), ('Encounter_A','Overlook'), ('Overlook','Route_Junction'),
    ('Route_Junction','Crystal_01'), ('Crystal_01','Encounter_B'), ('Encounter_B','Crystal_02'),
    ('Crystal_02','Encounter_C'), ('Encounter_C','Crystal_03'), ('Crystal_03','Shortcut_Bend'),
    ('Shortcut_Bend','Route_Junction'), ('Crystal_03','Camp_Start'),
]


def mt_ground(world, p):
    h=unreal.SystemLibrary.line_trace_single(world,p+unreal.Vector(0,0,160),p-unreal.Vector(0,0,160),
                unreal.TraceTypeQuery.ECC_VISIBILITY,False,[],unreal.DrawDebugTrace.NONE,False)
    fields=h.to_tuple() if h else None
    return fields[5] if fields and fields[0] else None


def mt_route(world,a,b,pc=None):
    path=unreal.NavigationSystemV1.find_path_to_location_synchronously(world,a,b,pc)
    return {'valid':bool(path and path.is_valid() and not path.is_partial()),
            'length_m':round(path.get_path_length()/100,2) if path and path.is_valid() else None}


def mt_publish():
    (mt_out/'verification.json').write_text(json.dumps(mt_checks,indent=2),encoding='utf-8')


for name,p in mt_points.items():
    hit=mt_ground(mt_world,p)
    nav_p=unreal.NavigationSystemV1.project_point_to_navigation(mt_world,p,None,None,unreal.Vector(35,35,95))
    mt_checks['ground'][name]={'trace':bool(hit is not None), 'nav_projection':bool(nav_p is not None),
                                'trace_error_cm':round(abs(hit.z-p.z),2) if hit is not None else None}
for a,b in mt_pairs:
    mt_checks['routes'][a+' -> '+b]=mt_route(mt_world,mt_points[a],mt_points[b])
mt_publish()
assert all(c['trace'] and c['nav_projection'] for c in mt_checks['ground'].values()), 'Landmark collision or nav projection failed'
assert all(c['valid'] for c in mt_checks['routes'].values()), 'A route is disconnected'
mt_camera_hit=unreal.SystemLibrary.line_trace_single(mt_world,unreal.Vector(7800,-2600,0),unreal.Vector(4650,-2600,0),
                   unreal.TraceTypeQuery.ECC_CAMERA,False,[],unreal.DrawDebugTrace.NONE,False)
mt_checks['cliff_blocks_camera']=bool(mt_camera_hit and mt_camera_hit.to_tuple()[0])
mt_publish()
assert mt_checks['cliff_blocks_camera'],'No camera collision on the lookout cliff'

mt_started=time.monotonic()
mt_phase='spawn'


def mt_check(name, value):
    mt_checks['play'][name]=bool(value)
    mt_publish()
    assert value,name


def mt_tick(_dt):
    global mt_phase
    try:
        assert time.monotonic()-mt_started<110, 'Play timeout: '+mt_phase
        world=mt_editor.get_game_world()
        if not world or unreal.GameplayStatics.get_time_seconds(world)<1.2:
            return
        pc=unreal.GameplayStatics.get_player_controller(world,0)
        hero=unreal.GameplayStatics.get_player_character(world,0)
        if not pc or not hero:
            return
        nav=pc.get_component_by_class(unreal.TGClickNavigationComponent)
        cam=pc.get_component_by_class(unreal.TGExplorationCameraComponent)
        origin=hero.get_actor_location()
        if mt_phase=='spawn':
            mt_check('hero_grounded_at_camp', (origin-mt_points['Camp_Start']).length()<165 and hero.character_movement.is_moving_on_ground())
            mt_check('third_person_controller',nav and cam)
            pc.call_method('ToggleExplorationView')
            mt_phase='first_command'
        elif mt_phase=='first_command':
            mt_check('top_down_enabled',cam.capture_view_state().get_editor_property('bTopDown'))
            target=mt_ground(world,mt_points['Encounter_A'])
            mt_check('game_move_command_accepted',nav.try_move_to_location(target)==unreal.TGClickMoveResult.ACCEPTED)
            mt_phase='moving'
        elif mt_phase=='moving' and (origin-mt_points['Encounter_A']).length()<130:
            mt_check('hero_walks_up_to_first_encounter',hero.character_movement.is_moving_on_ground())
            mt_check('valley_outside_navigation',nav.try_move_to_location(unreal.Vector(14000,-2600,-5000))==unreal.TGClickMoveResult.OFF_NAVIGATION)
            target=mt_ground(world,mt_points['Overlook'])
            mt_check('game_move_to_overlook_accepted',nav.try_move_to_location(target)==unreal.TGClickMoveResult.ACCEPTED)
            mt_phase='climbing'
        elif mt_phase=='climbing' and (origin-mt_points['Overlook']).length()<140:
            mt_check('hero_reaches_overlook',hero.character_movement.is_moving_on_ground())
            pc.call_method('ToggleExplorationView')
            mt_check('third_person_restored',not cam.capture_view_state().get_editor_property('bTopDown'))
            mt_checks['passed']=True
            mt_publish()
            unreal.unregister_slate_post_tick_callback(mt_handle)
            mt_levels.editor_request_end_play()
            print('Mountain Traverse Play checks passed')
    except Exception:
        mt_checks['passed']=False
        mt_checks['error']=traceback.format_exc()
        mt_publish()
        unreal.unregister_slate_post_tick_callback(mt_handle)
        mt_levels.editor_request_end_play()


mt_handle=unreal.register_slate_post_tick_callback(mt_tick)
mt_levels.editor_request_begin_play()
print('Mountain Traverse editor checks passed. Starting Play checks.')
