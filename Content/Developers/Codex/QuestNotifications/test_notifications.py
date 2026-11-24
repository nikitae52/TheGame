"""PIE: actual quest transitions, non-modal Ukrainian UI, modal/pause/travel retention and FIFO."""
import unreal,time,json,traceback
from pathlib import Path
_qn_out=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()))/'Developers/Codex/QuestNotifications'
_qn_levels=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
assert not _qn_levels.is_in_play_in_editor()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()
_qn_sub=unreal.get_default_object(unreal.load_class(None,'/Script/Engine.SubsystemBlueprintLibrary'))
_qn_enemy=unreal.EditorAssetLibrary.load_blueprint_class('/Game/Prototype/Encounters/BP_WorldEncounter')
_qn={'phase':'start','since':time.monotonic(),'checks':{},'main_index':0}
_qn_kind=unreal.TGQuestNotificationKind
def _qn_check(n,v):_qn['checks'][n]=bool(v);assert v,n
def _qn_system(w,cls):return _qn_sub.call_method('GetGameInstanceSubsystem',(w,cls.static_class()))
def _qn_phase(p):
    _qn.update(phase=p,since=time.monotonic())
    (_qn_out/'runtime_progress.json').write_text(json.dumps(_qn,indent=2),encoding='utf-8')
def _qn_data(widget):return widget.get_editor_property('Data')
def _qn_text(widget,name):return str(widget.get_editor_property(name).get_text())
def _qn_elapsed(p):return p.get_editor_property('VisibleSeconds')
def _qn_finish(error=None):
    if error:_qn['error']=error
    _qn['passed']=not error and all(_qn['checks'].values())
    (_qn_out/'runtime.json').write_text(json.dumps(_qn,indent=2),encoding='utf-8')
    unreal.unregister_slate_post_tick_callback(_qn_handle)
    w=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
    if w:
        unreal.GameplayStatics.set_game_paused(w,False)
        unreal.SystemLibrary.execute_console_command(w,'EnableAllScreenMessages')
    _qn_levels.editor_request_end_play()
    print('QUEST_NOTIFICATION_RUNTIME',json.dumps(_qn))
