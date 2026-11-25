"""PIE: retroactive treasure, reward overflow, NPC RMB menu, path cancellation, reset."""
import unreal,json,time,traceback
from pathlib import Path
_qe_out=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()))/'Developers/Codex/Quests'
_qe_levels=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
assert not _qe_levels.is_in_play_in_editor()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()
_qe_sub=unreal.get_default_object(unreal.load_class(None,'/Script/Engine.SubsystemBlueprintLibrary'))
_qe_enemy=unreal.EditorAssetLibrary.load_blueprint_class('/Game/Prototype/Encounters/BP_WorldEncounter')
_qe={'phase':'start','since':time.monotonic(),'checks':{}}
_qe_s=unreal.TGQuestStatus
def _qe_p(o,n):return o.get_editor_property(n)
def _qe_check(n,v):_qe['checks'][n]=bool(v);assert v,n
def _qe_phase(n,w):_qe.update(phase=n,since=time.monotonic(),game_since=unreal.GameplayStatics.get_time_seconds(w))
def _qe_finish(error=None):
    if error:_qe['error']=error
    _qe['passed']=not error and all(_qe['checks'].values())
    (_qe_out/'edge_cases.json').write_text(json.dumps(_qe,indent=2),encoding='utf-8')
    unreal.unregister_slate_post_tick_callback(_qe_handle);_qe_levels.editor_request_end_play()
    print('QUEST_EDGE_CASES',json.dumps(_qe))
