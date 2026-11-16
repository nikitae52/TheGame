"""PIE input-policy checks. Calls the held-state handler; hardware Alt is not injected."""
import unreal,json,time,traceback
from pathlib import Path
_alt_out=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()))/'Developers/Codex/AltCursor'
_alt_levels=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
assert not _alt_levels.is_in_play_in_editor()
_alt_bp=unreal.load_asset('/Game/ThirdPerson/Blueprints/BP_ThirdPersonPlayerController')
_alt_e=next(o.get_name() for o in unreal.ObjectIterator(unreal.Object) if o.get_outer()==_alt_bp.generated_class() and o.get_class().get_name()=='Function' and o.get_name().startswith('InpActEvt_E_'))
_alt={'phase':'start','started':time.monotonic(),'checks':{}}
def _alt_p(o,n):return o.get_editor_property(n)
def _alt_check(name,value):
    _alt['checks'][name]=bool(value);assert value,name
def _alt_phase(name):
    _alt['phase']=name;_alt['since']=time.monotonic()
    (_alt_out/'runtime_progress.json').write_text(json.dumps(_alt,indent=2),encoding='utf-8')
def _alt_released(pc,hud):return not _alt_p(pc,'show_mouse_cursor') and not pc.is_look_input_ignored() and not _alt_p(hud,'bPointerFreed')
def _alt_finish(error=None):
    if error:_alt['error']=error
    _alt['passed']=not error and all(_alt['checks'].values())
    (_alt_out/'runtime.json').write_text(json.dumps(_alt,indent=2),encoding='utf-8')
    unreal.unregister_slate_post_tick_callback(_alt_handle);_alt_levels.editor_request_end_play()
    print('ALT_CURSOR_RUNTIME',_alt['passed'],json.dumps(_alt['checks']))
def _alt_tick(dt):
    try:
        age=time.monotonic()-_alt.get('since',_alt['started'])
        if age>75:raise RuntimeError('Timeout '+_alt['phase'])
        world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
        if not world or unreal.GameplayStatics.get_time_seconds(world)<1:return
        pc=unreal.GameplayStatics.get_player_controller(world,0)
        if not pc:return
        hud=unreal.TGExplorationHUDLibrary.get_presenter(pc)
        journal=unreal.TGQuestJournalLibrary.get_presenter(pc)
        nav=pc.get_component_by_class(unreal.TGClickNavigationComponent)
        phase=_alt['phase']
        if phase=='start':
            _alt_check('third_person_starts_captured',_alt_released(pc,hud))
            hud.set_pointer_held(True)
            _alt_check('held_cursor_visible_and_look_blocked',_alt_p(pc,'show_mouse_cursor') and pc.is_look_input_ignored() and _alt_p(hud,'bPointerFreed'))
            hud.set_pointer_held(True);hud.set_pointer_held(True);hud.set_pointer_held(False)
            _alt_check('repeated_hold_does_not_stack_locks',_alt_released(pc,hud))
            hud.set_pointer_held(True);pc.call_method('ToggleExplorationView')
            _alt_check('topdown_keeps_cursor_and_own_look_lock',_alt_p(pc,'show_mouse_cursor') and pc.is_look_input_ignored() and not _alt_p(hud,'bPointerFreed'))
            hud.set_pointer_held(False)
            _alt_check('alt_release_does_not_hide_topdown_cursor',_alt_p(pc,'show_mouse_cursor') and pc.is_look_input_ignored())
            pc.call_method('ToggleExplorationView');_alt_check('v_back_has_no_extra_lock',_alt_released(pc,hud))
            hud.set_pointer_held(True);journal.call_method('HandleOpenRequested')
            hud.set_pointer_held(False)
            _alt_check('release_during_journal_preserves_modal_cursor',journal.is_journal_open() and _alt_p(pc,'show_mouse_cursor') and pc.is_look_input_ignored() and pc.is_move_input_ignored())
            journal.get_journal().request_close();_alt_phase('journal_closed')
        elif phase=='journal_closed' and age>0.5:
            _alt_check('journal_close_reconciles_released_alt',_alt_released(pc,hud) and not pc.is_move_input_ignored() and not _alt_p(nav,'bUIBlocked'))
            hud.set_pointer_held(True);hud.toggle_spellbook();hud.set_pointer_held(False)
            _alt_check('book_keeps_modal_cursor',hud.get_active_menu() is not None and _alt_p(pc,'show_mouse_cursor') and pc.is_move_input_ignored())
            hud.set_pointer_held(True)
            _alt_check('hold_inside_modal_adds_no_pointer_lock',not _alt_p(hud,'bPointerFreed') and _alt_p(pc,'show_mouse_cursor'))
            hud.close_menu();_alt_phase('book_closed')
        elif phase=='book_closed' and age>0.5:
            _alt_check('book_close_has_no_stale_cursor_or_lock',_alt_released(pc,hud) and not pc.is_move_input_ignored())
            hud.set_pointer_held(True);_alt_phase('poll_release')
        elif phase=='poll_release' and age>0.4:
            _alt_check('poll_clears_pointer_without_release_event',_alt_released(pc,hud))
            pc.call_method('ToggleExplorationView');_alt_phase('nav_ready')
        elif phase=='nav_ready' and age>0.5 and not unreal.NavigationSystemV1.is_navigation_being_built_or_locked(world):
            _alt_check('navigation_still_works',nav.try_move_to_location(unreal.Vector(-1970,-1500,0))==unreal.TGClickMoveResult.ACCEPTED)
            _alt_phase('approach')
        elif phase=='approach' and age>0.5 and not _alt_p(nav,'bHasActiveMove'):
            pc.call_method('ToggleExplorationView');hud.set_pointer_held(True)
            pc.call_method(_alt_e,(unreal.Key(),));hud.set_pointer_held(False)
            _alt_phase('shop')
        elif phase=='shop' and age>0.5:
            _alt_check('shop_release_does_not_hide_cursor',hud.get_shop_presenter() is not None and _alt_p(pc,'show_mouse_cursor') and pc.is_move_input_ignored())
            state=unreal.TGHeroStateLibrary.get_hero_state(world)
            gold=state.get_gold();hud.get_shop_presenter().recruit()
            _alt_check('purchase_still_works',state.get_gold()==gold-40 and state.get_unit_count('Human_Archer')==1)
            hud.close_menu();_alt_phase('shop_closed')
        elif phase=='shop_closed' and age>0.5:
            _alt_check('shop_close_restores_captured_third_person',_alt_released(pc,hud) and not pc.is_move_input_ignored() and not _alt_p(nav,'bUIBlocked'))
            _alt_finish()
    except Exception:_alt_finish(traceback.format_exc())
_alt_handle=unreal.register_slate_post_tick_callback(_alt_tick)
_alt_levels.editor_request_begin_play()
print('Scheduled held/released pointer, V, modal release, no-release-event polling and recruitment checks.')
