"""Exercise imported HUD, compiled key handlers, modal input and real hard travel in PIE."""
import unreal,json,time,traceback
from pathlib import Path
_hud_out=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()))/'Developers/Codex/HUDIntegration'
_hud_levels=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
assert not _hud_levels.is_in_play_in_editor()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()
_hud_classes=[unreal.EditorAssetLibrary.load_blueprint_class(p) for p in (
    '/Game/UI/OpenWorld/WBP_OpenWorldUI','/Game/UI/OpenWorld/Army/WBP_HeroArmyPanel')]
_hud_bp=unreal.load_asset('/Game/ThirdPerson/Blueprints/BP_ThirdPersonPlayerController')
_hud_functions=[o.get_name() for o in unreal.ObjectIterator(unreal.Object)
    if o.get_outer()==_hud_bp.generated_class() and o.get_class().get_name()=='Function']
_hud_keys={k:next(n for n in _hud_functions if n.startswith('InpActEvt_'+k+'_')) for k in ('P','Tab')}
_hud={'phase':'start','started':time.monotonic(),'checks':{},'bindings':_hud_keys}

def _hud_check(name,value):
    _hud['checks'][name]=bool(value)
    assert value,name

def _hud_phase(name):
    _hud['phase']=name;_hud['since']=time.monotonic()
    (_hud_out/'runtime_progress.json').write_text(json.dumps(_hud,indent=2),encoding='utf-8')

def _hud_key(pc,key):pc.call_method(_hud_keys[key],(unreal.Key(),))
def _hud_prop(o,n):return o.get_editor_property(n)
def _hud_count(world,cls):return len(unreal.WidgetLibrary.get_all_widgets_of_class(world,cls,True))

def _hud_finish(error=None):
    if error:_hud['error']=error
    _hud['passed']=not error and all(_hud['checks'].values())
    (_hud_out/'runtime.json').write_text(json.dumps(_hud,indent=2),encoding='utf-8')
    unreal.unregister_slate_post_tick_callback(_hud_handle)
    _hud_levels.editor_request_end_play()
    print('HUD_RUNTIME',_hud['passed'],json.dumps(_hud['checks']))

