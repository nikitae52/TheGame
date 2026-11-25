"""PIE-only checks: independent homes, reachable attack routes, and real battle entry."""
import unreal,json,time,traceback
from pathlib import Path
_ep_out=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()))/'Developers/Codex/EncounterPlacement'
_ep_levels=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
assert not _ep_levels.is_in_play_in_editor()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()
_ep_cls=unreal.EditorAssetLibrary.load_blueprint_class('/Game/Prototype/Encounters/BP_WorldEncounter')
_ep_plan=json.loads((_ep_out/'placements.json').read_text(encoding='utf-8'))['placements']
_ep={'phase':'start','since':time.monotonic(),'checks':{}}

def _ep_check(name,value):
    _ep['checks'][name]=bool(value)
    assert value,name

def _ep_finish(error=None):
    if error:_ep['error']=error
    _ep['passed']=not error and all(_ep['checks'].values())
    (_ep_out/'runtime.json').write_text(json.dumps(_ep,indent=2),encoding='utf-8')
    unreal.unregister_slate_post_tick_callback(_ep_handle)
    _ep_levels.editor_request_end_play()
    print('EXTRA_ENCOUNTERS_RUNTIME',json.dumps(_ep))

def _ep_tick(dt):
    try:
        if time.monotonic()-_ep['since']>90:raise RuntimeError('Timeout '+_ep['phase'])
        w=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
        if not w:return
        name=unreal.GameplayStatics.get_current_level_name(w,True)
        if name!='L_NavigationPlayground':
            _ep_check('new_encounter_starts_battle',_ep['phase']=='approach' and name=='L_BattleConstructorTest')
            _ep_check('battle_locks_campaign_army',unreal.TGHeroStateLibrary.get_hero_state(w).is_army_battle_locked())
            _ep_finish();return
        if unreal.GameplayStatics.get_time_seconds(w)<1.5:return
        pc=unreal.GameplayStatics.get_player_controller(w,0)
        hero=unreal.GameplayStatics.get_player_character(w,0)
        if not pc or not hero:return
        nav=pc.get_component_by_class(unreal.TGClickNavigationComponent)
        state=unreal.TGHeroStateLibrary.get_hero_state(w)
        enemies=unreal.GameplayStatics.get_all_actors_of_class(w,_ep_cls)
        by_id={str(a.get_editor_property('EncounterId')):a for a in enemies}
        if _ep['phase']=='start':
            _ep_check('four_distinct_encounters',len(enemies)==len(by_id)==4)
            _ep_check('start_is_safe',not state.is_army_battle_locked() and all((e.get_actor_location()-hero.get_actor_location()).length()>1000 for e in enemies))
            for record in _ep_plan:
                e=by_id[record['id']]
                home=e.get_editor_property('Home Location')
                expected=unreal.Vector(*record['location'])
                _ep_check(record['id']+'_own_home',(home-expected).length()<5)
                spheres={s.get_name():s.get_unscaled_sphere_radius() for s in e.get_components_by_class(unreal.SphereComponent)}
                _ep_check(record['id']+'_radii',spheres.get('DetectionZone')==300 and spheres.get('BattleTrigger')==90)
            for e in enemies:e.character_movement.disable_movement()
            state.try_add_units('Human_Peasant',1)
            pc.call_method('ToggleExplorationView')
            _ep['phase']='routes';_ep['ready']=unreal.GameplayStatics.get_time_seconds(w)
        elif _ep['phase']=='routes' and unreal.GameplayStatics.get_time_seconds(w)-_ep['ready']>.7:
            goal=unreal.NavigationSystemV1.project_point_to_navigation(w,hero.get_actor_location(),None,None,unreal.Vector(50,50,200))
            if goal is None:return
            for record in _ep_plan:
                e=by_id[record['id']]
                _ep_check(record['id']+'_attack_route',nav.try_attack_enemy(e) and nav.get_editor_property('PendingEnemy')==e)
                nav.stop_current_action()
                _ep_check(record['id']+'_cancel',nav.get_editor_property('PendingEnemy') is None and not nav.get_editor_property('bHasActiveMove'))
            hero.set_actor_location(unreal.Vector(1700,700,60),False,True)
            _ep['phase']='positioned';_ep['ready']=unreal.GameplayStatics.get_time_seconds(w)
        elif _ep['phase']=='positioned' and unreal.GameplayStatics.get_time_seconds(w)-_ep['ready']>.7:
            enemy=by_id['Navigation_Playground_Encounter_04']
            _ep_check('east_encounter_selected',nav.try_attack_enemy(enemy) and nav.get_editor_property('PendingEnemy')==enemy)
            _ep['phase']='approach'
    except Exception:_ep_finish(traceback.format_exc())

_ep_levels.editor_request_begin_play()
_ep_handle=unreal.register_slate_post_tick_callback(_ep_tick)
print('Started additional encounter PIE checks.')
