import unreal,time,json,traceback
from pathlib import Path
_ql_levels=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
assert not _ql_levels.is_in_play_in_editor()
_ql={'phase':'start','since':time.monotonic()}
def _ql_phase(p,w):_ql.update(phase=p,age=unreal.GameplayStatics.get_time_seconds(w))
def _ql_finish(error=None):
    if error:_ql['error']=error
    out=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()))/'Developers/Codex/Quests'
    (out/'layout_probe.json').write_text(json.dumps(_ql,indent=2),encoding='utf-8')
    unreal.unregister_slate_post_tick_callback(_ql_handle)
    w=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
    if w:unreal.SystemLibrary.execute_console_command(w,'EnableAllScreenMessages')
    _ql_levels.editor_request_end_play()
def _ql_tick(dt):
    try:
        if time.monotonic()-_ql['since']>90:raise RuntimeError('Layout timeout '+_ql['phase'])
        w=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
        if not w or unreal.GameplayStatics.get_time_seconds(w)<1.5:return
        pc=unreal.GameplayStatics.get_player_controller(w,0);hero=unreal.GameplayStatics.get_player_character(w,0)
        if not pc or not hero:return
        phase=_ql['phase'];age=unreal.GameplayStatics.get_time_seconds(w)-_ql.get('age',0)
        hud=unreal.TGExplorationHUDLibrary.get_presenter(pc)
        cam=pc.get_component_by_class(unreal.TGExplorationCameraComponent)
        if phase=='start':
            unreal.SystemLibrary.execute_console_command(w,'DisableAllScreenMessages',pc)
            unreal.TGQuestJournalLibrary.open_journal(pc);_ql_phase('journal',w)
        elif phase in ['journal','auto_wrap'] and age>1:
            journal=unreal.TGQuestJournalLibrary.get_presenter(pc).get_journal()
            controls={unreal.Object.get_name(x):x for x in unreal.ObjectIterator(unreal.Widget) if x.get_outer() and x.get_outer().get_outer()==journal}
            report={}
            for name in ['Heading_Objectives','Text_Objectives','DetailDividerHeight','Heading_Description','Text_Description','Details_Content']:
                x=controls[name];r={'desired':str(x.get_desired_size())}
                try:
                    g=x.get_cached_geometry();r['position']=str(unreal.SlateLibrary.local_to_absolute(g,unreal.Vector2D()));r['size']=str(unreal.SlateLibrary.get_local_size(g))
                except Exception as e:r['geometry_error']=str(e)
                if isinstance(x,unreal.TextBlock):
                    try:r['simple']=x.get_editor_property('simple_text_mode')
                    except Exception:pass
                report[name]=r
            _ql[phase]=report;unreal.SystemLibrary.execute_console_command(w,'Shot showui',pc);_ql_phase(phase+'_photo',w)
        elif phase=='journal_photo' and age>.4:
            journal=unreal.TGQuestJournalLibrary.get_presenter(pc).get_journal()
            for name in ['Text_Objectives','Text_Description','Text_Reward']:
                x=journal.get_editor_property(name);x.set_editor_property('wrap_text_at',0.0);x.set_auto_wrap_text(True)
            _ql_phase('auto_wrap',w)
        elif phase=='auto_wrap_photo' and age>.4:
            unreal.TGQuestJournalLibrary.close_journal(pc);_ql_phase('npc_setup',w)
        elif phase=='npc_setup' and age>.4:
            npc=unreal.GameplayStatics.get_all_actors_of_class(w,unreal.TGQuestVillager)[0]
            hero.set_actor_location(npc.get_actor_location()+unreal.Vector(-125,0,60),False,True);_ql_phase('npc_ready',w)
        elif phase=='npc_ready' and age>.5:
            npc=unreal.GameplayStatics.get_all_actors_of_class(w,unreal.TGQuestVillager)[0]
            assert npc.try_keyboard_dialogue(pc)
            _ql_phase('npc_focus',w)
        elif phase=='npc_focus' and cam.get_dialogue_camera() and cam.get_editor_property('DialogueCameraProgress')>=.999:
            npc=unreal.GameplayStatics.get_all_actors_of_class(w,unreal.TGQuestVillager)[0]
            _ql['npc_screen_position']=str(unreal.GameplayStatics.project_world_to_screen(pc,npc.get_actor_location()+unreal.Vector(0,0,110),True))
            unreal.SystemLibrary.execute_console_command(w,'Shot showui',pc);_ql_phase('npc_photo',w)
        elif phase=='npc_photo' and age>.5:_ql_finish()
    except Exception:_ql_finish(traceback.format_exc())
_ql_handle=unreal.register_slate_post_tick_callback(_ql_tick);_ql_levels.editor_request_begin_play()
