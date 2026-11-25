"""PIE: dialogue acceptance, real treasure transaction, five actual battle outcomes and journal."""
import unreal,json,time,traceback
from pathlib import Path
_qt_out=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()))/'Developers/Codex/Quests'
_qt_levels=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
assert not _qt_levels.is_in_play_in_editor()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()
_qt_sub=unreal.get_default_object(unreal.load_class(None,'/Script/Engine.SubsystemBlueprintLibrary'))
_qt_poison=unreal.load_class(None,'/Script/TheGame.TGEffect_Poison')
_qt_enemy=unreal.EditorAssetLibrary.load_blueprint_class('/Game/Prototype/Encounters/BP_WorldEncounter')
_qt_steps=[('01',True,0),('02',False,0),('02',True,1),('04',True,2),('03',True,3)]
_qt={'phase':'start','since':time.monotonic(),'checks':{},'battle_index':0}
S=unreal.TGQuestStatus
def _qt_p(o,n):return o.get_editor_property(n)
def _qt_system(w,cls):return _qt_sub.call_method('GetGameInstanceSubsystem',(w,cls.static_class()))
def _qt_check(n,v):_qt['checks'][n]=bool(v);assert v,n
def _qt_phase(n,w):
    _qt.update(phase=n,since=time.monotonic(),game_since=unreal.GameplayStatics.get_time_seconds(w))
    (_qt_out/'runtime_progress.json').write_text(json.dumps(_qt,indent=2),encoding='utf-8')
def _qt_finish(error=None):
    if error:_qt['error']=error
    _qt['passed']=not error and all(_qt['checks'].values())
    (_qt_out/'runtime.json').write_text(json.dumps(_qt,indent=2),encoding='utf-8')
    unreal.unregister_slate_post_tick_callback(_qt_handle);_qt_levels.editor_request_end_play()
    print('QUEST_RUNTIME',json.dumps(_qt))
def _qt_kill(unit):
    cdo=unreal.get_default_object(_qt_poison);old_min=_qt_p(cdo,'MinDamage');old_max=_qt_p(cdo,'MaxDamage')
    try:
        cdo.set_editor_property('MinDamage',1000000);cdo.set_editor_property('MaxDamage',1000000)
        cdo.call_method('OnApplied',(unit,))
    finally:cdo.set_editor_property('MinDamage',old_min);cdo.set_editor_property('MaxDamage',old_max)
