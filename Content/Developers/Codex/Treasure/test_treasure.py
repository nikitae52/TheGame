"""PIE: shovel signal / radius / occlusion, atomic gold, one-time loot and hard-travel persistence."""
import unreal,json,time,traceback
from pathlib import Path
_tr_out=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()))/'Developers/Codex/Treasure'
_tr_screens=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()))/'Screenshots/WindowsEditor'
_tr_old={str(p) for p in _tr_screens.glob('*.png')}
_tr_levels=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
assert not _tr_levels.is_in_play_in_editor()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()
_tr_enemy_class=unreal.EditorAssetLibrary.load_blueprint_class('/Game/Prototype/Encounters/BP_WorldEncounter')
_tr={'phase':'start','since':time.monotonic(),'checks':{}}
_tr_temporary={}
def _tr_p(o,n):return o.get_editor_property(n)
def _tr_check(n,v):_tr['checks'][n]=bool(v);assert v,n
def _tr_phase(n,w):_tr.update(phase=n,since=time.monotonic(),game_since=unreal.GameplayStatics.get_time_seconds(w))
def _tr_finish(error=None):
    if error:_tr['error']=error
    _tr['passed']=not error and all(_tr['checks'].values())
    _tr['screenshots']=sorted(str(p) for p in _tr_screens.glob('*.png') if str(p) not in _tr_old)
    (_tr_out/'treasure_runtime.json').write_text(json.dumps(_tr,indent=2),encoding='utf-8')
    _tr_temporary.clear()
    unreal.unregister_slate_post_tick_callback(_tr_handle)
    _tr_levels.editor_request_end_play()
    print('TREASURE_RUNTIME',_tr['passed'],json.dumps(_tr['checks']))
def _tr_move(hero,treasure,dx,z=60):
    p=treasure.get_actor_location();hero.set_actor_location(unreal.Vector(p.x+dx,p.y,p.z+z),False,True)
def _tr_click(button):
    delegate=_tr_p(button,'OnClicked');_tr_check('real_shovel_delegate_bound',delegate.is_bound());delegate.broadcast()
