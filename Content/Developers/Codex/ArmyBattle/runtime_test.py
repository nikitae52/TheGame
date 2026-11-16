"""PIE: recruit real squads, deploy them, exercise native damage/death and commit results."""
import unreal,json,time,traceback
from pathlib import Path
_ab_out=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()))/'Developers/Codex/ArmyBattle'
_ab_levels=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
assert not _ab_levels.is_in_play_in_editor()
_ab_default=unreal.load_asset('/Game/BattleConstructor/Scenarios/DA_BattleDemo_Automatic')
_ab_enemy=unreal.EditorAssetLibrary.load_blueprint_class('/Game/Prototype/Encounters/BP_WorldEncounter')
_ab_poison=unreal.load_class(None,'/Script/TheGame.TGEffect_Poison')
_ab_poison_type=type(unreal.get_default_object(_ab_poison))
_ab_subsystems=unreal.get_default_object(unreal.load_class(None,'/Script/Engine.SubsystemBlueprintLibrary'))
_ab_controller=unreal.load_asset('/Game/ThirdPerson/Blueprints/BP_ThirdPersonPlayerController')
_ab_e=next(o.get_name() for o in unreal.ObjectIterator(unreal.Object) if o.get_outer()==_ab_controller.generated_class() and o.get_class().get_name()=='Function' and o.get_name().startswith('InpActEvt_E_'))
_ab={'phase':'start','started':time.monotonic(),'checks':{}}
_ab_result=unreal.TGHeroStateResult
_ab_encounter='Navigation_Playground_Encounter_01'
def _ab_p(o,n):return o.get_editor_property(n)
def _ab_check(name,value):
    _ab['checks'][name]=bool(value);assert value,name
def _ab_phase(name):
    _ab['phase']=name;_ab['since']=time.monotonic()
    (_ab_out/'runtime_progress.json').write_text(json.dumps(_ab,indent=2),encoding='utf-8')
def _ab_snapshot(state):
    return {'gold':state.get_gold(),'leadership':state.get_leadership(),'army':[
        {'id':str(_ab_p(s,'SquadId')),'unit':str(_ab_p(s,'UnitId')),'count':_ab_p(s,'Count'),'hp':_ab_p(s,'WoundedUnitHealth')} for s in state.get_army()]}
def _ab_view(cam):
    v=cam.capture_view_state();r=_ab_p(v,'TopDownRotation')
    return {'top':_ab_p(v,'bTopDown'),'arm':_ab_p(v,'TopDownArmLength'),'yaw':unreal.MathLibrary.normalize_axis(r.yaw),'pitch':unreal.MathLibrary.normalize_axis(r.pitch)}
def _ab_view_same(a,b):return a['top']==b['top'] and all(abs(a[k]-b[k])<0.15 for k in ('arm','yaw','pitch'))
def _ab_damage(unit,amount):
    # Use the existing gameplay poison callback -> ReceiveDamage -> PlayDeath, without a debug damage API.
    # Its callback only reads damage and touches Target; invoke it on the native CDO for this fixture.
    defaults=unreal.get_default_object(_ab_poison)
    old_min=_ab_p(defaults,'MinDamage');old_max=_ab_p(defaults,'MaxDamage')
    try:
        defaults.set_editor_property('MinDamage',amount);defaults.set_editor_property('MaxDamage',amount)
        defaults.call_method('OnApplied',(unit,))
    finally:
        defaults.set_editor_property('MinDamage',old_min);defaults.set_editor_property('MaxDamage',old_max)
def _ab_world(world):return _ab_subsystems.call_method('GetWorldSubsystem',(world,unreal.TGBattleWorldSubsystem.static_class()))
def _ab_finish(error=None):
    if error:_ab['error']=error
    _ab['passed']=not error and all(_ab['checks'].values())
    (_ab_out/'runtime.json').write_text(json.dumps(_ab,indent=2),encoding='utf-8')
    unreal.unregister_slate_post_tick_callback(_ab_handle);_ab_levels.editor_request_end_play()
    print('ARMY_BATTLE_RUNTIME',_ab['passed'],json.dumps(_ab['checks']))
