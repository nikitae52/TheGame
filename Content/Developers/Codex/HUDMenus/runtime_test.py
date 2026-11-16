"""Menu interaction handlers and input/travel lifecycle in real PIE."""
import unreal,time,json,traceback
from pathlib import Path
_menu_out=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()))/'Developers/Codex/HUDMenus'
_menu_levels=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
assert not _menu_levels.is_in_play_in_editor()
_menu_book=unreal.EditorAssetLibrary.load_blueprint_class('/Game/UI/WBP_Spellbook')
_menu_shop=unreal.EditorAssetLibrary.load_blueprint_class('/Game/UI/RecruitmentShop/WBP_RecruitmentShop')
_menu_old=unreal.EditorAssetLibrary.load_blueprint_class('/Game/Prototype/UI/WBP_RecruitmentMenu')
_menu_bp=unreal.load_asset('/Game/ThirdPerson/Blueprints/BP_ThirdPersonPlayerController')
_menu_fns=[o.get_name() for o in unreal.ObjectIterator(unreal.Object) if o.get_outer()==_menu_bp.generated_class() and o.get_class().get_name()=='Function']
_menu_e=next(n for n in _menu_fns if n.startswith('InpActEvt_E_'))
_menu={'phase':'start','started':time.monotonic(),'checks':{}}
def _menu_check(name,value):
    _menu['checks'][name]=bool(value);assert value,name
def _menu_phase(phase):
    _menu['phase']=phase;_menu['since']=time.monotonic()
    (_menu_out/'runtime_progress.json').write_text(json.dumps(_menu,indent=2),encoding='utf-8')
def _menu_prop(o,n):return o.get_editor_property(n)
def _menu_finish(error=None):
    if error:_menu['error']=error
    _menu['passed']=not error and all(_menu['checks'].values())
    (_menu_out/'runtime.json').write_text(json.dumps(_menu,indent=2),encoding='utf-8')
    unreal.unregister_slate_post_tick_callback(_menu_handle);_menu_levels.editor_request_end_play()
    print('MENUS_RUNTIME',_menu['passed'],json.dumps(_menu['checks']))