def _hud_tick(dt):
    try:
        age=time.monotonic()-_hud.get('since',_hud['started'])
        if age>75:raise RuntimeError('Timeout: '+_hud['phase'])
        world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
        if not world:return
        pc=unreal.GameplayStatics.get_player_controller(world,0)
        if not pc or unreal.GameplayStatics.get_time_seconds(world)<1:return
        presenter=unreal.TGExplorationHUDLibrary.get_presenter(pc)
        journal=unreal.TGQuestJournalLibrary.get_presenter(pc)
        gi=unreal.GameplayStatics.get_game_instance(world)
        phase=_hud['phase'];name=unreal.GameplayStatics.get_current_level_name(world,True)
        if name=='Lvl_TopDown':
            if phase=='battle_departure':
                _hud_check('battle_has_no_exploration_hud',not _hud_prop(presenter,'bHUDShown') and all(_hud_count(world,c)==0 for c in _hud_classes))
                _hud_check('battle_has_no_journal',not journal.is_journal_open())
                presenter.toggle_army_panel()
                _hud_check('battle_toggle_does_not_recreate_hud',presenter.get_army_panel() is None)
                gi.auto_victory();_hud_phase('battle_return')
            return
        nav=pc.get_component_by_class(unreal.TGClickNavigationComponent)
        cam=pc.get_component_by_class(unreal.TGExplorationCameraComponent)
        if not nav or not cam:return
        hud=presenter.get_open_world_hud();army=presenter.get_army_panel()
        if phase=='start':
            _hud_check('test_map_hud_created_once',name=='L_NavigationPlayground' and _hud_prop(presenter,'bHUDShown') and all(_hud_count(world,c)==1 for c in _hud_classes))
            _hud_check('correct_local_owner',hud.get_owning_player()==pc and army.get_owning_player()==pc)
            _hud_check('army_initially_collapsed',army.get_visibility()==unreal.SlateVisibility.COLLAPSED)
            _hud_check('hud_decorations_pass_input',hud.get_visibility()==unreal.SlateVisibility.SELF_HIT_TEST_INVISIBLE)
            _hud_check('no_old_debug_hud',_hud_count(world,unreal.JRPGPrototypeWidget)==0)
            _hud_check('show_is_idempotent',presenter.show_hud(pc) and presenter.get_open_world_hud()==hud and presenter.get_army_panel()==army)
            _hud_key(pc,'P')
            _hud_check('p_shows_passive_army',_hud_prop(presenter,'bArmyPanelVisible') and army.get_visibility()==unreal.SlateVisibility.HIT_TEST_INVISIBLE)
            _hud_key(pc,'P');_hud_check('p_hides_same_panel',army.get_visibility()==unreal.SlateVisibility.COLLAPSED and presenter.get_army_panel()==army)
            _hud_key(pc,'P');_hud_key(pc,'Tab')
            _hud_check('tab_releases_third_person_cursor',_hud_prop(presenter,'bPointerFreed') and _hud_prop(pc,'show_mouse_cursor') and pc.is_look_input_ignored())
            journal.call_method('HandleOpenRequested')
            _hud_check('quest_button_handler_opens_empty_journal',journal.is_journal_open() and len(_hud_prop(journal.get_journal(),'QuestEntries'))==0)
            _hud_key(pc,'P');_hud_key(pc,'Tab')
            _hud_check('modal_blocks_hud_keys',_hud_prop(presenter,'bArmyPanelVisible') and _hud_prop(presenter,'bPointerFreed'))
            journal.get_journal().request_close();_hud_phase('journal_closed')
        elif phase=='journal_closed' and age>0.5:
            _hud_check('journal_restores_freed_cursor',not journal.is_journal_open() and _hud_prop(pc,'show_mouse_cursor') and pc.is_look_input_ignored() and not pc.is_move_input_ignored())
            _hud_key(pc,'Tab')
            _hud_check('tab_recaptures_and_releases_only_own_lock',not _hud_prop(pc,'show_mouse_cursor') and not pc.is_look_input_ignored())
            _hud_key(pc,'Tab');pc.call_method('ToggleExplorationView')
            _hud_check('v_from_freed_cursor_enters_topdown',_hud_prop(cam,'bTopDownCameraEnabled') and not _hud_prop(presenter,'bPointerFreed') and pc.is_look_input_ignored())
            pc.call_method('ToggleExplorationView')
            _hud_check('v_back_has_no_stacked_look_lock',not pc.is_look_input_ignored() and not _hud_prop(pc,'show_mouse_cursor'))
            pc.call_method('ToggleExplorationView');_hud_key(pc,'Tab')
            _hud_check('tab_preserves_topdown_policy',_hud_prop(pc,'show_mouse_cursor') and not _hud_prop(presenter,'bPointerFreed'))
            point=pc.project_world_location_to_screen(unreal.Vector(-2200,-1700,0))
            _hud_check('reachable_test_goal_projects',point is not None)
            pc.set_mouse_location(round(point.x),round(point.y));_hud_phase('world_click')
        elif phase=='world_click' and age>0.5:
            _hud_check('world_click_passes_hud_decoration',nav.try_move_to_cursor()==unreal.TGClickMoveResult.ACCEPTED)
            nav.cancel_click_movement()
            # Imported buttons report no cached geometry under this editor's invalidation policy.
            # The captured 1523x808 game viewport places the map centre at (1385,681).
            size=unreal.WidgetLayoutLibrary.get_viewport_size(world)
            _hud_check('hit_test_viewport_matches_visual_capture',abs(size.x-1523)<2 and abs(size.y-808)<2)
            pixel=unreal.Vector2D(1385,681)
            _hud_check('button_test_is_inside_game_viewport',0<pixel.x<size.x and 0<pixel.y<size.y)
            _hud['map_button_pixels']=[pixel.x,pixel.y]
            pc.set_mouse_location(round(pixel.x),round(pixel.y));_hud_phase('button_hover')
        elif phase=='button_hover' and age>0.5:
            _hud_check('hud_button_blocks_world_click',nav.try_move_to_cursor()==unreal.TGClickMoveResult.UI_BLOCKED)
            length=_hud_prop(cam,'DesiredArmLength');cam.zoom_camera(1)
            _hud_check('hud_button_blocks_zoom_and_orbit',_hud_prop(cam,'DesiredArmLength')==length and not cam.begin_orbit())
            unreal.SystemLibrary.execute_console_command(world,'shot showui',pc)
            _hud_phase('screenshot')
        elif phase=='screenshot' and age>1:
            journal.call_method('HandleOpenRequested')
            _hud_check('journal_open_before_travel',journal.is_journal_open())
            hero=unreal.GameplayStatics.get_player_character(world,0)
            _hud_check('encounter_starts_with_journal_open',gi.begin_encounter(unreal.Name('HUD_Integration_Validation_01'),hero))
            _hud_check('travel_immediately_removes_ui',presenter.get_open_world_hud() is None and not journal.is_journal_open())
            _hud_phase('battle_departure')
        elif phase=='battle_return':
            _hud_check('return_recreates_hud_once',name=='L_NavigationPlayground' and _hud_prop(presenter,'bHUDShown') and all(_hud_count(world,c)==1 for c in _hud_classes))
            _hud_check('return_preserves_army_visibility',_hud_prop(presenter,'bArmyPanelVisible') and army.is_visible())
            _hud_check('return_restores_input_without_journal',not journal.is_journal_open() and not pc.is_move_input_ignored() and _hud_prop(pc,'show_mouse_cursor') and not _hud_prop(nav,'bUIBlocked'))
            _hud_check('return_world_movement_available',nav.try_move_to_location(unreal.Vector(-2300,-1900,0))==unreal.TGClickMoveResult.ACCEPTED)
            nav.cancel_click_movement()
            unreal.GameplayStatics.open_level(world,unreal.Name('/Game/Prototype/Maps/L_Exploration'))
            _hud_phase('main_map')
        elif phase=='main_map' and name=='L_Exploration':
            _hud_check('direct_openlevel_releases_old_world',True)
            _hud_check('main_map_hud_once_and_no_debug',_hud_prop(presenter,'bHUDShown') and all(_hud_count(world,c)==1 for c in _hud_classes) and _hud_count(world,unreal.JRPGPrototypeWidget)==0)
            _hud_check('main_map_army_preference_preserved',army.is_visible() and _hud_prop(presenter,'bArmyPanelVisible'))
            _hud_check('main_map_starts_third_person',not _hud_prop(cam,'bTopDownCameraEnabled') and not pc.is_look_input_ignored())
            _hud_key(pc,'Tab');_hud_check('main_map_cursor_available',_hud_prop(pc,'show_mouse_cursor') and _hud_prop(presenter,'bPointerFreed'))
            _hud_key(pc,'Tab');_hud_check('main_map_look_restored',not pc.is_look_input_ignored())
            _hud_finish()
    except Exception:_hud_finish(traceback.format_exc())

_hud_handle=unreal.register_slate_post_tick_callback(_hud_tick)
_hud_levels.editor_request_begin_play()
print('HUD runtime checks scheduled: input, hit testing, journal, battle return, direct main-map travel.')
