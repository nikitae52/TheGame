"""After editor restart: persistent file, incompatible quest, confirmed saves, third-person restore."""
import unreal,time,json,traceback
from pathlib import Path
_sc_out=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()))/'Developers/Codex/SaveLoad'
_sc_levels=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
assert not _sc_levels.is_in_play_in_editor()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()
_sc_expected=json.loads((_sc_out/'expected.json').read_text(encoding='utf-8'))
_sc_sub=unreal.get_default_object(unreal.load_class(None,'/Script/Engine.SubsystemBlueprintLibrary'))
_sc={'phase':'start','since':time.monotonic(),'checks':{}}
def _sc_check(n,v):_sc['checks'][n]=bool(v);assert v,n
def _sc_phase(p):_sc.update(phase=p,since=time.monotonic())
def _sc_click(menu,name):menu.get_editor_property(name).get_editor_property('OnClicked').broadcast()
def _sc_finish(error=None):
    if error:_sc['error']=error
    _sc['passed']=not error and all(_sc['checks'].values())
    (_sc_out/'final_runtime.json').write_text(json.dumps(_sc,indent=2),encoding='utf-8')
    unreal.unregister_slate_post_tick_callback(_sc_handle)
    w=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
    if w:unreal.GameplayStatics.set_game_paused(w,False)
    _sc_levels.editor_request_end_play();print('SAVE_FINAL_RUNTIME',json.dumps(_sc))
def _sc_tick(dt):
    try:
        age=time.monotonic()-_sc['since']
        if age>120:raise RuntimeError('Timeout '+_sc['phase'])
        w=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
        if not w or unreal.GameplayStatics.get_current_level_name(w,True)!='L_NavigationPlayground' or unreal.GameplayStatics.get_time_seconds(w)<1.1:return
        pc=unreal.GameplayStatics.get_player_controller(w,0);hero=unreal.GameplayStatics.get_player_character(w,0)
        hud=unreal.TGExplorationHUDLibrary.get_presenter(pc)
        if not pc or not hero or not hud or not hud.get_editor_property('bHUDShown'):return
        s=unreal.TGHeroStateLibrary.get_hero_state(w)
        q=_sc_sub.call_method('GetGameInstanceSubsystem',(w,unreal.TGQuestSubsystem.static_class()))
        save=_sc_sub.call_method('GetGameInstanceSubsystem',(w,unreal.TGCampaignSaveSubsystem.static_class()))
        p=unreal.TGSaveMenuLibrary.get_presenter(pc);cam=pc.get_component_by_class(unreal.TGExplorationCameraComponent)
        nav=pc.get_component_by_class(unreal.TGClickNavigationComponent);phase=_sc['phase']
        if phase=='start':
            _sc_check('file_readable_after_editor_restart',save.get_slot_info('QA_Completed').loadable)
            _sc_phase('restoring');_sc_check('restart_load_started',save.load_campaign('QA_Completed'))
        elif phase=='restoring' and not save.is_busy():
            _sc_check('restart_hero_and_wound',s.get_gold()==_sc_expected['gold'] and s.get_army()[0].wounded_unit_health==_sc_expected['army'][0]['hp'])
            _sc_check('restart_quest_completed',q.get_quest_status('VillagerTreasure')==unreal.TGQuestStatus.COMPLETED)
            definition=q.get_quest_definition('ClearPatrols');old=definition.get_editor_property('GoldReward')
            try:
                definition.set_editor_property('GoldReward',old+1)
                before=s.get_gold();_sc_check('changed_quest_rules_rejected',not save.get_slot_info('QA_Completed').loadable and not save.load_campaign('QA_Completed') and s.get_gold()==before)
            finally:definition.set_editor_property('GoldReward',old)
            _sc_check('restored_rules_compatible',save.get_slot_info('QA_Completed').loadable)
            unreal.TGQuestJournalLibrary.open_journal(pc);_sc_check('journal_prevents_save_and_load',not save.can_save_campaign() and not save.load_campaign('QA_Completed'))
            unreal.TGQuestJournalLibrary.close_journal(pc)
            pc.call_method('ToggleExplorationView');_sc_phase('third_person')
        elif phase=='third_person' and age>.6:
            _sc_check('third_person_selected',not cam.capture_view_state().get_editor_property('bTopDown'))
            s.try_change_gold(23);_sc['gold']=s.get_gold();_sc_check('final_menu_open',p.open_menu(False))
            menu=p.get_menu();_sc_click(menu,'Btn_Save')
            _sc_check('final_overwrite_confirmation',menu.get_editor_property('ConfirmPanel').get_visibility()==unreal.SlateVisibility.VISIBLE)
            _sc_click(menu,'Btn_Confirm')
            _sc_check('confirmed_save_success',str(menu.get_editor_property('Text_Message').get_text())=='Гру збережено.' and save.get_slot_info('Manual1').loadable)
            _sc['view_arm']=cam.capture_view_state().get_editor_property('ThirdPersonArmLength')
            unreal.SystemLibrary.execute_console_command(w,'DisableAllScreenMessages',pc)
            unreal.SystemLibrary.execute_console_command(w,'Shot showui',pc);_sc_phase('photo')
        elif phase=='photo' and age>.5:
            menu=p.get_menu();_sc_click(menu,'Btn_Load')
            _sc_check('load_confirmation',menu.get_editor_property('ConfirmPanel').get_visibility()==unreal.SlateVisibility.VISIBLE)
            _sc_click(menu,'Btn_Cancel');_sc_check('cancel_load_keeps_paused_menu',p.is_menu_open() and unreal.GameplayStatics.is_game_paused(w) and not save.is_busy())
            _sc_click(menu,'Btn_Load');_sc_phase('confirmed_loading');_sc_click(menu,'Btn_Confirm')
        elif phase=='confirmed_loading' and not save.is_busy():
            view=cam.capture_view_state()
            _sc_check('third_person_restore',not view.get_editor_property('bTopDown') and abs(view.get_editor_property('ThirdPersonArmLength')-_sc['view_arm'])<.01)
            _sc_check('confirmed_load_gold',s.get_gold()==_sc['gold'])
            _sc_check('confirmed_load_unpaused',not unreal.GameplayStatics.is_game_paused(w) and not p.is_menu_open())
            _sc_check('confirmed_load_controls',not nav.get_editor_property('bUIBlocked') and not pc.is_move_input_ignored() and not pc.is_look_input_ignored())
            _sc_check('new_controller_shortcuts',any(c.get_name()=='CampaignSaveInput' for c in pc.get_components_by_class(unreal.InputComponent)))
            _sc_finish()
    except Exception:_sc_finish(traceback.format_exc())
_sc_handle=unreal.register_slate_post_tick_callback(_sc_tick);_sc_levels.editor_request_begin_play()
print('Started final save/load checks after editor restart.')
