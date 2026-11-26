"""Real campaign travel + disk/UI checks. Reserved QA slots and backed-up UI slots only."""
import unreal,time,json,traceback,base64
from pathlib import Path
_sv_out=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()))/'Developers/Codex/SaveLoad'
_sv_dir=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()))/'SaveGames/Campaign'
_sv_levels=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
assert not _sv_levels.is_in_play_in_editor()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()
_sv_ids=['QA_Roundtrip','QA_Backup','QA_Corrupt','QA_Completed','Manual1','Quick']
_sv_baseline={}
for ident in _sv_ids:
    for suffix in ['', '.bak','.tmp']:
        p=_sv_dir/('FG_'+ident+'.sav'+suffix)
        assert not p.is_dir()
        _sv_baseline[p.name]=base64.b64encode(p.read_bytes()).decode() if p.exists() else None
assert not (_sv_out/'slot_baseline.json').exists(),'Previous test backup must be restored first'
(_sv_out/'slot_baseline.json').write_text(json.dumps(_sv_baseline),encoding='utf-8')
_sv_sub=unreal.get_default_object(unreal.load_class(None,'/Script/Engine.SubsystemBlueprintLibrary'))
_sv_enemy=unreal.EditorAssetLibrary.load_blueprint_class('/Game/Prototype/Encounters/BP_WorldEncounter')
_sv={'phase':'start','since':time.monotonic(),'checks':{}}
def _sv_system(w,cls):return _sv_sub.call_method('GetGameInstanceSubsystem',(w,cls.static_class()))
def _sv_check(n,v):
    _sv['checks'][n]=bool(v)
    assert v,n
def _sv_phase(p):
    _sv.update(phase=p,since=time.monotonic())
    (_sv_out/'runtime_progress.json').write_text(json.dumps(_sv,indent=2),encoding='utf-8')
def _sv_click(menu,name):menu.get_editor_property(name).get_editor_property('OnClicked').broadcast()
def _sv_gold(s,n):s.try_change_gold(n-s.get_gold())
def _sv_snapshot(s,q,gi,hero,cam):
    view=cam.capture_view_state()
    return dict(gold=s.get_gold(),leadership=s.get_leadership(),army=[dict(squad=str(a.squad_id),unit=str(a.unit_id),count=a.count,hp=a.wounded_unit_health) for a in s.get_army()],
        main=str(q.get_quest_status('ClearPatrols')),side=str(q.get_quest_status('VillagerTreasure')),
        treasures=sorted(t.get_treasure_key() for t in unreal.GameplayStatics.get_all_actors_of_class(hero,unreal.TGBuriedTreasure) if t.is_collected()),
        defeated=sorted('Navigation_Playground_Encounter_0'+str(i) for i in range(1,5) if gi.is_defeated('Navigation_Playground_Encounter_0'+str(i))),
        location=[hero.get_actor_location().x,hero.get_actor_location().y,hero.get_actor_location().z],topdown=view.get_editor_property('bTopDown'),arm=view.get_editor_property('TopDownArmLength'))
def _sv_finish(error=None):
    if error:_sv['error']=error
    _sv.pop('manual_bytes',None)
    _sv['passed']=not error and all(_sv['checks'].values())
    (_sv_out/'runtime.json').write_text(json.dumps(_sv,indent=2),encoding='utf-8')
    unreal.unregister_slate_post_tick_callback(_sv_handle)
    w=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
    if w:unreal.GameplayStatics.set_game_paused(w,False)
    _sv_levels.editor_request_end_play()
    print('SAVE_RUNTIME',json.dumps(_sv))