def _qn_tick(dt):
    try:
        if time.monotonic()-_qn['since']>100:raise RuntimeError('Timeout '+_qn['phase'])
        w=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
        if not w:return
        pc=unreal.GameplayStatics.get_player_controller(w,0)
        if not pc:return
        q=_qn_system(w,unreal.TGQuestSubsystem)
        p=_qn_sub.call_method('GetLocalPlayerSubsystem',(pc,unreal.TGQuestNotificationPresenter.static_class()))
        state=unreal.TGHeroStateLibrary.get_hero_state(w);gi=unreal.GameplayStatics.get_game_instance(w)
        widget=p.get_notification_widget();phase=_qn['phase'];age=time.monotonic()-_qn['since']
        level=unreal.GameplayStatics.get_current_level_name(w,True)
        if level=='L_BattleConstructorTest':
            pc.set_actor_tick_enabled(False)
            battle=_qn_sub.call_method('GetWorldSubsystem',(w,unreal.TGBattleWorldSubsystem.static_class()))
            _qn_check('no_notification_widget_in_battle',widget is None)
            if phase=='foreign_depart':_qn_check('visible_notice_requeued_for_travel',q.get_pending_notification_count()==1)
            if not battle or not battle.is_battle_ready() or unreal.GameplayStatics.get_time_seconds(w)<.8:return
            for unit in battle.get_editor_property('SpawnedSquads').values():
                if unit:unit.set_actor_tick_enabled(False)
            if phase=='foreign_depart':
                _qn_phase('foreign_return');gi.auto_victory()
            elif phase=='main_depart':
                index=_qn['main_index'];_qn_phase('main_return');gi.auto_victory()
                _qn_check('main_'+str(index)+'_queue_only_on_final_victory',q.get_pending_notification_count()==(1 if index==2 else 0))
                _qn_check('completion_not_drawn_before_return',p.get_notification_widget() is None)
            return
        if level!='L_NavigationPlayground' or unreal.GameplayStatics.get_time_seconds(w)<1.2:return
        hero=unreal.GameplayStatics.get_player_character(w,0)
        hud=unreal.TGExplorationHUDLibrary.get_presenter(pc)
        if not hero or not hud or not hud.get_editor_property('bHUDShown'):return
        npc=unreal.GameplayStatics.get_all_actors_of_class(w,unreal.TGQuestVillager)[0]
        nav=pc.get_component_by_class(unreal.TGClickNavigationComponent)
        cam=pc.get_component_by_class(unreal.TGExplorationCameraComponent)
        if phase=='start':
            for enemy in unreal.GameplayStatics.get_all_actors_of_class(w,_qn_enemy):enemy.character_movement.disable_movement()
            unreal.SystemLibrary.execute_console_command(w,'DisableAllScreenMessages',pc)
            _qn['initial_gold']=state.get_gold()
            _qn_check('no_startup_or_acceptance_spam',widget is None and q.get_pending_notification_count()==0)
            _qn_check('journal_title_not_translated',str(q.get_quest_definition('ClearPatrols').title)=='Безопасные дороги')
            hero.set_actor_location(npc.get_actor_location()+unreal.Vector(-125,0,60),False,True);_qn_phase('accept')
        elif phase=='accept' and age>.5:
            _qn_check('side_quest_accepted',q.try_accept_quest('VillagerTreasure',npc))
            hero.set_actor_location(unreal.Vector(-800,-1600,60),False,True);_qn_phase('dig')
        elif phase=='dig' and age>.5:
            _qn_check('real_treasure_collection',hud.dig_for_treasure())
            _qn_check('ready_queued_behind_treasure_modal',q.get_pending_notification_count()==1 and p.get_notification_widget() is None)
            _qn_phase('treasure_modal')
        elif phase=='treasure_modal' and age>.6:
            _qn_check('modal_does_not_consume_pending_notice',q.get_pending_notification_count()==1 and widget is None)
            hud.close_menu();_qn_phase('ready')
        elif phase=='ready' and widget and _qn_elapsed(p)>.4:
            _qn_check('ready_kind',_qn_data(widget).kind==_qn_kind.READY_TO_TURN_IN)
            _qn_check('ready_status_ukrainian',_qn_text(widget,'Text_Status')=='Цілі виконано')
            _qn_check('ready_title_ukrainian',_qn_text(widget,'Text_Title')=='Забутий сховок')
            _qn_check('ready_detail_ukrainian',_qn_text(widget,'Text_Detail')=='Поверніться до замовника по нагороду.')
            _qn_check('ready_does_not_award_quest_gold',state.get_gold()==_qn['initial_gold']+500)
            _qn_check('toast_cannot_hit_test',widget.get_visibility()==unreal.SlateVisibility.HIT_TEST_INVISIBLE)
            _qn_check('toast_does_not_lock_input',not nav.get_editor_property('bUIBlocked') and not pc.is_move_input_ignored())
            unreal.SystemLibrary.execute_console_command(w,'Shot showui',pc);_qn_phase('ready_photo')
        elif phase=='ready_photo' and age>.4:
            unreal.TGQuestJournalLibrary.open_journal(pc);_qn['held_age']=_qn_elapsed(p);_qn_phase('journal_hold')
        elif phase=='journal_hold' and age>.6:
            _qn_check('journal_hides_toast',widget is not None and widget.get_visibility()==unreal.SlateVisibility.COLLAPSED)
            _qn_check('journal_pauses_notice_lifetime',abs(_qn_elapsed(p)-_qn['held_age'])<.01)
            unreal.TGQuestJournalLibrary.close_journal(pc);_qn_phase('journal_closed')
        elif phase=='journal_closed' and age>.4:
            _qn_check('toast_resumes_after_journal',widget is not None and widget.get_visibility()==unreal.SlateVisibility.HIT_TEST_INVISIBLE)
            _qn_check('game_can_pause',unreal.GameplayStatics.set_game_paused(w,True))
            _qn['held_age']=_qn_elapsed(p);_qn_phase('pause_hold')
        elif phase=='pause_hold' and age>.6:
            _qn_check('pause_hides_and_holds_toast',widget is not None and widget.get_visibility()==unreal.SlateVisibility.COLLAPSED and abs(_qn_elapsed(p)-_qn['held_age'])<.01)
            unreal.GameplayStatics.set_game_paused(w,False)
            hero.set_actor_location(npc.get_actor_location()+unreal.Vector(-125,0,60),False,True);_qn_phase('turn_in')
        elif phase=='turn_in' and age>.5:
            _qn_check('real_dialogue_opens',npc.try_keyboard_dialogue(pc))
            _qn_check('real_quest_turn_in',q.try_turn_in_quest('VillagerTreasure',npc))
            _qn_check('repeat_turn_in_has_no_notice',not q.try_turn_in_quest('VillagerTreasure',npc) and q.get_pending_notification_count()==1)
            _qn_phase('turn_in_modal')
        elif phase=='turn_in_modal' and age>.5:
            _qn_check('completed_notice_waits_for_dialogue',widget is None and q.get_pending_notification_count()==1)
            hud.close_menu();_qn_phase('side_completed')
        elif phase=='side_completed' and widget and _qn_elapsed(p)>.4:
            _qn_check('side_completion_kind',_qn_data(widget).kind==_qn_kind.COMPLETED)
            _qn_check('completion_status_ukrainian',_qn_text(widget,'Text_Status')=='Завдання виконано')
            _qn_check('side_reward_displayed',_qn_text(widget,'Text_Detail')=='+200 золота' and state.get_gold()==_qn['initial_gold']+700)
            pc.call_method('ToggleExplorationView')
            result=nav.try_move_to_location(hero.get_actor_location()+unreal.Vector(-200,0,-60))
            _qn_check('movement_accepted_under_toast',result==unreal.TGClickMoveResult.ACCEPTED and nav.get_editor_property('bHasActiveMove'))
            nav.stop_current_action();state.try_add_units('Human_Peasant',1)
            _qn_check('foreign_battle_starts_under_toast',gi.begin_encounter('Navigation_Playground_Encounter_01',hero));_qn_phase('foreign_depart')
        elif phase=='foreign_return' and widget and _qn_elapsed(p)>.3:
            _qn_check('active_notice_returns_after_battle',str(_qn_data(widget).quest_id)=='VillagerTreasure' and q.get_pending_notification_count()==0)
            _qn_check('foreign_battle_not_a_main_target',list(q.get_quest_progress('ClearPatrols').objective_counts)==[0])
            _qn_phase('wait_side_expiry')
        elif phase=='wait_side_expiry' and widget is None:
            _qn_check('notice_expires',q.get_pending_notification_count()==0)
            q.register_quest(q.get_quest_definition('VillagerTreasure'))
            _qn_check('register_completed_quest_does_not_repeat',q.get_pending_notification_count()==0)
            _qn_phase('main_next')
        elif phase=='main_next' and age>.3:
            id='Navigation_Playground_Encounter_'+['02','03','04'][_qn['main_index']]
            _qn_check('main_battle_'+str(_qn['main_index'])+'_starts',gi.begin_encounter(id,hero));_qn_phase('main_depart')
        elif phase=='main_return':
            index=_qn['main_index']
            _qn_check('main_progress_'+str(index),list(q.get_quest_progress('ClearPatrols').objective_counts)==[index+1])
            if index<2:_qn['main_index']+=1;_qn_phase('main_next')
            else:_qn_phase('main_completed')
        elif phase=='main_completed' and widget and _qn_elapsed(p)>.4:
            _qn_check('main_notice_after_world_return',str(_qn_data(widget).quest_id)=='ClearPatrols' and hud.get_editor_property('bHUDShown'))
            _qn_check('main_notice_fully_ukrainian',_qn_text(widget,'Text_Status')=='Завдання виконано' and _qn_text(widget,'Text_Title')=='Безпечні дороги' and _qn_text(widget,'Text_Detail')=='+750 золота')
            _qn_check('notice_does_not_duplicate_actual_gold',state.get_gold()==_qn['initial_gold']+1450)
            q.register_quest(q.get_quest_definition('ClearPatrols'))
            _qn_check('main_notice_not_requeued',q.get_pending_notification_count()==0)
            unreal.SystemLibrary.execute_console_command(w,'Shot showui',pc);_qn_phase('main_photo')
        elif phase=='main_photo' and age>.4:
            _qn_check('npc_still_in_range',npc.is_in_interaction_range(hero))
            _qn_check('dialogue_for_queue_test',hud.open_dialogue(npc))
            offers=list(npc.quest_offers)
            for id,title in [('NoticeQueueA','Друге завдання'),('NoticeQueueB','Третє завдання')]:
                definition=unreal.TGQuestDefinition(outer=gi)
                for name,value in [('QuestId',id),('Title',title),('NotificationTitle',title),('Objectives',q.get_quest_definition('VillagerTreasure').objectives)]:definition.set_editor_property(name,value)
                offers.append(definition);npc.set_editor_property('QuestOffers',offers)
                _qn_check(id+'_registered',q.register_quest(definition))
                _qn_check(id+'_retroactive_accept_and_turn_in',q.try_accept_quest(id,npc) and q.try_turn_in_quest(id,npc))
            _qn_check('ready_messages_coalesced_into_two_completions',q.get_pending_notification_count()==2)
            hud.close_menu()
            _qn_phase('queue_a')
        elif phase=='queue_a' and widget and str(_qn_data(widget).quest_id)=='NoticeQueueA':
            _qn_check('first_queued_completion',_qn_data(widget).kind==_qn_kind.COMPLETED and q.get_pending_notification_count()==1)
            _qn_check('no_zero_gold_claim',_qn_text(widget,'Text_Detail')=='Усі цілі виконано.')
            _qn_phase('queue_b')
        elif phase=='queue_b' and widget and str(_qn_data(widget).quest_id)=='NoticeQueueB':
            _qn_check('second_queued_completion',_qn_data(widget).kind==_qn_kind.COMPLETED and q.get_pending_notification_count()==0)
            state.reset_to_initial_state();_qn_phase('reset')
        elif phase=='reset' and age>.4:
            _qn_check('new_campaign_clears_active_and_pending_notices',widget is None and q.get_pending_notification_count()==0)
            _qn_finish()
    except Exception:_qn_finish(traceback.format_exc())
_qn_handle=unreal.register_slate_post_tick_callback(_qn_tick);_qn_levels.editor_request_begin_play()
print('Started Ukrainian quest notification gameplay checks.')