def _qt_tick(dt):
    try:
        if time.monotonic()-_qt['since']>120:raise RuntimeError('Timeout '+_qt['phase'])
        w=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
        if not w:return
        pc=unreal.GameplayStatics.get_player_controller(w,0)
        if not pc:return
        state=unreal.TGHeroStateLibrary.get_hero_state(w);q=_qt_system(w,unreal.TGQuestSubsystem)
        gi=unreal.GameplayStatics.get_game_instance(w)
        name=unreal.GameplayStatics.get_current_level_name(w,True);now=unreal.GameplayStatics.get_time_seconds(w)
        if name=='L_BattleConstructorTest':
            pc.set_actor_tick_enabled(False)
            battle=_qt_sub.call_method('GetWorldSubsystem',(w,unreal.TGBattleWorldSubsystem.static_class()))
            if not battle or not battle.is_battle_ready():return
            units=list(battle.get_editor_property('SpawnedSquads').values())
            for u in units:
                if u:u.set_actor_tick_enabled(False)
            if now<.8 or _qt['phase']!='battle_depart':return
            suffix,victory,_=_qt_steps[_qt['battle_index']]
            _qt_check('battle_'+str(_qt['battle_index'])+'_quest_state_survives_travel',q.get_quest_status('VillagerTreasure')==S.COMPLETED)
            old_gold=state.get_gold();old_progress=list(q.get_quest_progress('ClearPatrols').objective_counts)
            state.reset_to_initial_state()
            _qt_check('battle_'+str(_qt['battle_index'])+'_cannot_reset_while_locked',state.is_army_battle_locked() and state.get_gold()==old_gold and list(q.get_quest_progress('ClearPatrols').objective_counts)==old_progress)
            _qt_phase('battle_return',w)
            for u in units:
                if _qt_p(u,'TeamID')==(1 if victory else 0):_qt_kill(u)
            return
        if name!='L_NavigationPlayground' or now<1.5:return
        hero=unreal.GameplayStatics.get_player_character(w,0)
        if not hero:return
        hud=unreal.TGExplorationHUDLibrary.get_presenter(pc)
        if not hud or not _qt_p(hud,'bHUDShown'):return
        cam=pc.get_component_by_class(unreal.TGExplorationCameraComponent)
        nav=pc.get_component_by_class(unreal.TGClickNavigationComponent)
        npc=unreal.GameplayStatics.get_all_actors_of_class(w,unreal.TGQuestVillager)[0]
        recruiter=unreal.GameplayStatics.get_all_actors_of_class(w,unreal.TGRecruiter)[0]
        phase=_qt['phase'];age=now-_qt.get('game_since',0)
        if phase=='start':
            for enemy in unreal.GameplayStatics.get_all_actors_of_class(w,_qt_enemy):enemy.character_movement.disable_movement()
            _qt['initial_gold']=state.get_gold()
            _qt_check('main_automatically_active',q.get_quest_status('ClearPatrols')==S.ACTIVE)
            _qt_check('main_initial_count_zero',list(q.get_quest_progress('ClearPatrols').objective_counts)==[0])
            _qt_check('side_available_but_absent_from_journal',q.get_quest_status('VillagerTreasure')==S.AVAILABLE and [str(e.quest_id) for e in q.get_journal_entries(False)]==['ClearPatrols'])
            _qt_check('cannot_accept_remotely',not q.try_accept_quest('VillagerTreasure',npc))
            _qt_check('villager_is_not_recruiter',not isinstance(npc,unreal.TGRecruiter) and not hud.open_recruitment(npc))
            hero.set_actor_location(npc.get_actor_location()+unreal.Vector(-125,0,60),False,True)
            _qt_phase('near_villager',w)
        elif phase=='near_villager' and age>.5:
            _qt_check('third_person_dialogue_opens',npc.try_keyboard_dialogue(pc))
            dialogue=hud.get_active_menu()
            _qt_check('offer_is_visible',0 in dialogue.get_visible_choice_indices() and 2 not in dialogue.get_visible_choice_indices())
            _qt_check('offer_node_opens',dialogue.select_choice(0) and str(dialogue.current_node_id)=='Offer')
            _qt_check('dialogue_accepts_quest',dialogue.select_choice(0) and q.get_quest_status('VillagerTreasure')==S.ACTIVE)
            _qt_check('cannot_accept_twice',not q.try_accept_quest('VillagerTreasure',npc))
            _qt_check('cannot_turn_in_before_dig',not q.try_turn_in_quest('VillagerTreasure',npc))
            dialogue.select_choice(0)
            _qt_check('active_dialogue_has_reminder',1 in dialogue.get_visible_choice_indices() and 0 not in dialogue.get_visible_choice_indices())
            hud.close_menu();_qt_phase('dialogue_closed',w)
        elif phase=='dialogue_closed' and age>1.2 and not cam.get_dialogue_camera():
            hero.set_actor_location(unreal.Vector(-2200,-1900,60),False,True);_qt_phase('foreign_treasure',w)
        elif phase=='foreign_treasure' and age>.5:
            _qt_check('foreign_treasure_digs_normally',hud.dig_for_treasure())
            _qt_check('foreign_treasure_does_not_count',list(q.get_quest_progress('VillagerTreasure').objective_counts)==[0])
            hud.close_menu();_qt_phase('foreign_closed',w)
        elif phase=='foreign_closed' and age>.4:
            hero.set_actor_location(unreal.Vector(-800,-1600,60),False,True);_qt_phase('quest_treasure',w)
        elif phase=='quest_treasure' and age>.5:
            _qt_check('quest_treasure_digs_normally',hud.dig_for_treasure())
            _qt_check('target_treasure_makes_ready',q.get_quest_status('VillagerTreasure')==S.READY_TO_TURN_IN and list(q.get_quest_progress('VillagerTreasure').objective_counts)==[1])
            _qt_check('side_reward_waits_for_turn_in',state.get_gold()==_qt['initial_gold']+750)
            _qt_check('wrong_giver_cannot_reward',not q.try_turn_in_quest('VillagerTreasure',recruiter))
            _qt_check('remote_turn_in_rejected',not q.try_turn_in_quest('VillagerTreasure',npc))
            hud.close_menu();_qt_phase('target_closed',w)
        elif phase=='target_closed' and age>.4:
            hero.set_actor_location(npc.get_actor_location()+unreal.Vector(-125,0,60),False,True);_qt_phase('turn_in',w)
        elif phase=='turn_in' and age>.5:
            _qt_check('return_dialogue_opens',npc.try_keyboard_dialogue(pc))
            dialogue=hud.get_active_menu()
            _qt_check('turn_in_answer_is_visible',2 in dialogue.get_visible_choice_indices())
            _qt_check('dialogue_rewards_and_completes',dialogue.select_choice(2) and q.get_quest_status('VillagerTreasure')==S.COMPLETED and state.get_gold()==_qt['initial_gold']+950)
            _qt_check('side_reward_cannot_repeat',not q.try_turn_in_quest('VillagerTreasure',npc))
            hud.close_menu();_qt_phase('before_battles',w)
        elif phase=='before_battles' and age>1.2 and not cam.get_dialogue_camera():
            hero.set_actor_location(unreal.Vector(-2400,-1900,60),False,True);_qt_phase('battle_next',w)
        elif phase=='battle_next' and age>.5:
            if state.get_unit_count('Human_Peasant')==0:state.try_add_units('Human_Peasant',1)
            suffix,victory,count=_qt_steps[_qt['battle_index']]
            id='Navigation_Playground_Encounter_'+suffix
            _qt_check('battle_'+str(_qt['battle_index'])+'_starts',gi.begin_encounter(id,hero))
            _qt_phase('battle_depart',w)
        elif phase=='battle_return':
            suffix,victory,count=_qt_steps[_qt['battle_index']]
            _qt['observed_counts']=list(q.get_quest_progress('ClearPatrols').objective_counts)
            _qt_check('battle_'+str(_qt['battle_index'])+'_exact_progress',_qt['observed_counts']==[count])
            expected=S.COMPLETED if count==3 else S.ACTIVE
            _qt_check('battle_'+str(_qt['battle_index'])+'_correct_status',q.get_quest_status('ClearPatrols')==expected)
            _qt_check('battle_'+str(_qt['battle_index'])+'_correct_gold',state.get_gold()==_qt['initial_gold']+950+(750 if count==3 else 0))
            _qt_check('battle_'+str(_qt['battle_index'])+'_correct_outcome',gi.last_battle_outcome==(unreal.TGCampaignBattleOutcome.VICTORY if victory else unreal.TGCampaignBattleOutcome.DEFEAT))
            gi.auto_victory();q.register_quest(q.get_quest_definition('ClearPatrols'));q.register_quest(q.get_quest_definition('ClearPatrols'))
            _qt_check('battle_'+str(_qt['battle_index'])+'_no_duplicate_progress',list(q.get_quest_progress('ClearPatrols').objective_counts)==[count])
            _qt['battle_index']+=1
            if _qt['battle_index']<len(_qt_steps):_qt_phase('battle_next',w)
            else:
                _qt_check('completed_quests_hidden_by_default',not q.get_journal_entries(False))
                _qt_check('completed_quests_available_for_filter',len(q.get_journal_entries(True))==2)
                _qt_check('reentering_level_does_not_restart_main',q.register_quest(q.get_quest_definition('ClearPatrols')) and q.get_quest_status('ClearPatrols')==S.COMPLETED and state.get_gold()==_qt['initial_gold']+1700)
                journal=unreal.TGQuestJournalLibrary.open_journal(pc)
                _qt_check('real_journal_opens_empty_without_completed',journal is not None and not journal.quest_entries)
                _qt_p(_qt_p(journal,'Check_ShowCompleted'),'OnCheckStateChanged').broadcast(True)
                _qt_check('real_completed_filter_shows_both',len(journal.quest_entries)==2 and all(e.completed for e in journal.quest_entries))
                unreal.SystemLibrary.execute_console_command(w,'DisableAllScreenMessages',pc)
                unreal.SystemLibrary.execute_console_command(w,'Shot showui',pc)
                _qt_phase('finish',w)
        elif phase=='finish' and age>.5:
            unreal.SystemLibrary.execute_console_command(w,'EnableAllScreenMessages',pc)
            _qt_finish()
    except Exception:_qt_finish(traceback.format_exc())
_qt_handle=unreal.register_slate_post_tick_callback(_qt_tick)
_qt_levels.editor_request_begin_play()
print('Started quest gameplay acceptance, treasure, combat outcomes and journal checks.')
