"""PIE integration: real Talk button, approach/cancel, branching, input and shop handoff."""
import unreal,json,time,traceback
from pathlib import Path
_dg_out=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()))/'Developers/Codex/TopDownInteraction'
_dg_screens=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()))/'Screenshots/WindowsEditor'
_dg_old={str(p) for p in _dg_screens.glob('*.png')}
_dg_levels=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
assert not _dg_levels.is_in_play_in_editor()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()
_dg_enemy_class=unreal.EditorAssetLibrary.load_blueprint_class('/Game/Prototype/Encounters/BP_WorldEncounter')
_dg_controller=unreal.load_asset('/Game/ThirdPerson/Blueprints/BP_ThirdPersonPlayerController')
_dg_e=next(unreal.Object.get_name(o) for o in unreal.ObjectIterator(unreal.Object) if o.get_outer()==_dg_controller.generated_class() and o.get_class().get_name()=='Function' and unreal.Object.get_name(o).startswith('InpActEvt_E_'))
_dg={'phase':'start','since':time.monotonic(),'checks':{}}
def _dg_p(o,n):return o.get_editor_property(n)
def _dg_check(n,value):_dg['checks'][n]=bool(value);assert value,n
def _dg_phase(n,w):_dg.update(phase=n,since=time.monotonic(),game_since=unreal.GameplayStatics.get_time_seconds(w))
def _dg_finish(error=None):
    if error:_dg['error']=error
    _dg['passed']=not error and all(_dg['checks'].values())
    _dg['screenshots']=sorted(str(p) for p in _dg_screens.glob('*.png') if str(p) not in _dg_old)
    (_dg_out/'dialogue_runtime.json').write_text(json.dumps(_dg,indent=2),encoding='utf-8')
    unreal.unregister_slate_post_tick_callback(_dg_handle)
    _dg_levels.editor_request_end_play()
    print('DIALOGUE_RUNTIME',_dg['passed'],json.dumps(_dg['checks']))
def _dg_talk(pc,cam,npc):
    cam.begin_right_mouse_action();cam.end_right_mouse_action()
    menu=cam.get_context_menu()
    if not menu:
        _dg['click_debug']={'topdown':_dg_p(cam,'bTopDownCameraEnabled'),'mouse':str(pc.get_mouse_position()),'npc_projected':str(unreal.GameplayStatics.project_world_to_screen(pc,npc.get_actor_location()+unreal.Vector(0,0,100),True)),'viewport':str(unreal.WidgetLayoutLibrary.get_viewport_size(pc)),'hovered':str(_dg_p(cam,'HoveredRecruiter')),'context':str(cam.get_context_target()),'trace':str(pc.get_hit_result_under_cursor_by_channel(unreal.TraceTypeQuery.TRACE_TYPE_QUERY1,False))}
    assert menu
    delegate=_dg_p(_dg_p(menu,'Btn_Talk'),'OnClicked')
    _dg_check('talk_button_delegate_bound',delegate.is_bound());delegate.broadcast()
def _dg_point_for_talk(pc,npc,next_phase,w):
    _dg['after_talk']=next_phase
    _dg_phase('wait_before_talk',w)
def _dg_click(widget,index):
    row=_dg_p(widget,'Box_Choices').get_child_at(index)
    delegate=_dg_p(_dg_p(row,'Btn_Choice'),'OnClicked')
    _dg_check('answer_button_delegate_bound',delegate.is_bound());delegate.broadcast()
def _dg_input(pc,nav):
    _dg['input_debug']={'ui_blocked':_dg_p(nav,'bUIBlocked'),'move_ignored':pc.is_move_input_ignored(),'look_ignored':pc.is_look_input_ignored()}
    cam=pc.get_component_by_class(unreal.TGExplorationCameraComponent)
    expected_look=_dg['baseline_input']['look_ignored'] if _dg_p(cam,'bTopDownCameraEnabled') else False
    return not _dg_p(nav,'bUIBlocked') and not pc.is_move_input_ignored() and pc.is_look_input_ignored()==expected_look
