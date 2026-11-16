"""Real PIE: existing shop callbacks, exact purchases, rejection invariants and hard travel."""
import unreal,json,time,traceback,re
from pathlib import Path
_shop_out=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()))/'Developers/Codex/Recruitment'
_shop_levels=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
assert not _shop_levels.is_in_play_in_editor()
_shop_bp=unreal.load_asset('/Game/ThirdPerson/Blueprints/BP_ThirdPersonPlayerController')
_shop_e=next(o.get_name() for o in unreal.ObjectIterator(unreal.Object) if o.get_outer()==_shop_bp.generated_class() and o.get_class().get_name()=='Function' and o.get_name().startswith('InpActEvt_E_'))
_shop_npc=unreal.EditorAssetLibrary.load_blueprint_class('/Game/Prototype/NPC/BP_RecruiterNPC')
_shop_result=unreal.TGHeroStateResult
_shop={'phase':'start','started':time.monotonic(),'checks':{}}
def _shop_p(o,n):return o.get_editor_property(n)
def _shop_check(name,value):
    _shop['checks'][name]=bool(value);assert value,name
def _shop_phase(name):
    _shop['phase']=name;_shop['since']=time.monotonic()
    (_shop_out/'runtime_progress.json').write_text(json.dumps(_shop,indent=2),encoding='utf-8')
def _shop_text(o,n):return str(_shop_p(o,n).get_text())
def _shop_int(o,n):return int(re.sub(r'\D','',_shop_text(o,n)))
def _shop_snapshot(state):
    return {'gold':state.get_gold(),'leadership':state.get_leadership(),'army':[
        {'id':str(_shop_p(a,'SquadId')),'unit':str(_shop_p(a,'UnitId')),'count':_shop_p(a,'Count')} for a in state.get_army()]}
def _shop_set_offers(seller,items):
    offers=[]
    for unit,price in items:
        offer=unreal.TGRecruitmentOffer();offer.set_editor_property('UnitId',unit);offer.set_editor_property('UnitPrice',price);offers.append(offer)
    seller.set_editor_property('Offers',offers)
def _shop_default_offers(seller):_shop_set_offers(seller,[('Human_Archer',40),('Human_Guard',60),('Human_Peasant',25)])
def _shop_finish(error=None):
    if error:_shop['error']=error
    _shop['passed']=not error and all(_shop['checks'].values())
    (_shop_out/'runtime.json').write_text(json.dumps(_shop,indent=2),encoding='utf-8')
    unreal.unregister_slate_post_tick_callback(_shop_handle);_shop_levels.editor_request_end_play()
    print('RECRUITMENT_RUNTIME',_shop['passed'],json.dumps(_shop['checks']))
