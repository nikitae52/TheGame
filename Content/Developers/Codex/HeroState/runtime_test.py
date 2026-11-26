"""Validate campaign invariants, live UI and real level travel in an isolated PIE session."""
import unreal,json,time,traceback,re
from pathlib import Path
_hero_out=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()))/'Developers/Codex/HeroState'
_hero_levels=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
assert not _hero_levels.is_in_play_in_editor()
_hero_bp=unreal.load_asset('/Game/ThirdPerson/Blueprints/BP_ThirdPersonPlayerController')
_hero_e=next(o.get_name() for o in unreal.ObjectIterator(unreal.Object) if o.get_outer()==_hero_bp.generated_class() and o.get_class().get_name()=='Function' and o.get_name().startswith('InpActEvt_E_'))
_hero={'phase':'start','started':time.monotonic(),'checks':{}}
_hero_result=unreal.TGHeroStateResult
def _hero_p(o,n):return o.get_editor_property(n)
def _hero_check(name,value):
    _hero['checks'][name]=bool(value);assert value,name
def _hero_phase(name):
    _hero['phase']=name;_hero['since']=time.monotonic()
    (_hero_out/'runtime_progress.json').write_text(json.dumps(_hero,indent=2),encoding='utf-8')
def _hero_snapshot(state):
    return {'owner':state.get_path_name(),'gold':state.get_gold(),'leadership':state.get_leadership(),'army':[
        {'id':str(_hero_p(s,'SquadId')),'unit':str(_hero_p(s,'UnitId')),'count':_hero_p(s,'Count'),'hp':_hero_p(s,'WoundedUnitHealth')} for s in state.get_army()]}
def _hero_ui_counts(hud):
    return [str(_hero_p(_hero_p(hud.get_army_panel(),'ArmySlot_'+str(i)),'UnitCountText').get_text()) for i in range(3)]
def _hero_money(menu,name):
    return int(re.sub(r'\D','',str(_hero_p(menu,name).get_text())))
def _hero_finish(error=None):
    if error:_hero['error']=error
    _hero['passed']=not error and all(_hero['checks'].values())
    (_hero_out/'runtime.json').write_text(json.dumps(_hero,indent=2),encoding='utf-8')
    unreal.unregister_slate_post_tick_callback(_hero_handle)
    _hero_levels.editor_request_end_play()
    print('HERO_STATE_RUNTIME',_hero['passed'],json.dumps(_hero['checks']))