def _tr_close(hud):_tr_p(_tr_p(hud.get_active_menu(),'Btn_Close'),'OnClicked').broadcast()
def _tr_tick(dt):
    try:
        if time.monotonic()-_tr['since']>90:raise RuntimeError('Timeout '+_tr['phase'])
        w=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
        if not w or unreal.GameplayStatics.get_time_seconds(w)<1.5:return
        pc=unreal.GameplayStatics.get_player_controller(w,0);hero=unreal.GameplayStatics.get_player_character(w,0)
        if not pc or not hero:return
        hud=unreal.TGExplorationHUDLibrary.get_presenter(pc)
        if not hud or not hud.get_open_world_hud():return
        cam=pc.get_component_by_class(unreal.TGExplorationCameraComponent)
        nav=pc.get_component_by_class(unreal.TGClickNavigationComponent)
        state=unreal.TGHeroStateLibrary.get_hero_state(w)
        treasures=unreal.GameplayStatics.get_all_actors_of_class(w,unreal.TGBuriedTreasure)
        a=next(t for t in treasures if str(_tr_p(t,'TreasureId'))=='Playground_Treasure_Start')
        b=next(t for t in treasures if str(_tr_p(t,'TreasureId'))=='Playground_Treasure_South')
        shovel=_tr_p(hud.get_open_world_hud(),'Btn_Dig')
        age=unreal.GameplayStatics.get_time_seconds(w)-_tr.get('game_since',0);phase=_tr['phase']
        if phase=='start':
            _tr['initial_gold']=state.get_gold();_tr['first_gold']=_tr_p(a,'GoldAmount');_tr['second_gold']=_tr_p(b,'GoldAmount')
            _tr['first_key']=a.get_treasure_key()
            pc.call_method('ToggleExplorationView')
            for e in unreal.GameplayStatics.get_all_actors_of_class(w,_tr_enemy_class):e.character_movement.disable_movement()
            _tr_move(hero,a,-700);_tr_phase('far',w)
        elif phase=='far' and age>.6:
            _tr_check('far_shovel_disabled',not shovel.get_is_enabled() and not _tr_p(hud,'bTreasureNearby'))
            _tr_check('no_remote_dig',not hud.dig_for_treasure() and state.get_gold()==_tr['initial_gold'])
            _tr_check('hidden_treasure_has_no_signal_or_ground_patch',not _tr_p(a,'Signal').is_visible() and not _tr_p(a,'Excavation').is_visible())
            _tr_move(hero,a,-350);_tr_phase('detect',w)
        elif phase=='detect' and age>.5:
            _tr_check('nearby_treasure_reveals_signal',_tr_p(hud,'bTreasureNearby') and _tr_p(a,'Signal').is_visible())
            _tr_check('discovery_uses_authored_gold_material',_tr_p(a,'Signal').get_material(0)==_tr_p(a,'SignalMaterial') and _tr_p(a,'SignalMaterial') is not None)
            _tr_check('discovery_is_not_dig_range',not shovel.get_is_enabled() and not a.can_be_dug_by(pc))
            _tr_move(hero,a,-90);_tr_phase('within',w)
        elif phase=='within' and age>.5:
            _tr_check('shovel_enabled_in_dig_range',shovel.get_is_enabled() and a.can_be_dug_by(pc))
            unreal.SystemLibrary.execute_console_command(w,'Shot showui',pc)
            # Two actors with the same authored identity must both be rejected.
            old_id=_tr_p(b,'TreasureId')
            b.set_editor_property('TreasureId',_tr_p(a,'TreasureId'))
            _tr_check('duplicate_identity_rejected',not a.is_identity_unique() and not b.is_identity_unique() and not hud.dig_for_treasure())
            b.set_editor_property('TreasureId',old_id);_tr_phase('wall_setup',w)
        elif phase=='wall_setup' and age>.3:
            p=a.get_actor_location()
            wall=next(o for o in unreal.GameplayStatics.get_all_actors_of_class(w,unreal.StaticMeshActor) if o.get_actor_label()=='01_DetourWall')
            mesh=wall.get_component_by_class(unreal.StaticMeshComponent)
            _tr_temporary['wall_transform']=wall.get_actor_transform().copy()
            _tr_temporary['wall_mobility']=mesh.get_editor_property('mobility')
            mesh.set_mobility(unreal.ComponentMobility.MOVABLE)
            wall.set_actor_location(unreal.Vector(p.x-45,p.y,100),False,True)
            wall.set_actor_scale3d(unreal.Vector(.2,2,2));_tr_temporary['wall']=wall
            _tr_phase('wall',w)
        elif phase=='wall' and age>.4:
            _tr_check('wall_blocks_discovery_and_dig',not a.can_be_detected_by(pc) and not shovel.get_is_enabled() and not hud.dig_for_treasure())
            wall=_tr_temporary.pop('wall')
            wall.set_actor_transform(_tr_temporary.pop('wall_transform'),False,True)
            wall.get_component_by_class(unreal.StaticMeshComponent).set_mobility(_tr_temporary.pop('wall_mobility'))
            p=a.get_actor_location();a.set_actor_location(p+unreal.Vector(0,0,300),False,True)
            _tr_check('another_floor_cannot_be_dug',not a.can_be_detected_by(pc) and not a.can_be_dug_by(pc))
            a.set_actor_location(p,False,True)
            _tr_phase('invalid_reward',w)
        elif phase=='invalid_reward' and age>.4:
            old=_tr_p(a,'GoldAmount');a.set_editor_property('GoldAmount',-1)
            _tr_check('invalid_gold_does_not_consume_treasure',not hud.dig_for_treasure() and not a.is_collected() and state.get_gold()==_tr['initial_gold'])
            a.set_editor_property('GoldAmount',old)
            state.try_change_gold(9223372036854775807-state.get_gold())
            _tr_check('overflow_does_not_consume_treasure',not hud.dig_for_treasure() and not a.is_collected() and state.get_gold()==9223372036854775807)
            _tr_phase('overflow_closed',w)
        elif phase=='overflow_closed' and age>.5:
            state.try_change_gold(_tr['initial_gold']-state.get_gold())
            hud.toggle_spellbook();_tr_phase('modal',w)
        elif phase=='modal' and age>.5:
            _tr_check('modal_blocks_dig_and_hides_signal',not shovel.get_is_enabled() and not hud.dig_for_treasure() and not _tr_p(a,'Signal').is_visible())
            hud.close_menu();_tr_phase('ready',w)
        elif phase=='ready' and age>.6:
            _tr_check('closing_modal_restores_shovel',shovel.get_is_enabled())
            p=hero.get_actor_location()
            _tr_check('route_accepted_before_dig',nav.try_move_to_location(p+unreal.Vector(-80,60,0))==unreal.TGClickMoveResult.ACCEPTED)
            _tr_click(shovel)
            result=hud.get_active_menu()
            _tr_check('shovel_opens_result_designer',isinstance(result,unreal.TGTreasureFoundWidget) and _tr_p(result,'GoldReward')==_tr['first_gold'])
            _tr_check('gold_awarded_once',state.get_gold()==_tr['initial_gold']+_tr['first_gold'] and a.is_collected())
            _tr_check('dig_stops_route_and_blocks_world',not _tr_p(nav,'bHasActiveMove') and _tr_p(nav,'bUIBlocked') and not cam.begin_orbit())
            _tr_check('collected_treasure_leaves_ground_patch',_tr_p(a,'Excavation').is_visible() and not _tr_p(a,'Signal').is_visible())
            _tr_click(shovel)
            _tr_check('double_click_has_no_second_reward',state.get_gold()==_tr['initial_gold']+_tr['first_gold'])
            _tr_phase('capture',w)
        elif phase=='capture' and age>.4:
            result=hud.get_active_menu()
            _tr_check('reward_text_matches_awarded_gold',str(_tr['first_gold']) in str(_tr_p(result,'Text_Reward').get_text()))
            unreal.SystemLibrary.execute_console_command(w,'Shot showui',pc);_tr_phase('close_reward',w)
        elif phase=='close_reward' and age>.6:
            _tr_close(hud)
            _tr_check('close_defers_world_input_restore',hud.get_active_menu() is None and _tr_p(nav,'bUIBlocked'))
            _tr_phase('closed',w)
        elif phase=='closed' and age>.5:
            _tr_check('reward_close_restores_input',not _tr_p(nav,'bUIBlocked') and not pc.is_move_input_ignored() and _tr_p(pc,'show_mouse_cursor'))
            _tr_check('collected_point_cannot_be_dug_again',not hud.dig_for_treasure() and not shovel.get_is_enabled())
            _tr_phase('reloaded',w)
            unreal.GameplayStatics.open_level(w,'/Game/Prototype/NavigationTest/Maps/L_NavigationPlayground')
        elif phase=='reloaded':
            _tr_check('gold_survives_hard_travel',state.get_gold()==_tr['initial_gold']+_tr['first_gold'])
            _tr_check('treasure_identity_survives_hard_travel',a.get_treasure_key()==_tr['first_key'] and a.is_collected() and _tr_p(a,'Excavation').is_visible())
            _tr_check('second_treasure_independent',not b.is_collected())
            _tr_move(hero,b,-90);_tr_phase('second',w)
        elif phase=='second' and age>.6:
            # Reload starts in third person: exercise that mode's modal/input restoration too.
            _tr_click(shovel)
            _tr_check('second_reward_uses_its_own_value',state.get_gold()==_tr['initial_gold']+_tr['first_gold']+_tr['second_gold'] and _tr_p(hud.get_active_menu(),'GoldReward')==_tr['second_gold'])
            _tr_phase('second_close',w)
        elif phase=='second_close' and age>.4:
            _tr_close(hud);_tr_phase('new_game',w)
        elif phase=='new_game' and age>.5:
            _tr_check('third_person_input_restored',not _tr_p(nav,'bUIBlocked') and not pc.is_move_input_ignored() and not pc.is_look_input_ignored() and not _tr_p(pc,'show_mouse_cursor'))
            state.reset_to_initial_state();_tr_phase('reset_done',w)
        elif phase=='reset_done' and age>.5:
            _tr_check('new_game_resets_gold_and_treasures',state.get_gold()==_tr['initial_gold'] and not a.is_collected() and not b.is_collected() and not _tr_p(b,'Excavation').is_visible())
            _tr_finish()
    except Exception:_tr_finish(traceback.format_exc())
_tr_handle=unreal.register_slate_post_tick_callback(_tr_tick)
_tr_levels.editor_request_begin_play()
print('Started treasure integration checks')