def _sv_tick(dt):
    try:
        age=time.monotonic()-_sv['since']
        if age>120:raise RuntimeError('Timeout '+_sv['phase'])
        w=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
        if not w:return
        pc=unreal.GameplayStatics.get_player_controller(w,0)
        if not pc:return
        gi=unreal.GameplayStatics.get_game_instance(w);s=unreal.TGHeroStateLibrary.get_hero_state(w)
        q=_sv_system(w,unreal.TGQuestSubsystem);save=_sv_system(w,unreal.TGCampaignSaveSubsystem)
        p=unreal.TGSaveMenuLibrary.get_presenter(pc)
        phase=_sv['phase'];level=unreal.GameplayStatics.get_current_level_name(w,True)
        if level=='L_BattleConstructorTest':
            pc.set_actor_tick_enabled(False)
            _sv_check('battle_save_blocked',not save.save_campaign('QA_Corrupt'))
            _sv_check('battle_load_blocked',not save.load_campaign('Manual1'))
            b=_sv_sub.call_method('GetWorldSubsystem',(w,unreal.TGBattleWorldSubsystem.static_class()))
            if not b or not b.is_battle_ready() or unreal.GameplayStatics.get_time_seconds(w)<.8:return
            for unit in b.get_editor_property('SpawnedSquads').values():
                if unit:unit.set_actor_tick_enabled(False)
            if phase=='battle':
                ally=next(u for u in b.get_editor_property('SpawnedSquads').values() if u.get_editor_property('TeamID')==0)
                defaults=unreal.get_default_object(unreal.load_class(None,'/Script/TheGame.TGEffect_Poison'))
                lo=defaults.get_editor_property('MinDamage');hi=defaults.get_editor_property('MaxDamage')
                try:
                    defaults.set_editor_property('MinDamage',1);defaults.set_editor_property('MaxDamage',1)
                    defaults.call_method('OnApplied',(ally,))
                finally:defaults.set_editor_property('MinDamage',lo);defaults.set_editor_property('MaxDamage',hi)
                _sv_phase('battle_return');gi.auto_victory()
            return
        if level!='L_NavigationPlayground' or unreal.GameplayStatics.get_time_seconds(w)<1.2:return
        hero=unreal.GameplayStatics.get_player_character(w,0);hud=unreal.TGExplorationHUDLibrary.get_presenter(pc)
        if not hero or not hud or not hud.get_editor_property('bHUDShown'):return
        cam=pc.get_component_by_class(unreal.TGExplorationCameraComponent);nav=pc.get_component_by_class(unreal.TGClickNavigationComponent)
        npc=unreal.GameplayStatics.get_all_actors_of_class(w,unreal.TGQuestVillager)[0]
        for enemy in unreal.GameplayStatics.get_all_actors_of_class(w,_sv_enemy):enemy.character_movement.disable_movement()
        if phase=='start':
            _sv_check('initial_can_save',save.can_save_campaign())
            _sv_check('four_menu_slots',len(save.get_menu_slots())==4)
            _sv_check('unsafe_slot_rejected',not save.save_campaign('../escape'))
            _sv_check('army_fixture',s.try_remove_units('Human_Peasant',1)==unreal.TGHeroStateResult.SUCCESS and
                      s.try_add_units('Human_Guard',2)==unreal.TGHeroStateResult.SUCCESS)
            s.try_set_leadership(200);_sv_gold(s,4123)
            _sv_check('shortcut_component_attached',any(c.get_name()=='CampaignSaveInput' for c in pc.get_components_by_class(unreal.InputComponent)))
            hero.set_actor_location(npc.get_actor_location()+unreal.Vector(-125,0,60),False,True);_sv_phase('accept')
        elif phase=='accept' and age>.5:
            _sv_check('side_accept',q.try_accept_quest('VillagerTreasure',npc))
            hero.set_actor_location(unreal.Vector(-800,-1600,60),False,True);_sv_phase('dig')
        elif phase=='dig' and age>.5:
            _sv_check('collect_target_treasure',hud.dig_for_treasure())
            _sv_check('save_blocked_by_modal',not save.can_save_campaign())
            hud.close_menu();hero.set_actor_location(npc.get_actor_location()+unreal.Vector(-125,0,60),False,True);_sv_phase('turn_in')
        elif phase=='turn_in' and age>.5:
            _sv_check('side_turn_in',q.try_turn_in_quest('VillagerTreasure',npc))
            hero.set_actor_location(unreal.Vector(-2350,-1850,60),False,True);_sv_phase('battle_ready')
        elif phase=='battle_ready' and age>.6:
            _sv_phase('battle');gi.begin_encounter('Navigation_Playground_Encounter_02',hero)
        elif phase=='battle_return':
            hero.set_actor_location(unreal.Vector(-2350,-1850,60),False,True)
            _sv_check('real_battle_wound',s.get_army()[0].wounded_unit_health>0)
            pc.call_method('ToggleExplorationView')
            cam.zoom_camera(-2);pc.set_control_rotation(unreal.Rotator(-60,35,0));_sv_phase('snapshot')
        elif phase=='snapshot' and age>.7:
            _sv_check('battle_victory_fact',gi.is_defeated('Navigation_Playground_Encounter_02'))
            _sv_check('ready_to_save',save.can_save_campaign())
            _sv['expected']=_sv_snapshot(s,q,gi,hero,cam)
            _sv_check('snapshot_disk_write',save.save_campaign('QA_Roundtrip'))
            _sv_check('metadata_loadable',save.get_slot_info('QA_Roundtrip').loadable)
            _sv_check('menu_open',p.open_menu(False));menu=p.get_menu()
            _sv_check('menu_pauses_and_blocks',unreal.GameplayStatics.is_game_paused(w) and nav.get_editor_property('bUIBlocked'))
            _sv_check('ukrainian_title',str(menu.get_editor_property('Text_Title').get_text())=='Збереження та завантаження')
            _sv_click(menu,'Btn_Save')
            if menu.get_editor_property('ConfirmPanel').get_visibility()==unreal.SlateVisibility.VISIBLE:_sv_click(menu,'Btn_Confirm')
            _sv_check('manual_slot_written',save.get_slot_info('Manual1').loadable)
            _sv['manual_bytes']=base64.b64encode((_sv_dir/'FG_Manual1.sav').read_bytes()).decode()
            _sv_gold(s,s.get_gold()+100);_sv_click(menu,'Btn_Save')
            _sv_check('overwrite_requires_confirm',menu.get_editor_property('ConfirmPanel').get_visibility()==unreal.SlateVisibility.VISIBLE)
            menu.select_slot(1);_sv_check('confirmation_locks_selection',menu.get_editor_property('SelectedIndex')==0)
            _sv_click(menu,'Btn_Cancel')
            _sv_check('cancel_preserves_file',base64.b64encode((_sv_dir/'FG_Manual1.sav').read_bytes()).decode()==_sv['manual_bytes'])
            _sv_gold(s,_sv['expected']['gold']);unreal.SystemLibrary.execute_console_command(w,'Shot showui',pc)
            _sv_phase('menu_close')
        elif phase=='menu_close' and age>.4:
            _sv_click(p.get_menu(),'Btn_Close');_sv_phase('restore_input')
        elif phase=='restore_input' and age>.5:
            _sv_check('close_releases_pause_and_input',not unreal.GameplayStatics.is_game_paused(w) and not nav.get_editor_property('bUIBlocked') and not pc.is_move_input_ignored())
            p.quick_save();_sv_check('quicksave_handler_writes',save.get_slot_info('Quick').loadable)
            _sv_check('backup_first_save',save.save_campaign('QA_Backup'));_sv_gold(s,s.get_gold()+17)
            _sv_check('backup_second_save',save.save_campaign('QA_Backup'));_sv_check('backup_file_exists',(_sv_dir/'FG_QA_Backup.sav.bak').is_file())
            path=_sv_dir/'FG_QA_Backup.sav';data=bytearray(path.read_bytes());data[-1]^=1;path.write_bytes(data)
            info=save.get_slot_info('QA_Backup');_sv_check('crc_corruption_falls_back',info.loadable and info.recovered_backup)
            (_sv_dir/'FG_QA_Corrupt.sav').write_bytes(b'broken file')
            before=s.get_gold();_sv_check('corrupt_load_rejected',not save.load_campaign('QA_Corrupt') and s.get_gold()==before)
            primary=(_sv_dir/'FG_QA_Roundtrip.sav').read_bytes();temp=_sv_dir/'FG_QA_Roundtrip.sav.tmp';temp.mkdir()
            _sv_check('failed_write_preserves_save',not save.save_campaign('QA_Roundtrip') and (_sv_dir/'FG_QA_Roundtrip.sav').read_bytes()==primary);temp.rmdir()
            _sv_phase('backup_loading');_sv_check('backup_load_accepted',save.load_campaign('QA_Backup'))
            _sv_check('busy_rejects_second_load',not save.load_campaign('QA_Roundtrip'))
        elif phase=='backup_loading' and not save.is_busy():
            _sv_check('backup_restored_previous_gold',s.get_gold()==_sv['expected']['gold'])
            _sv_gold(s,999);s.try_remove_units('Human_Guard',1);_sv_phase('roundtrip_loading')
            _sv_check('roundtrip_accepted',save.load_campaign('QA_Roundtrip'))
        elif phase=='roundtrip_loading' and not save.is_busy():
            actual=_sv_snapshot(s,q,gi,hero,cam);expected=_sv['expected']
            for key in ['gold','leadership','army','main','side','treasures','defeated','topdown','arm']:_sv_check('roundtrip_'+key,actual[key]==expected[key])
            _sv_check('roundtrip_position',sum((a-b)**2 for a,b in zip(actual['location'],expected['location']))<4)
            _sv_check('defeated_actor_absent',len(unreal.GameplayStatics.get_all_actors_of_class(w,_sv_enemy))==3)
            _sv_check('completed_reward_not_repeated',not q.try_turn_in_quest('VillagerTreasure',npc) and s.get_gold()==expected['gold'])
            _sv_check('load_does_not_replay_notification',q.get_pending_notification_count()==0)
            _sv_check('loaded_controls_unblocked',not pc.is_move_input_ignored() and not nav.get_editor_property('bUIBlocked'))
            _sv_check('completed_campaign_disk',save.save_campaign('QA_Completed'))
            (_sv_out/'expected.json').write_text(json.dumps(expected,indent=2),encoding='utf-8')
            _sv_finish()
    except Exception:_sv_finish(traceback.format_exc())
_sv_handle=unreal.register_slate_post_tick_callback(_sv_tick)
_sv_levels.editor_request_begin_play()
print('Started save/load runtime checks; test slot backup captured.')