def _qe_click(button):_qe_p(button,'OnClicked').broadcast()
def _qe_tick(dt):
    try:
        if time.monotonic()-_qe['since']>90:raise RuntimeError('Timeout '+_qe['phase'])
        w=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
        if not w or unreal.GameplayStatics.get_time_seconds(w)<1.5:return
        pc=unreal.GameplayStatics.get_player_controller(w,0);hero=unreal.GameplayStatics.get_player_character(w,0)
        if not pc or not hero:return
        q=_qe_sub.call_method('GetGameInstanceSubsystem',(w,unreal.TGQuestSubsystem.static_class()))
        state=unreal.TGHeroStateLibrary.get_hero_state(w);hud=unreal.TGExplorationHUDLibrary.get_presenter(pc)
        cam=pc.get_component_by_class(unreal.TGExplorationCameraComponent);nav=pc.get_component_by_class(unreal.TGClickNavigationComponent)
        npc=unreal.GameplayStatics.get_all_actors_of_class(w,unreal.TGQuestVillager)[0]
        age=unreal.GameplayStatics.get_time_seconds(w)-_qe.get('game_since',0);phase=_qe['phase']
        if phase=='start':
            for enemy in unreal.GameplayStatics.get_all_actors_of_class(w,_qe_enemy):enemy.character_movement.disable_movement()
            _qe_check('unknown_quest_cannot_accept',not q.try_accept_quest('Unknown',npc))
            definition=q.get_quest_definition('ClearPatrols');other=unreal.TGQuestDefinition()
            for name in ['QuestId','Title','Objectives']:other.set_editor_property(name,definition.get_editor_property(name))
            _qe_check('different_asset_with_same_id_rejected',not q.register_quest(other))
            _qe_check('invalid_definition_rejected',not q.register_quest(unreal.TGQuestDefinition()))
            hero.set_actor_location(unreal.Vector(-800,-1600,60),False,True);_qe_phase('early_dig',w)
        elif phase=='early_dig' and age>.5:
            _qe_check('target_can_be_dug_before_acceptance',hud.dig_for_treasure())
            _qe_check('dig_does_not_accept_side_quest',q.get_quest_status('VillagerTreasure')==_qe_s.AVAILABLE)
            hud.close_menu();_qe_phase('early_closed',w)
        elif phase=='early_closed' and age>.4:
            hero.set_actor_location(npc.get_actor_location()+unreal.Vector(-125,0,60),False,True);_qe_phase('early_accept',w)
        elif phase=='early_accept' and age>.5:
            _qe_check('early_treasure_dialogue_opens',npc.try_keyboard_dialogue(pc))
            d=hud.get_active_menu();d.select_choice(0)
            _qe_check('already_dug_target_immediately_ready',d.select_choice(0) and q.get_quest_status('VillagerTreasure')==_qe_s.READY_TO_TURN_IN)
            state.try_change_gold(9223372036854775807-state.get_gold())
            _qe_check('overflow_keeps_quest_ready',not q.try_turn_in_quest('VillagerTreasure',npc) and q.get_quest_status('VillagerTreasure')==_qe_s.READY_TO_TURN_IN and state.get_gold()==9223372036854775807)
            state.try_change_gold(-200)
            _qe_check('reward_can_retry_after_overflow',q.try_turn_in_quest('VillagerTreasure',npc) and state.get_gold()==9223372036854775807 and q.get_quest_status('VillagerTreasure')==_qe_s.COMPLETED)
            _qe_check('overflow_retry_cannot_duplicate_reward',not q.try_turn_in_quest('VillagerTreasure',npc))
            hud.close_menu();_qe_phase('reset_closed',w)
        elif phase=='reset_closed' and age>1.2 and not cam.get_dialogue_camera():
            state.reset_to_initial_state()
            _qe_check('new_campaign_resets_quest_states',q.get_quest_status('ClearPatrols')==_qe_s.ACTIVE and q.get_quest_status('VillagerTreasure')==_qe_s.AVAILABLE)
            _qe_check('new_campaign_resets_treasure',all(not t.is_collected() for t in unreal.GameplayStatics.get_all_actors_of_class(w,unreal.TGBuriedTreasure)))
            pc.call_method('ToggleExplorationView');_qe_phase('topdown_ready',w)
        elif phase=='topdown_ready' and age>.7:
            _qe_check('topdown_rejects_keyboard_dialogue',not npc.try_keyboard_dialogue(pc))
            point=unreal.GameplayStatics.project_world_to_screen(pc,npc.get_actor_location()+unreal.Vector(0,0,100),True)
            size=unreal.WidgetLayoutLibrary.get_viewport_size(pc)
            _qe_check('npc_inside_topdown_view',point is not None and 0<point.x<size.x and 0<point.y<size.y)
            pc.set_mouse_location(round(point.x),round(point.y));_qe_phase('rmb_ready',w)
        elif phase=='rmb_ready' and age>.4:
            if cam.get_editor_property('HoveredNPC')!=npc and age<2:
                point=unreal.GameplayStatics.project_world_to_screen(pc,npc.get_actor_location()+unreal.Vector(0,0,100),True)
                pc.set_mouse_location(round(point.x),round(point.y));return
            _qe_check('ordinary_npc_hovered',cam.get_editor_property('HoveredNPC')==npc)
            cam.begin_right_mouse_action();cam.end_right_mouse_action()
            menu=cam.get_context_menu()
            _qe['menu_debug']={'menu':menu.get_class().get_path_name() if menu else None,'configured_class':str(cam.get_editor_property('DialogueContextMenuClass')),'hovered':str(cam.get_editor_property('HoveredNPC')),'target':str(cam.get_context_target()),'trace':str(pc.get_hit_result_under_cursor_by_channel(unreal.TraceTypeQuery.TRACE_TYPE_QUERY1,False))}
            _qe_check('rmb_opens_own_npc_designer',menu is not None and menu.get_class().get_path_name()=='/Game/Prototype/UI/ContextMenu/WBP_NPCContextMenu.WBP_NPCContextMenu_C')
            _qe_check('rmb_does_not_immediately_talk',hud.get_active_menu() is None)
            _qe_check('npc_menu_has_talk_caption',str(menu.call_method('GetActionText'))=='Поговорить')
            unreal.SystemLibrary.execute_console_command(w,'Shot showui',pc);_qe_phase('menu_photo',w)
        elif phase=='menu_photo' and age>.4:
            _qe_click(cam.get_context_menu().call_method('GetActionButton'));_qe_phase('rmb_talk',w)
        elif phase=='rmb_talk' and age>.5:
            d=hud.get_active_menu()
            _qe_check('npc_menu_talk_opens_dialogue',isinstance(d,unreal.TGDialogueWidget) and d.speaker_actor==npc and cam.get_context_menu() is None)
            _qe_click(d.get_editor_property('Box_Choices').get_child_at(0).get_editor_property('Btn_Choice'))
            _qe_click(d.get_editor_property('Box_Choices').get_child_at(0).get_editor_property('Btn_Choice'))
            _qe_check('real_answer_buttons_accept_quest',q.get_quest_status('VillagerTreasure')==_qe_s.ACTIVE)
            _qe_phase('dialogue_photo',w)
        elif phase=='dialogue_photo' and age>1.2:
            unreal.SystemLibrary.execute_console_command(w,'Shot showui',pc);_qe_phase('dialogue_photo_wait',w)
        elif phase=='dialogue_photo_wait' and age>.4:
            hud.close_menu();_qe_phase('path_setup',w)
        elif phase=='path_setup' and age>1.2 and not cam.get_dialogue_camera():
            hero.set_actor_location(unreal.Vector(-2400,-1900,60),False,True);_qe_phase('path_ready',w)
        elif phase=='path_ready' and age>.7:
            if unreal.NavigationSystemV1.project_point_to_navigation(w,hero.get_actor_location(),None,None,unreal.Vector(50,50,200)) is None:return
            _qe_check('ordinary_npc_approach_queues',nav.try_talk_to_npc(npc) and nav.get_editor_property('PendingDialogueNPC')==npc)
            nav.stop_current_action()
            _qe_check('space_cancels_ordinary_npc_approach',nav.get_editor_property('PendingDialogueNPC') is None and not nav.get_editor_property('bHasActiveMove'))
            _qe_check('ordinary_npc_approach_can_restart',nav.try_talk_to_npc(npc));_qe_phase('walking',w)
        elif phase=='walking' and isinstance(hud.get_active_menu(),unreal.TGDialogueWidget):
            _qe_check('approach_opens_only_inside_zone',npc.is_in_interaction_range(hero) and hud.get_active_menu().speaker_actor==npc)
            _qe_check('approach_finishes_pending_command',nav.get_editor_property('PendingDialogueNPC') is None)
            _qe_finish()
    except Exception:_qe_finish(traceback.format_exc())
_qe_handle=unreal.register_slate_post_tick_callback(_qe_tick);_qe_levels.editor_request_begin_play()
print('Started quest edge cases and ordinary NPC input / approach checks.')