def _dg_tick(dt):
    try:
        if time.monotonic()-_dg['since']>70:raise RuntimeError('Timeout '+_dg['phase'])
        w=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
        if not w or unreal.GameplayStatics.get_time_seconds(w)<1.5:return
        pc=unreal.GameplayStatics.get_player_controller(w,0);hero=unreal.GameplayStatics.get_player_character(w,0)
        if not pc or not hero:return
        cam=pc.get_component_by_class(unreal.TGExplorationCameraComponent);nav=pc.get_component_by_class(unreal.TGClickNavigationComponent)
        hud=unreal.TGExplorationHUDLibrary.get_presenter(pc)
        npc=unreal.GameplayStatics.get_all_actors_of_class(w,unreal.TGRecruiter)[0]
        widget=hud.get_active_menu();phase=_dg['phase'];age=unreal.GameplayStatics.get_time_seconds(w)-_dg.get('game_since',0)
        if phase=='start':
            pc.call_method('ToggleExplorationView');cam.zoom_camera(-3)
            hero.set_actor_location(unreal.Vector(-2300,-1500,60),False,True)
            enemies=unreal.GameplayStatics.get_all_actors_of_class(w,_dg_enemy_class)
            for enemy in enemies:enemy.character_movement.disable_movement()
            _dg_phase('far',w)
        elif phase=='far' and age>.8:
            _dg['baseline_input']={'move_ignored':pc.is_move_input_ignored(),'look_ignored':pc.is_look_input_ignored()}
            pc.call_method(_dg_e,(unreal.Key(),))
            _dg_check('topdown_e_does_not_open_dialogue',hud.get_active_menu() is None and _dg_p(nav,'PendingRecruiter') is None)
            _dg_check('cannot_open_dialogue_from_distance',not hud.open_dialogue(npc) and widget is None)
            _dg_point_for_talk(pc,npc,'cancel_approach',w)
        elif phase=='wait_before_talk' and cam.get_dialogue_camera() is None:
            point=unreal.GameplayStatics.project_world_to_screen(pc,npc.get_actor_location()+unreal.Vector(0,0,100),True)
            pc.set_mouse_location(round(point.x),round(point.y));_dg_phase('point_for_talk',w)
        elif phase=='point_for_talk' and age>.4:
            # Keep the cursor on the current projection while zoom / view interpolation settles.
            point=unreal.GameplayStatics.project_world_to_screen(pc,npc.get_actor_location()+unreal.Vector(0,0,100),True)
            mouse=pc.get_mouse_position()
            if mouse is None or abs(mouse[0]-point.x)+abs(mouse[1]-point.y)>5 or _dg_p(cam,'HoveredRecruiter')!=npc:
                pc.set_mouse_location(round(point.x),round(point.y))
                return
            _dg_talk(pc,cam,npc)
            _dg_check('talk_dispatch_deferred',cam.get_context_menu() is None and _dg_p(nav,'bUIBlocked') and hud.get_active_menu() is None)
            _dg_phase(_dg['after_talk'],w)
        elif phase=='cancel_approach' and age>.15:
            _dg_check('talk_queues_complete_path',_dg_p(nav,'PendingRecruiter')==npc and _dg_p(nav,'bPendingRecruiterDialogue') and _dg_p(nav,'bHasActiveMove'))
            nav.stop_current_action()
            _dg_check('space_cancels_pending_talk',_dg_p(nav,'PendingRecruiter') is None and not _dg_p(nav,'bPendingRecruiterDialogue') and not _dg_p(nav,'bHasActiveMove'))
            _dg['stopped_location']=[hero.get_actor_location().x,hero.get_actor_location().y]
            _dg_phase('stopped',w)
        elif phase=='stopped' and age>.6:
            p=hero.get_actor_location();old=_dg['stopped_location']
            _dg_check('cancelled_talk_stays_stopped',abs(p.x-old[0])+abs(p.y-old[1])<2 and widget is None)
            _dg_point_for_talk(pc,npc,'approaching',w)
        elif phase=='approaching' and isinstance(widget,unreal.TGDialogueWidget):
            _dg_check('dialogue_opens_only_after_arrival',npc.is_overlapping_actor(hero) and not _dg_p(nav,'bHasActiveMove'))
            _dg_check('dialogue_has_authored_entry',str(_dg_p(widget,'CurrentNodeId'))=='Greeting' and str(_dg_p(_dg_p(widget,'Text_Speaker'),'text'))=='Рекрутер')
            _dg_check('dialogue_has_three_answers',_dg_p(widget,'Box_Choices').get_children_count()==3)
            _dg_check('dialogue_blocks_world_commands',nav.try_move_to_cursor()==unreal.TGClickMoveResult.UI_BLOCKED and not cam.begin_orbit() and pc.is_move_input_ignored() and pc.is_look_input_ignored())
            _dg_check('invalid_answer_has_no_effect',not widget.select_choice(-1) and not widget.select_choice(99) and str(_dg_p(widget,'CurrentNodeId'))=='Greeting')
            _dg_check('talk_does_not_open_shop',hud.get_shop_presenter() is None)
            _dg_phase('capture',w)
        elif phase=='capture' and age>.5:
            unreal.SystemLibrary.execute_console_command(w,'Shot showui',pc);_dg_phase('branch',w)
        elif phase=='branch' and age>.6:
            _dg['gold_before']=unreal.TGHeroStateLibrary.get_hero_state(w).get_gold()
            stale=_dg_p(widget,'Box_Choices').get_child_at(1)
            _dg_click(widget,0)
            _dg_check('answer_changes_node',str(_dg_p(widget,'CurrentNodeId'))=='About' and 'добровольцев' in str(_dg_p(_dg_p(widget,'Text_Line'),'text')))
            _dg_p(_dg_p(stale,'Btn_Choice'),'OnClicked').broadcast()
            _dg_check('old_answer_cannot_act_on_new_node',hud.get_active_menu()==widget and str(_dg_p(widget,'CurrentNodeId'))=='About' and hud.get_shop_presenter() is None)
            _dg_click(widget,0)
            _dg_check('answer_can_return_to_entry',str(_dg_p(widget,'CurrentNodeId'))=='Greeting')
            _dg_click(widget,1)
            _dg_check('dialogue_hire_opens_existing_shop',hud.get_shop_presenter() is not None and hud.get_active_menu()!=widget and _dg_p(nav,'bUIBlocked'))
            _dg_check('conversation_has_no_economy_side_effect',unreal.TGHeroStateLibrary.get_hero_state(w).get_gold()==_dg['gold_before'])
            _dg_phase('shop',w)
        elif phase=='shop' and age>.5:
            hud.close_menu();_dg_phase('shop_closed',w)
        elif phase=='shop_closed' and age>.5:
            _dg_check('shop_handoff_restores_world_input',_dg_input(pc,nav))
            _dg_point_for_talk(pc,npc,'goodbye',w)
        elif phase=='goodbye' and isinstance(widget,unreal.TGDialogueWidget):
            _dg_click(widget,2)
            _dg_check('goodbye_defers_input_restore',hud.get_active_menu() is None and _dg_p(nav,'bUIBlocked'))
            _dg_phase('closed',w)
        elif phase=='closed' and age>.5:
            _dg_check('goodbye_restores_world_input',_dg_input(pc,nav) and not _dg_p(nav,'bHasActiveMove'))
            _dg_point_for_talk(pc,npc,'close_button',w)
        elif phase=='close_button' and isinstance(widget,unreal.TGDialogueWidget):
            _dg_p(_dg_p(widget,'Btn_Close'),'OnClicked').broadcast();_dg_phase('button_closed',w)
        elif phase=='button_closed' and age>.5:
            _dg_check('close_button_restores_world_input',hud.get_active_menu() is None and _dg_input(pc,nav))
            _dg_point_for_talk(pc,npc,'target_lost',w)
        elif phase=='target_lost' and isinstance(widget,unreal.TGDialogueWidget):
            npc.set_actor_location(unreal.Vector(-5000,-5000,0),False,True);_dg_phase('target_gone',w)
        elif phase=='target_gone' and age>.5:
            _dg_check('lost_speaker_closes_dialogue',hud.get_active_menu() is None and _dg_input(pc,nav))
            pc.call_method('ToggleExplorationView')
            hero.set_actor_location(unreal.Vector(-1930,-1500,60),False,True)
            npc.set_actor_location(unreal.Vector(-1800,-1500,0),False,True);_dg_phase('third_person',w)
        elif phase=='third_person' and age>.7:
            _dg_check('third_person_has_nearby_recruiter',_dg_p(pc,'CurrentRecruiter')==npc)
            pc.call_method(_dg_e,(unreal.Key(),))
            _dg_check('third_person_e_opens_same_dialogue',isinstance(hud.get_active_menu(),unreal.TGDialogueWidget) and _dg_p(pc,'show_mouse_cursor') and _dg_p(hud.get_active_menu(),'Dialogue')==_dg_p(npc,'Dialogue'))
            _dg_check('third_person_e_does_not_open_shop',hud.get_shop_presenter() is None)
            _dg_phase('third_close',w)
        elif phase=='third_close' and age>.4:
            _dg_p(_dg_p(widget,'Btn_Close'),'OnClicked').broadcast();_dg_phase('third_restored',w)
        elif phase=='third_restored' and age>.5:
            _dg_check('third_person_cursor_and_input_restored',_dg_input(pc,nav) and not _dg_p(pc,'show_mouse_cursor'))
            hero.set_actor_location(unreal.Vector(-2500,-1500,60),False,True);_dg_phase('far_third',w)
        elif phase=='far_third' and age>.7:
            _dg_check('leaving_zone_clears_recruiter_reference',_dg_p(pc,'CurrentRecruiter') is None)
            pc.call_method(_dg_e,(unreal.Key(),))
            _dg_check('third_person_e_outside_zone_does_nothing',hud.get_active_menu() is None and _dg_input(pc,nav))
            _dg_phase('finished',w)
        elif phase=='finished' and age>.5:
            _dg_check('third_person_cursor_and_input_restored',_dg_input(pc,nav) and not _dg_p(pc,'show_mouse_cursor'))
            _dg_finish()
    except Exception:_dg_finish(traceback.format_exc())
_dg_handle=unreal.register_slate_post_tick_callback(_dg_tick)
_dg_levels.editor_request_begin_play()
print('Started dialogue PIE integration checks')
