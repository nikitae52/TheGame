import unreal,json,time,traceback
from pathlib import Path
out=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()))/'Developers/Codex/EncounterSetup'
level=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
assert not level.is_in_play_in_editor()
_enc_enemy_class=unreal.EditorAssetLibrary.load_blueprint_class('/Game/Prototype/Encounters/BP_WorldEncounter')
_enc_test={'started':time.monotonic(),'samples':[],'moved_target':False}
_enc_test_handle=None
def _enc_test_tick(dt):
    global _enc_test_handle
    try:
        world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
        elapsed=time.monotonic()-_enc_test['started']
        if not world:
            if elapsed>20: raise RuntimeError('PIE world not started')
            return
        hero=unreal.GameplayStatics.get_player_character(world,0)
        enemies=unreal.GameplayStatics.get_all_actors_of_class(world,_enc_enemy_class)
        if not hero or not enemies:
            if elapsed>20: raise RuntimeError('Hero or encounter missing in PIE')
            return
        enemy=enemies[0]
        if 'play_start' not in _enc_test: _enc_test['play_start']=unreal.GameplayStatics.get_time_seconds(world)
        t=unreal.GameplayStatics.get_time_seconds(world)-_enc_test['play_start']
        if not _enc_test['samples'] or t-_enc_test['samples'][-1]['t']>=0.5:
            h=hero.get_actor_location(); e=enemy.get_actor_location(); ai=enemy.get_controller()
            _enc_test['samples'].append({'t':round(t,2),'hero':[h.x,h.y,h.z],'enemy':[e.x,e.y,e.z],'distance':(e-h).length(),'speed':enemy.get_velocity().length(),'controller':ai.get_class().get_name() if ai else None,'move_status':str(ai.get_move_status()) if isinstance(ai,unreal.AIController) else None})
        if t>3.5 and not _enc_test['moved_target']:
            _enc_test['first_arrival_distance']=_enc_test['samples'][-1]['distance']
            hero.set_actor_location(unreal.Vector(-500,-250,110),False,True)
            _enc_test['moved_target']=True
        if t>9:
            _enc_test['final_distance']=_enc_test['samples'][-1]['distance']
            _enc_test['passed']=_enc_test['first_arrival_distance']<230 and _enc_test['final_distance']<230 and any(s['speed']>100 for s in _enc_test['samples'])
            (out/'runtime_test.json').write_text(json.dumps(_enc_test,indent=2),encoding='utf-8')
            unreal.unregister_slate_post_tick_callback(_enc_test_handle)
            level.editor_request_end_play()
            print('Encounter pursuit runtime result:',_enc_test['passed'])
    except Exception:
        _enc_test['error']=traceback.format_exc()
        (out/'runtime_test.json').write_text(json.dumps(_enc_test,indent=2),encoding='utf-8')
        unreal.unregister_slate_post_tick_callback(_enc_test_handle)
        level.editor_request_end_play()
        unreal.log_error(_enc_test['error'])
_enc_test_handle=unreal.register_slate_post_tick_callback(_enc_test_tick)
level.editor_request_begin_play()
print('PIE pursuit test scheduled: initial pursuit, move hero, verify pursuit resumes, stop PIE.')