def _hero_tick(dt):
    try:
        age=time.monotonic()-_hero.get('since',_hero['started'])
        if age>90:raise RuntimeError('Timeout '+_hero['phase'])
        world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
        if not world or unreal.GameplayStatics.get_time_seconds(world)<1:return
        pc=unreal.GameplayStatics.get_player_controller(world,0)
        if not pc:return
        state=unreal.TGHeroStateLibrary.get_hero_state(world)
        hud=unreal.TGExplorationHUDLibrary.get_presenter(pc)
        gi=unreal.GameplayStatics.get_game_instance(world)
        phase=_hero['phase'];name=unreal.GameplayStatics.get_current_level_name(world,True)
        if name=='Lvl_TopDown':
            if phase=='depart':
                _hero_check('campaign_survives_entry_to_battle',_hero_snapshot(state)==_hero['before_travel'])
                _hero_check('battle_does_not_recreate_world_hud',not _hero_p(hud,'bHUDShown'))
                gi.auto_victory();_hero_phase('return')
            return
        nav=pc.get_component_by_class(unreal.TGClickNavigationComponent)
        if not nav:return
        if phase=='start':
            _hero_check('fresh_campaign_uses_current_defaults',state.get_gold()==2500 and state.get_leadership()==400 and len(state.get_army())==1 and state.get_unit_count('Human_Peasant')==1)
            state.try_remove_units('Human_Peasant',1)
            state.try_change_gold(-state.get_gold());state.try_set_leadership(0)
            _hero_check('three_supported_types',state.get_max_army_slots()==3)
            _hero_check('cannot_spend_missing_gold',state.try_change_gold(-1)==_hero_result.INSUFFICIENT_GOLD and state.get_gold()==0)
            _hero_check('gold_int64_boundary',state.try_change_gold(9223372036854775807)==_hero_result.SUCCESS and state.try_change_gold(1)==_hero_result.GOLD_OVERFLOW and state.get_gold()==9223372036854775807)
            _hero_check('minimum_int64_delta_rejected_without_overflow',state.try_change_gold(-9223372036854775808)==_hero_result.INSUFFICIENT_GOLD)
            state.reset_to_initial_state()
            state.try_remove_units('Human_Peasant',1)
            state.try_change_gold(-state.get_gold());state.try_set_leadership(0)
            _hero_check('gold_credit_and_debit',state.try_change_gold(1000)==_hero_result.SUCCESS and state.try_change_gold(-200)==_hero_result.SUCCESS and state.get_gold()==800)
            _hero_check('zero_leadership_blocks_reinforcement',state.try_add_units('Human_Archer',1)==_hero_result.NOT_ENOUGH_LEADERSHIP)
            _hero_check('leadership_set',state.try_set_leadership(401)==_hero_result.SUCCESS)
            _hero_check('capacity_uses_real_table_and_floor',state.get_unit_capacity('Human_Archer')==20 and state.get_unit_capacity('Human_Guard')==26 and state.get_unit_capacity('Human_Peasant')==80)
            _hero_check('unknown_type_rejected',state.try_add_units('Not_A_Unit',1)==_hero_result.UNKNOWN_UNIT)
            _hero_check('nonpositive_count_rejected',state.try_add_units('Human_Archer',0)==_hero_result.INVALID_AMOUNT and state.try_add_units('Human_Archer',-2)==_hero_result.INVALID_AMOUNT)
            _hero_check('first_stack_created',state.try_add_units('Human_Archer',10)==_hero_result.SUCCESS)
            sid=str(_hero_p(state.get_army()[0],'SquadId'))
            _hero_check('stack_gets_persistent_id',sid.startswith('Hero_'))
            _hero_check('same_type_reinforces_existing_stack',state.try_add_units('Human_Archer',5)==_hero_result.SUCCESS and len(state.get_army())==1 and str(_hero_p(state.get_army()[0],'SquadId'))==sid and state.get_unit_count('Human_Archer')==15)
            snapshot=state.get_state();snapshot.set_editor_property('Gold',7)
            armycopy=state.get_army();armycopy[0].set_editor_property('Count',1)
            _hero_check('query_snapshots_cannot_mutate_owner',state.get_gold()==800 and state.get_unit_count('Human_Archer')==15)
            _hero_check('different_types_have_independent_leadership',state.try_add_units('Human_Guard',26)==_hero_result.SUCCESS and state.try_add_units('Human_Peasant',80)==_hero_result.SUCCESS)
            _hero_check('full_army_still_allows_same_type',state.try_add_units('Human_Archer',5)==_hero_result.SUCCESS and len(state.get_army())==3)
            before=_hero_snapshot(state)
            _hero_check('fourth_type_rejected',state.try_add_units('Human_Knight',1)==_hero_result.ARMY_FULL)
            _hero_check('stack_capacity_cannot_be_exceeded',state.try_add_units('Human_Archer',1)==_hero_result.NOT_ENOUGH_LEADERSHIP)
            _hero_check('failed_changes_are_atomic',before==_hero_snapshot(state))
            _hero_check('full_type_reports_zero_free',state.get_free_unit_capacity('Human_Archer')==0 and state.get_free_unit_capacity('Human_Knight')==0)
            _hero_check('negative_leadership_rejected',state.try_set_leadership(-1)==_hero_result.INVALID_LEADERSHIP)
            _hero_check('leadership_reduction_never_deletes_soldiers',state.try_set_leadership(399)==_hero_result.NOT_ENOUGH_LEADERSHIP and before==_hero_snapshot(state))
            _hero_check('cannot_remove_more_than_owned',state.try_remove_units('Human_Peasant',81)==_hero_result.NOT_ENOUGH_UNITS)
            _hero_check('partial_remove_keeps_stack',state.try_remove_units('Human_Peasant',1)==_hero_result.SUCCESS and state.get_unit_count('Human_Peasant')==79)
            _hero_check('last_soldier_frees_slot',state.try_remove_units('Human_Peasant',79)==_hero_result.SUCCESS and len(state.get_army())==2)
            _hero_check('freed_slot_reusable',state.try_add_units('Human_Knight',8)==_hero_result.SUCCESS and len(state.get_army())==3)
            _hero_check('ids_unique_and_archer_preserved',len({str(_hero_p(s,'SquadId')) for s in state.get_army()})==3 and str(_hero_p(state.get_army()[0],'SquadId'))==sid)
            _hero_check('hud_updates_from_state_events',_hero_ui_counts(hud)==['20','26','8'])
            _hero_check('missing_knight_portrait_still_displays_count',_hero_p(_hero_p(hud.get_army_panel(),'ArmySlot_2'),'UnitCountText').get_visibility()!=unreal.SlateVisibility.COLLAPSED)
            hud.toggle_army_panel()
            pc.call_method('ToggleExplorationView')
            _hero_phase('navigation_ready')
        elif phase=='navigation_ready' and age>2 and not unreal.NavigationSystemV1.is_navigation_being_built_or_locked(world):
            unreal.SystemLibrary.execute_console_command(world,'shot showui',pc)
            result=nav.try_move_to_location(unreal.Vector(-1970,-1500,0))
            _hero['route_result']=str(result)
            _hero['navigation_enabled']=_hero_p(nav,'bNavigationEnabled')
            _hero['navigation_blocked']=_hero_p(nav,'bUIBlocked')
            _hero_check('route_to_recruiter',result==unreal.TGClickMoveResult.ACCEPTED)
            _hero_phase('approach')
        elif phase=='approach' and age>0.6 and not _hero_p(nav,'bHasActiveMove'):
            pc.call_method(_hero_e,(unreal.Key(),));_hero_phase('shop')
        elif phase=='shop' and age>0.5:
            menu=hud.get_active_menu();_hero_check('shop_reads_campaign_values',menu is not None and _hero_money(menu,'Text_Gold')==800 and _hero_money(menu,'Text_HeroLeadership')==401)
            state.try_change_gold(200)
            _hero_check('open_shop_refreshes_on_state_change',_hero_money(menu,'Text_Gold')==1000)
            unreal.SystemLibrary.execute_console_command(world,'shot showui',pc)
            hud.close_menu();_hero_phase('shop_closed')
        elif phase=='shop_closed' and age>0.5:
            _hero['before_travel']=_hero_snapshot(state)
            _hero_check('encounter_starts',gi.begin_encounter(unreal.Name('HeroState_Validation'),unreal.GameplayStatics.get_player_character(world,0)))
            _hero_phase('depart')
        elif phase=='return':
            _hero_check('same_campaign_and_ids_after_battle',_hero_snapshot(state)==_hero['before_travel'])
            _hero_check('rebuilt_hud_reads_existing_army',_hero_ui_counts(hud)==['20','26','8'])
            state.try_remove_units('Human_Archer',1);state.try_change_gold(25)
            _hero_check('rebuilt_hud_receives_state_events',_hero_ui_counts(hud)==['19','26','8'])
            _hero['before_main']=_hero_snapshot(state)
            unreal.GameplayStatics.open_level(world,unreal.Name('/Game/Prototype/Maps/L_Exploration'));_hero_phase('main')
        elif phase=='main' and name=='L_Exploration':
            _hero_check('direct_map_travel_keeps_campaign',_hero_snapshot(state)==_hero['before_main'])
            _hero_check('main_map_hud_reads_army',_hero_ui_counts(hud)==['19','26','8'])
            state.reset_to_initial_state()
            _hero_check('explicit_new_game_resets_state_and_ui',state.get_gold()==2500 and state.get_leadership()==400 and len(state.get_army())==1 and state.get_unit_count('Human_Peasant')==1 and _hero_ui_counts(hud)==['1','',''])
            _hero_finish()
    except Exception:_hero_finish(traceback.format_exc())
_hero_handle=unreal.register_slate_post_tick_callback(_hero_tick)
_hero_levels.editor_request_begin_play()
print('Scheduled state invariants, live army/shop UI, battle and direct-map travel checks.')