def _menu_tick(dt):
    try:
        age=time.monotonic()-_menu.get('since',_menu['started'])
        if age>80:raise RuntimeError('Timeout '+_menu['phase'])
        world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
        if not world or unreal.GameplayStatics.get_time_seconds(world)<1:return
        pc=unreal.GameplayStatics.get_player_controller(world,0)
        if not pc:return
        hud=unreal.TGExplorationHUDLibrary.get_presenter(pc);journal=unreal.TGQuestJournalLibrary.get_presenter(pc)
        phase=_menu['phase'];name=unreal.GameplayStatics.get_current_level_name(world,True)
        gi=unreal.GameplayStatics.get_game_instance(world)
        if name=='Lvl_TopDown':
            if phase=='depart':
                _menu_check('travel_closes_menu_and_hud',hud.get_active_menu() is None and not _menu_prop(hud,'bHUDShown'))
                _menu_check('travel_does_not_leave_input_locked',not pc.is_move_input_ignored())
                gi.auto_victory();_menu_phase('return')
            return
        nav=pc.get_component_by_class(unreal.TGClickNavigationComponent)
        cam=pc.get_component_by_class(unreal.TGExplorationCameraComponent)
        hero=unreal.GameplayStatics.get_player_character(world,0)
        if not nav or not hero:return
        if phase=='start':
            pc.call_method(_menu_e,(unreal.Key(),))
            _menu_check('e_away_from_recruiter_does_not_open',hud.get_active_menu() is None)
            hud.toggle_pointer_mode();hud.toggle_spellbook()
            _menu_check('spellbook_opens',isinstance(hud.get_active_menu(),unreal.UserWidget) and hud.get_active_menu().get_class()==_menu_book)
            _menu_check('spellbook_is_owned_by_local_player',hud.get_active_menu().get_owning_player()==pc)
            _menu_check('spellbook_blocks_world',pc.is_move_input_ignored() and _menu_prop(nav,'bUIBlocked'))
            hud.toggle_spellbook();_menu_phase('book_closed')
        elif phase=='book_closed' and age>0.4:
            _menu_check('book_repeat_click_closes',hud.get_active_menu() is None)
            _menu_check('book_close_restores_freed_cursor',_menu_prop(hud,'bPointerFreed') and _menu_prop(pc,'show_mouse_cursor') and pc.is_look_input_ignored() and not pc.is_move_input_ignored() and not _menu_prop(nav,'bUIBlocked'))
            journal.call_method('HandleOpenRequested');_menu_check('scroll_opens',journal.is_journal_open())
            journal.call_method('HandleOpenRequested');_menu_phase('journal_closed')
        elif phase=='journal_closed' and age>0.4:
            _menu_check('scroll_repeat_closes',not journal.is_journal_open() and not pc.is_move_input_ignored())
            hud.toggle_spellbook();journal.call_method('HandleOpenRequested')
            _menu_check('scroll_switches_from_book',hud.get_active_menu() is None and journal.is_journal_open())
            hud.toggle_spellbook();_menu_check('book_switches_from_journal',not journal.is_journal_open() and hud.get_active_menu() is not None)
            # Same host callback used by the imported book/shop close buttons and Escape.
            hosts=unreal.WidgetLibrary.get_all_widgets_of_class(world,unreal.TGExplorationMenuHost,True)
            _menu_check('only_one_modal_host',len(hosts)==1)
            hosts[0].request_close();_menu_phase('host_closed')
        elif phase=='host_closed' and age>0.4:
            _menu_check('host_close_restores_without_stacked_locks',hud.get_active_menu() is None and not pc.is_move_input_ignored())
            hud.toggle_pointer_mode();_menu_check('third_person_look_unlocked',not pc.is_look_input_ignored() and not _menu_prop(pc,'show_mouse_cursor'))
            pc.call_method('ToggleExplorationView')
            nav.try_move_to_location(unreal.Vector(-1970,-1500,0));_menu_phase('approach')
        elif phase=='approach' and age>0.5 and not _menu_prop(nav,'bHasActiveMove'):
            _menu_check('nearby_recruiter_reference',pc.get_editor_property('CurrentRecruiter') is not None)
            pc.call_method(_menu_e,(unreal.Key(),));_menu_phase('shop')
        elif phase=='shop' and age>0.5:
            _menu_check('e_opens_new_shop',hud.get_active_menu() is not None and hud.get_active_menu().get_class()==_menu_shop)
            _menu_check('shop_not_obscured_by_hud',hud.get_open_world_hud().get_visibility()==unreal.SlateVisibility.COLLAPSED)
            _menu_check('old_menu_no_longer_created',not unreal.WidgetLibrary.get_all_widgets_of_class(world,_menu_old,True))
            _menu_check('shop_blocks_navigation_and_camera',nav.try_move_to_location(unreal.Vector(-2300,-1900,0))==unreal.TGClickMoveResult.UI_BLOCKED and not cam.begin_orbit())
            unreal.SystemLibrary.execute_console_command(world,'shot showui',pc)
            _menu_phase('shop_capture')
        elif phase=='shop_capture' and age>0.6:
            unreal.WidgetLibrary.get_all_widgets_of_class(world,unreal.TGExplorationMenuHost,True)[0].request_close()
            _menu_phase('shop_closed')
        elif phase=='shop_closed' and age>0.5:
            _menu_check('shop_close_restores_topdown',hud.get_active_menu() is None and not _menu_prop(nav,'bUIBlocked') and not pc.is_move_input_ignored() and pc.is_look_input_ignored() and _menu_prop(pc,'show_mouse_cursor'))
            _menu_check('shop_close_restores_hud',hud.get_open_world_hud().get_visibility()==unreal.SlateVisibility.SELF_HIT_TEST_INVISIBLE)
            pc.call_method('ToggleExplorationView');_menu_check('no_look_lock_after_shop_and_v',not pc.is_look_input_ignored())
            hud.toggle_pointer_mode();hud.toggle_spellbook();unreal.SystemLibrary.execute_console_command(world,'shot showui',pc);_menu_phase('book_capture')
        elif phase=='book_capture' and age>0.7:
            _menu_check('encounter_with_book_starts',gi.begin_encounter(unreal.Name('HUD_Menus_Validation'),hero))
            _menu_phase('depart')
        elif phase=='return':
            _menu_check('return_hud_without_stale_menu',_menu_prop(hud,'bHUDShown') and hud.get_active_menu() is None and not journal.is_journal_open())
            _menu_check('return_inputs_restored',not pc.is_move_input_ignored() and not pc.is_look_input_ignored() and not _menu_prop(nav,'bUIBlocked'))
            _menu_finish()
    except Exception:_menu_finish(traceback.format_exc())
_menu_handle=unreal.register_slate_post_tick_callback(_menu_tick)
_menu_levels.editor_request_begin_play()
print('Scheduled book/journal/recruiter lifecycle and battle travel checks.')