def _shop_tick(dt):
    try:
        age=time.monotonic()-_shop.get('since',_shop['started'])
        if age>90:raise RuntimeError('Timeout '+_shop['phase'])
        world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
        if not world or unreal.GameplayStatics.get_time_seconds(world)<1:return
        pc=unreal.GameplayStatics.get_player_controller(world,0)
        if not pc:return
        state=unreal.TGHeroStateLibrary.get_hero_state(world)
        hud=unreal.TGExplorationHUDLibrary.get_presenter(pc)
        gi=unreal.GameplayStatics.get_game_instance(world)
        name=unreal.GameplayStatics.get_current_level_name(world,True);phase=_shop['phase']
        if name=='Lvl_TopDown':
            if phase=='depart':
                _shop_check('purchased_army_survives_battle_entry',_shop_snapshot(state)==_shop['before_travel'])
                _shop_check('travel_releases_shop',hud.get_shop_presenter() is None and hud.get_active_menu() is None)
                gi.auto_victory();_shop_phase('return')
            return
        nav=pc.get_component_by_class(unreal.TGClickNavigationComponent)
        hero=unreal.GameplayStatics.get_player_character(world,0)
        if not hero or not nav:return
        if phase=='start':
            _shop_check('approved_start_resources',state.get_gold()==2500 and state.get_leadership()==400 and not state.get_army())
            _shop_check('no_purchase_away_from_seller',state.try_recruit(pc,unreal.GameplayStatics.get_all_actors_of_class(world,_shop_npc)[0],'Human_Archer',1)==_shop_result.INVALID_RECRUITER)
            pc.call_method('ToggleExplorationView');_shop_phase('nav_ready')
        elif phase=='nav_ready' and age>1 and not unreal.NavigationSystemV1.is_navigation_being_built_or_locked(world):
            _shop_check('approach_route_accepted',nav.try_move_to_location(unreal.Vector(-1970,-1500,0))==unreal.TGClickMoveResult.ACCEPTED)
            _shop_phase('approach')
        elif phase=='approach' and age>0.5 and not _shop_p(nav,'bHasActiveMove'):
            pc.call_method(_shop_e,(unreal.Key(),));_shop_phase('opened')
        elif phase=='opened' and age>0.6:
            menu=hud.get_active_menu();presenter=hud.get_shop_presenter();seller=pc.get_editor_property('CurrentRecruiter')
            _shop_check('e_opens_bound_shop',menu is not None and presenter is not None and isinstance(seller,unreal.TGRecruiter))
            _shop_check('same_seller_reuses_open_shop',hud.open_recruitment(seller) and hud.get_shop_presenter()==presenter)
            mini=_shop_p(menu,'MiniPortrait_Archer').get_dynamic_material().get_texture_parameter_value('SourceImage')
            _shop_check('authored_mini_portrait_preserved',mini is not None and 'T_Shop_MiniArcher' in mini.get_path_name())
            _shop_check('default_selection_and_max',str(presenter.get_selected_unit_id())=='Human_Archer' and presenter.get_quantity()==1 and presenter.get_max_quantity()==20)
            _shop_check('resource_text_is_real',_shop_int(menu,'Text_Gold')==2500 and _shop_int(menu,'Text_HeroLeadership')==400)
            presenter.call_method('SelectSecond')
            profile=_shop_p(menu,'UnitProfile')
            _shop_check('guard_profile_uses_actual_table',_shop_text(profile,'Text_UnitName')=='Guardian' and _shop_int(profile,'Text_Leadership')==15 and presenter.get_max_quantity()==26)
            _shop_check('names_and_prices_from_offers',_shop_text(menu,'UnitName_Militia')=='Peasant' and _shop_int(menu,'UnitPrice_CityGuard')==60)
            _shop_check('selection_highlight_updates',_shop_p(menu,'Selection_CityGuard').get_visibility()==unreal.SlateVisibility.HIT_TEST_INVISIBLE and _shop_p(menu,'Selection_Archer').get_visibility()==unreal.SlateVisibility.COLLAPSED)
            presenter.call_method('SelectThird');presenter.select_max()
            _shop_check('max_respects_leadership',presenter.get_quantity()==80 and presenter.get_max_quantity()==80)
            presenter.decrease_quantity();_shop_check('minus_changes_quantity',presenter.get_quantity()==79)
            presenter.increase_quantity();presenter.increase_quantity();_shop_check('plus_cannot_exceed_max',presenter.get_quantity()==80)
            presenter.call_method('SelectFirst');presenter.increase_quantity();presenter.increase_quantity();presenter.recruit()
            _shop_check('first_purchase_exact_gold_and_soldiers',state.get_gold()==2380 and state.get_unit_count('Human_Archer')==3 and presenter.get_last_result()==_shop_result.SUCCESS)
            _shop['archer_id']=str(_shop_p(state.get_army()[0],'SquadId'))
            _shop_check('capacity_displays_owned_not_quantity','3 / 20' in _shop_text(profile,'Text_SquadCapacity'))
            presenter.decrease_quantity();presenter.recruit()
            _shop_check('repeat_purchase_merges_without_duplicate',state.get_gold()==2300 and state.get_unit_count('Human_Archer')==5 and len(state.get_army())==1 and str(_shop_p(state.get_army()[0],'SquadId'))==_shop['archer_id'])
            presenter.call_method('SelectSecond')
            for _ in range(9):presenter.increase_quantity()
            presenter.recruit()
            _shop_check('second_type_purchased',state.get_gold()==1700 and state.get_unit_count('Human_Guard')==10)
            _shop_check('leadership_remains_independent',state.get_free_unit_capacity('Human_Archer')==15)
            presenter.call_method('SelectThird');presenter.select_max()
            _shop_check('max_respects_gold',presenter.get_quantity()==68)
            presenter.recruit()
            _shop_check('third_type_and_exact_last_gold',state.get_gold()==0 and state.get_unit_count('Human_Peasant')==68 and len(state.get_army())==3)
            _shop_check('zero_gold_disables_purchase',presenter.get_quantity()==0 and presenter.get_max_quantity()==0 and not _shop_p(menu,'Btn_Recruit').get_is_enabled())
            before=_shop_snapshot(state);presenter.recruit()
            _shop_check('disabled_purchase_changes_nothing',_shop_snapshot(state)==before)
            state.try_change_gold(40);presenter.call_method('SelectFirst');presenter.recruit()
            _shop_check('full_army_allows_reinforcement',state.get_gold()==0 and state.get_unit_count('Human_Archer')==6 and len(state.get_army())==3)
            before=_shop_snapshot(state)
            _shop_set_offers(seller,[('Human_Archer',40),('Human_Guard',60),('Human_Knight',50)])
            presenter.call_method('SelectThird')
            _shop_check('fourth_type_disabled',presenter.get_max_quantity()==0 and not _shop_p(menu,'Btn_Recruit').get_is_enabled())
            _shop_check('fourth_type_transaction_rejected',state.try_recruit(pc,seller,'Human_Knight',1)==_shop_result.ARMY_FULL and _shop_snapshot(state)==before)
            _shop_default_offers(seller)
            state.try_change_gold(100);presenter.call_method('SelectFirst');presenter.select_max()
            _shop_check('stale_price_setup',presenter.get_quantity()==2)
            before=_shop_snapshot(state)
            _shop_set_offers(seller,[('Human_Archer',80),('Human_Guard',60),('Human_Peasant',25)])
            presenter.recruit()
            _shop_check('transaction_rechecks_live_price_atomically',presenter.get_last_result()==_shop_result.INSUFFICIENT_GOLD and _shop_snapshot(state)==before and presenter.get_quantity()==1)
            _shop_default_offers(seller)
            _shop_check('invalid_count_rejected',state.try_recruit(pc,seller,'Human_Archer',0)==_shop_result.INVALID_AMOUNT)
            _shop_check('oversized_count_rejected',state.try_recruit(pc,seller,'Human_Archer',2147483647)==_shop_result.NOT_ENOUGH_LEADERSHIP)
            _shop_check('unlisted_unit_rejected',state.try_recruit(pc,seller,'Human_Knight',1)==_shop_result.NOT_FOR_SALE)
            _shop_set_offers(seller,[('Human_Archer',0),('Human_Guard',60),('Human_Peasant',25)])
            _shop_check('zero_price_rejected',state.try_recruit(pc,seller,'Human_Archer',1)==_shop_result.INVALID_OFFER)
            _shop_set_offers(seller,[('Human_Archer',40),('Human_Archer',60),('Human_Peasant',25)])
            _shop_check('duplicate_offers_rejected',state.try_recruit(pc,seller,'Human_Archer',1)==_shop_result.INVALID_OFFER)
            _shop_set_offers(seller,[('Human_Archer',9223372036854775807),('Human_Guard',60),('Human_Peasant',25)])
            _shop_check('extreme_price_cannot_overflow',state.try_recruit(pc,seller,'Human_Archer',2)==_shop_result.INSUFFICIENT_GOLD)
            _shop_default_offers(seller);seller.set_editor_property('bTradingEnabled',False)
            _shop_check('disabled_seller_rejected',state.try_recruit(pc,seller,'Human_Archer',1)==_shop_result.INVALID_RECRUITER)
            seller.set_editor_property('bTradingEnabled',True)
            _shop_check('all_failed_transactions_preserve_campaign',_shop_snapshot(state)==before)
            presenter.call_method('SelectFirst')
            unreal.SystemLibrary.execute_console_command(world,'shot showui',pc);_shop_phase('shop_capture')
        elif phase=='shop_capture' and age>0.7:
            hud.close_menu();_shop_phase('closed')
        elif phase=='closed' and age>0.5:
            _shop_check('close_restores_input',hud.get_shop_presenter() is None and not nav.get_editor_property('bUIBlocked') and not pc.is_move_input_ignored())
            hud.toggle_army_panel()
            _shop_check('army_hud_displays_purchased_soldiers',[_shop_text(_shop_p(hud.get_army_panel(),'ArmySlot_'+str(i)),'UnitCountText') for i in range(3)]==['6','10','68'])
            _shop_phase('army_capture')
        elif phase=='army_capture' and age>0.7:
            unreal.SystemLibrary.execute_console_command(world,'shot showui',pc)
            _shop_phase('army_capture_written')
        elif phase=='army_capture_written' and age>0.7:
            pc.call_method(_shop_e,(unreal.Key(),));_shop_phase('reopened')
        elif phase=='reopened' and age>0.6:
            presenter=hud.get_shop_presenter()
            _shop_check('reopen_reads_owned_army',presenter is not None and presenter.get_quantity()==1 and presenter.get_max_quantity()==2)
            presenter.recruit()
            _shop_check('reopen_has_no_double_purchase',state.get_gold()==60 and state.get_unit_count('Human_Archer')==7)
            _shop['before_travel']=_shop_snapshot(state)
            _shop_check('encounter_with_open_shop',gi.begin_encounter(unreal.Name('Recruitment_Validation'),hero))
            _shop_phase('depart')
        elif phase=='return':
            _shop_check('purchase_and_ids_survive_return',_shop_snapshot(state)==_shop['before_travel'])
            _shop_check('rebuilt_hud_displays_purchases',[_shop_text(_shop_p(hud.get_army_panel(),'ArmySlot_'+str(i)),'UnitCountText') for i in range(3)]==['7','10','68'])
            unreal.GameplayStatics.open_level(world,unreal.Name('/Game/Prototype/Maps/L_Exploration'));_shop_phase('main')
        elif phase=='main' and name=='L_Exploration':
            _shop_check('direct_travel_keeps_purchases',_shop_snapshot(state)==_shop['before_travel'])
            state.reset_to_initial_state()
            _shop_check('new_campaign_uses_approved_defaults',state.get_gold()==2500 and state.get_leadership()==400 and not state.get_army())
            _shop_finish()
    except Exception:_shop_finish(traceback.format_exc())
_shop_handle=unreal.register_slate_post_tick_callback(_shop_tick)
_shop_levels.editor_request_begin_play()
print('Scheduled selection, +/-/Max, purchases, refusal invariants, reopen and hard travel.')