def _ab_apply_ok(result):return result[0] if isinstance(result,tuple) else bool(result)
def _ab_tick(dt):
    global _ab_bad_scenario,_ab_failed_scenario
    try:
        age=time.monotonic()-_ab.get('since',_ab['started'])
        if age>110:raise RuntimeError('Timeout '+_ab['phase'])
        world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
        if not world:return
        pc=unreal.GameplayStatics.get_player_controller(world,0)
        if not pc:return
        now=unreal.GameplayStatics.get_time_seconds(world)
        name=unreal.GameplayStatics.get_current_level_name(world,True);phase=_ab['phase']
        gi=unreal.GameplayStatics.get_game_instance(world)
        state=unreal.TGHeroStateLibrary.get_hero_state(world)
        if name=='L_BattleConstructorTest':
            battle=_ab_world(world)
            pc.set_actor_tick_enabled(False) # isolate deterministic fixture damage from the normal enemy AI tick.
            if battle and battle.is_battle_ready():
                for unit in battle.get_editor_property('SpawnedSquads').values():
                    if unit:unit.set_actor_tick_enabled(False)
            if not battle or not battle.is_battle_ready() or now<0.8:return
            if phase in ('victory_depart','defeat_depart','auto_depart'):
                units=battle.get_editor_property('SpawnedSquads')
                allies={str(key):unit for key,unit in units.items() if _ab_p(unit,'TeamID')==0}
                enemies=[unit for unit in units.values() if _ab_p(unit,'TeamID')==1]
                for unit in units.values():unit.set_actor_tick_enabled(False)
                pc.set_actor_tick_enabled(False)
                if phase=='victory_depart':
                    before=_ab['before_first'];expected={s['id']:s for s in before['army']}
                    _ab['spawned_initial']=[{'id':k,'unit':str(_ab_p(u,'UnitID')),'count':_ab_p(u,'UnitCount'),'max_count':_ab_p(u,'MaxUnitCount'),'hp':_ab_p(u,'Health')} for k,u in allies.items()]
                    _ab_check('constructor_has_only_purchased_allied_ids',set(allies)==set(expected) and len(enemies)==3)
                    deployment={str(_ab_p(_ab_p(e,'Squad'),'SquadId')):_ab_p(_ab_p(e,'Squad'),'Count') for e in battle.get_editor_property('Deployment') if _ab_p(e,'TeamId')==0}
                    _ab_check('deployment_counts_exact_including_one_soldier',deployment=={k:s['count'] for k,s in expected.items()} and all(_ab_p(unit,'MaxUnitCount')==expected[key]['count'] and _ab_p(unit,'UnitCount')<=expected[key]['count'] for key,unit in allies.items()))
                    managed_paths={u.get_path_name() for u in units.values() if u}
                    _ab_check('legacy_demo_units_replaced',all(u.get_path_name() in managed_paths for u in unreal.GameplayStatics.get_all_actors_of_class(world,unreal.TGUnit)))
                    _ab_check('campaign_locked_during_battle',state.is_army_battle_locked())
                    _ab_check('all_campaign_mutations_blocked',state.try_change_gold(10)==_ab_result.GAMEPLAY_BLOCKED and state.try_set_leadership(999)==_ab_result.GAMEPLAY_BLOCKED and state.try_add_units('Human_Archer',1)==_ab_result.GAMEPLAY_BLOCKED and state.try_remove_units('Human_Guard',1)==_ab_result.GAMEPLAY_BLOCKED)
                    state.reset_to_initial_state();_ab_check('new_game_cannot_reset_active_battle',_ab_snapshot(state)==before)
                    results=list(battle.capture_results());friendly=[r for r in results if _ab_p(r,'TeamId')==0]
                    _ab_check('wrong_battle_result_rejected',not _ab_apply_ok(state.apply_battle_results('WrongEncounter',results)))
                    _ab_check('missing_squad_result_rejected',not _ab_apply_ok(state.apply_battle_results('Army_PartialVictory',friendly[:-1])))
                    _ab_check('duplicate_squad_result_rejected',not _ab_apply_ok(state.apply_battle_results('Army_PartialVictory',friendly+[friendly[0]])))
                    friendly[0].set_editor_property('SurvivingCount',999)
                    _ab_check('resurrection_result_rejected',not _ab_apply_ok(state.apply_battle_results('Army_PartialVictory',friendly)))
                    _ab_check('invalid_results_keep_army_and_lock',_ab_snapshot(state)==before and state.is_army_battle_locked())
                    archer=next(u for u in allies.values() if str(_ab_p(u,'UnitID'))=='Human_Archer')
                    peasant=next(u for u in allies.values() if str(_ab_p(u,'UnitID'))=='Human_Peasant')
                    total=(_ab_p(archer,'UnitCount')-1)*_ab_p(archer,'MaxHealth')+_ab_p(archer,'Health')
                    _ab_check('archer_alive_for_controlled_damage',total>31)
                    _ab_damage(archer,total-31)
                    _ab_check('real_damage_changes_count_and_wounded_health',_ab_p(archer,'UnitCount')==3 and _ab_p(archer,'Health')==7)
                    if _ab_p(peasant,'Health')>0:_ab_damage(peasant,1000000)
                    _ab_check('campaign_not_partially_committed_before_end',_ab_snapshot(state)==before)
                    for enemy in enemies:_ab_damage(enemy,1000000)
                    _ab_check('last_enemy_death_marks_real_victory',gi.get_editor_property('LastBattleOutcome')==unreal.TGCampaignBattleOutcome.VICTORY and gi.is_defeated('Army_PartialVictory'))
                    gi.auto_victory() # late/double finish must not alter the committed result.
                    _ab_phase('victory_return')
                elif phase=='defeat_depart':
                    expected={s['id']:s for s in _ab['after_first']['army']}
                    _ab_check('survivor_ids_used_next_battle',set(allies)==set(expected))
                    _ab_check('wounded_health_survives_next_deployment',all(_ab_p(u,'UnitCount')==expected[k]['count'] and _ab_p(u,'Health')==(expected[k]['hp'] or _ab_p(u,'MaxHealth')) for k,u in allies.items()))
                    for unit in list(allies.values()):_ab_damage(unit,1000000)
                    _ab_check('last_ally_death_marks_defeat',gi.get_editor_property('LastBattleOutcome')==unreal.TGCampaignBattleOutcome.DEFEAT)
                    _ab_phase('defeat_return')
                else:
                    _ab_check('rehired_single_soldier_stays_one',len(allies)==1 and _ab_p(next(iter(allies.values())),'UnitCount')==1)
                    gi.auto_victory();gi.auto_victory();_ab_phase('auto_return')
            return
        if name!='L_NavigationPlayground' or now<1:return
        hero=unreal.GameplayStatics.get_player_character(world,0)
        nav=pc.get_component_by_class(unreal.TGClickNavigationComponent)
        cam=pc.get_component_by_class(unreal.TGExplorationCameraComponent)
        hud=unreal.TGExplorationHUDLibrary.get_presenter(pc)
        if not hero or not nav:return
        if phase=='start':
            _ab_check('empty_army_does_not_enter_battle',not gi.begin_encounter('EmptyArmy',hero) and not state.is_army_battle_locked() and not pc.is_move_input_ignored())
            pc.call_method('ToggleExplorationView');_ab_phase('nav_ready')
        elif phase=='nav_ready' and age>1 and not unreal.NavigationSystemV1.is_navigation_being_built_or_locked(world):
            _ab_check('route_to_recruiter',nav.try_move_to_location(unreal.Vector(-1970,-1500,0))==unreal.TGClickMoveResult.ACCEPTED);_ab_phase('approach_shop')
        elif phase=='approach_shop' and age>0.5 and not _ab_p(nav,'bHasActiveMove'):
            pc.call_method(_ab_e,(unreal.Key(),));_ab_phase('buy')
        elif phase=='buy' and age>0.5:
            shop=hud.get_shop_presenter();_ab_check('real_recruitment_shop_open',shop is not None)
            for index,count in ((0,5),(1,4),(2,1)):
                shop.select_offer(index)
                for _ in range(count-1):shop.increase_quantity()
                shop.recruit();_ab_check('purchase_type_'+str(index),shop.get_last_result()==_ab_result.SUCCESS)
            _ab_check('real_purchase_cost',state.get_gold()==2035 and len(state.get_army())==3)
            hud.close_menu();_ab_phase('shop_closed')
        elif phase=='shop_closed' and age>0.5:
            _ab_bad_scenario=unreal.TGBattleScenario(outer=gi)
            request=_ab_default.get_editor_property('Battle').copy();request.set_editor_property('Enemies',[]);_ab_bad_scenario.set_editor_property('Battle',request)
            _ab_check('invalid_enemy_request_rejected_before_travel',not gi.begin_encounter_with_scenario('InvalidRequest',hero,_ab_bad_scenario) and not state.is_army_battle_locked() and not pc.is_move_input_ignored())
            cam.zoom_camera(-1);_ab['view']=_ab_view(cam)
            p=hero.get_actor_location();_ab['position']=[p.x,p.y,p.z]
            _ab['before_first']=_ab_snapshot(state)
            _ab_check('live_army_encounter_starts',gi.begin_encounter('Army_PartialVictory',hero));_ab_phase('victory_depart')
        elif phase=='victory_return':
            snap=_ab_snapshot(state);old=_ab['before_first'];ids={s['unit']:s['id'] for s in old['army']}
            _ab_check('victory_applies_losses_and_preserves_ids',snap['army']==[{'id':ids['Human_Archer'],'unit':'Human_Archer','count':3,'hp':7},{'id':ids['Human_Guard'],'unit':'Human_Guard','count':4,'hp':0}])
            _ab_check('victory_preserves_gold_and_unlocks',snap['gold']==2035 and not state.is_army_battle_locked())
            _ab_check('return_camera_preserved',_ab_view_same(_ab['view'],_ab_view(cam)))
            _ab_check('return_position_preserved',(hero.get_actor_location()-unreal.Vector(*_ab['position'])).length()<1)
            _ab_check('hud_displays_survivors',[str(_ab_p(_ab_p(hud.get_army_panel(),'ArmySlot_'+str(i)),'UnitCountText').get_text()) for i in range(3)]==['3','4',''])
            session=_ab_subsystems.call_method('GetGameInstanceSubsystem',(world,unreal.TGBattleSessionSubsystem.static_class()))
            _ab_check('same_result_cannot_be_applied_twice',not _ab_apply_ok(state.apply_battle_results('Army_PartialVictory',session.get_editor_property('LastResults'))) and _ab_snapshot(state)==snap)
            _ab['after_first']=snap
            _ab_check('route_to_placed_encounter',nav.try_move_to_location(unreal.Vector(1350,-1800,0))==unreal.TGClickMoveResult.ACCEPTED)
            _ab_phase('defeat_depart')
        elif phase=='defeat_return':
            _ab_check('defeat_returns_empty_army_same_gold',not state.get_army() and state.get_gold()==2035 and not state.is_army_battle_locked())
            _ab_check('defeated_player_does_not_defeat_encounter',not gi.is_defeated(_ab_encounter))
            enemies=unreal.GameplayStatics.get_all_actors_of_class(world,_ab_enemy)
            _ab_check('real_encounter_still_present_after_defeat',any(str(_ab_p(e,'EncounterId'))==_ab_encounter for e in enemies))
            _ab_check('defeat_restores_world_controls',not pc.is_move_input_ignored() and not _ab_p(nav,'bUIBlocked'))
            _ab_check('empty_army_cannot_immediately_reenter',not gi.begin_encounter(_ab_encounter,hero) and not state.is_army_battle_locked())
            _ab_check('can_walk_back_to_recruiter',nav.try_move_to_location(unreal.Vector(-1970,-1500,0))==unreal.TGClickMoveResult.ACCEPTED)
            _ab_phase('rehire_approach')
        elif phase=='rehire_approach' and age>0.5 and not _ab_p(nav,'bHasActiveMove'):
            pc.call_method(_ab_e,(unreal.Key(),));_ab_phase('rehire')
        elif phase=='rehire' and age>0.5:
            hud.get_shop_presenter().recruit()
            _ab_check('can_rehire_after_defeat',state.get_unit_count('Human_Archer')==1 and state.get_gold()==1995)
            hud.close_menu();_ab_phase('rehire_closed')
        elif phase=='rehire_closed' and age>0.5:
            _ab_check('remaining_encounter_can_be_retried',gi.begin_encounter(_ab_encounter,hero));_ab_phase('auto_depart')
        elif phase=='auto_return':
            _ab_check('auto_victory_keeps_real_army',state.get_unit_count('Human_Archer')==1 and state.get_gold()==1995 and not state.is_army_battle_locked())
            _ab_check('won_encounter_marked_and_removed',gi.is_defeated(_ab_encounter) and not unreal.GameplayStatics.get_all_actors_of_class(world,_ab_enemy))
            _ab_failed_scenario=unreal.TGBattleScenario(outer=gi)
            request=_ab_default.get_editor_property('Battle').copy();layout=request.get_editor_property('Layout').copy()
            hex=unreal.TGBattleHex();hex.set_editor_property('Q',9999);hex.set_editor_property('R',9999)
            layout.set_editor_property('AllyStartHexes',[hex]);request.set_editor_property('Layout',layout)
            _ab_failed_scenario.set_editor_property('Battle',request);_ab['before_failed']=_ab_snapshot(state)
            _ab_check('invalid_deployment_reaches_preparation',gi.begin_encounter_with_scenario('FailedDeployment',hero,_ab_failed_scenario))
            _ab_phase('failure_depart')
        elif phase=='failure_depart':
            if gi.get_editor_property('LastBattleOutcome')!=unreal.TGCampaignBattleOutcome.PREPARATION_FAILED:return
            _ab_check('preparation_failure_rolls_back_campaign',_ab_snapshot(state)==_ab['before_failed'] and not state.is_army_battle_locked() and not gi.is_defeated('FailedDeployment'))
            _ab_check('preparation_failure_restores_input',not pc.is_move_input_ignored() and not _ab_p(nav,'bUIBlocked'))
            _ab_finish()
    except Exception:_ab_finish(traceback.format_exc())
_ab_handle=unreal.register_slate_post_tick_callback(_ab_tick)
_ab_levels.editor_request_begin_play()
print('Scheduled live purchases -> real casualty victory -> placed encounter defeat -> rehire/retry -> failed preparation rollback.')
