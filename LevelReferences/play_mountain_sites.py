"""Exercise the saved mountain map in PIE, including dialogue, digging, ledge travel and combat."""
import json
import time
import uuid
import traceback
from pathlib import Path
import unreal

test_dir=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()))/'MountainTraverse'
test_levels=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
test_editor=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
assert test_editor.get_editor_world().get_name()=='L_MountainTraverse_Blockout' and not test_levels.is_in_play_in_editor()
test_points={}
for file in ['landmarks.json','site_positions.json']:
    test_points.update({k:unreal.Vector(*v) for k,v in json.loads((test_dir/file).read_text()).items()})
test_report={'steps':[],'patrols':0,'phase':'spawn','since':time.monotonic()}
test_slot='CrystalPIE_'+uuid.uuid4().hex
test_sub=unreal.get_default_object(unreal.load_class(None,'/Script/Engine.SubsystemBlueprintLibrary'))
guard_class=unreal.EditorAssetLibrary.load_blueprint_class('/Game/Prototype/Encounters/BP_WorldEncounter')
defeat_class=unreal.load_class(None,'/Script/TheGame.TGDefeatMenuWidget')
assert guard_class and defeat_class

def defeat_menu(pc):
    return next((widget for widget in unreal.ObjectIterator(defeat_class)
                 if widget.get_owning_player()==pc and widget.is_in_viewport()),None)

def test_write():
    (test_dir/'gameplay_play.json').write_text(json.dumps(test_report,indent=2))

def advance(name):
    test_report.update(phase=name,since=time.monotonic())
    test_report['steps'].append(name)
    test_write()

def end_test(error=None):
    test_report['passed']=not error
    if error: test_report['error']=error
    test_write()
    unreal.unregister_slate_post_tick_callback(test_handle)
    test_levels.editor_request_end_play()
    for suffix in ('.sav','.sav.bak'):
        (test_dir.parent/'SaveGames/Campaign'/('FG_'+test_slot+suffix)).unlink(missing_ok=True)

def test_tick(dt):
    try:
        phase=test_report['phase']
        age=time.monotonic()-test_report['since']
        assert age<90,phase
        w=test_editor.get_game_world()
        if not w or unreal.GameplayStatics.get_time_seconds(w)<.65:return
        pc=unreal.GameplayStatics.get_player_controller(w,0)
        if not pc:return
        if unreal.GameplayStatics.get_current_level_name(w,True)=='L_BattleConstructorTest':
            battle=test_sub.call_method('GetWorldSubsystem',(w,unreal.TGBattleWorldSubsystem.static_class()))
            if phase=='defeated_in_battle' and age>.6:
                presenter=unreal.TGSaveMenuLibrary.get_presenter(pc)
                panel=defeat_menu(pc)
                if not panel:return
                assert not unreal.TGHeroStateLibrary.get_hero_state(w).get_army()
                panel.call_method('ChooseSave')
                assert presenter.is_menu_open() and presenter.get_menu().get_editor_property('bLoadOnly')
                saves=test_sub.call_method('GetGameInstanceSubsystem',(w,unreal.TGCampaignSaveSubsystem.static_class()))
                assert not saves.can_save_campaign() and saves.load_campaign(test_slot)
                advance('reloaded_after_defeat')
            if phase=='engage' and battle and battle.is_battle_ready():
                victory=test_report.get('defeat_checked',False)
                advance('battle_ready' if victory else 'defeated_in_battle')
                effect=unreal.get_default_object(unreal.load_class(None,'/Script/TheGame.TGEffect_Poison'))
                saved=[effect.get_editor_property(p) for p in ['MinDamage','MaxDamage']]
                try:
                    effect.set_editor_property('MinDamage',1000000)
                    effect.set_editor_property('MaxDamage',1000000)
                    for squad in battle.get_editor_property('SpawnedSquads').values():
                        if squad and squad.get_editor_property('TeamID')==(1 if victory else 0):
                            effect.call_method('OnApplied',(squad,))
                finally:
                    effect.set_editor_property('MinDamage',saved[0])
                    effect.set_editor_property('MaxDamage',saved[1])
            return
        hero=unreal.GameplayStatics.get_player_character(w,0)
        hud=unreal.TGExplorationHUDLibrary.get_presenter(pc)
        if not hero or not hud or not hud.get_editor_property('bHUDShown'):return
        nav=pc.get_component_by_class(unreal.TGClickNavigationComponent)
        quest=test_sub.call_method('GetGameInstanceSubsystem',(w,unreal.TGQuestSubsystem.static_class()))
        saves=test_sub.call_method('GetGameInstanceSubsystem',(w,unreal.TGCampaignSaveSubsystem.static_class()))
        sites=sorted(unreal.GameplayStatics.get_all_actors_of_class(w,unreal.TGGuardedCrystal),key=lambda a:str(a.guardian_id))
        assert len(sites)==3
        S=unreal.TGQuestStatus

        def check_growths(cleared):
            for index,site in enumerate(sites):
                intact,rubble=site.crystal_growths,site.crystal_growth_rubble
                assert intact.get_instance_count()==rubble.get_instance_count()>0,site.guardian_id
                assert intact.is_visible()==(index>=cleared) and rubble.is_visible()==(index<cleared),site.guardian_id
                assert all(group.get_collision_enabled()==unreal.CollisionEnabled.NO_COLLISION for group in (intact,rubble))
            cave_light=sites[2].get_editor_property('glow_light').light_component
            assert cave_light.is_visible()==(cleared<3)

        def shards(site):
            mesh=site.get_editor_property('fragment_mesh')
            return [c for c in site.get_components_by_class(unreal.StaticMeshComponent) if c.static_mesh==mesh]

        def warp(pos):
            hero.set_actor_location(pos+unreal.Vector(0,0,98),False,True)
        def one(cls):
            return unreal.GameplayStatics.get_all_actors_of_class(w,cls)[0]
        def cave_passage_open():
            navsys=unreal.NavigationSystemV1
            passage=[]
            for key in ('Guardian_C','Crystal_03'):
                point=navsys.project_point_to_navigation(w,test_points[key],None,None,unreal.Vector(120,120,175))
                if point is None: return False
                passage.append(point)
            path=navsys.find_path_to_location_synchronously(w,*passage,hero)
            return path and path.is_valid() and not path.is_partial()
        def seal_blocks_capsule():
            start=unreal.Vector(3500,5790,4650)
            end=unreal.Vector(4850,6140,4925)
            hit=unreal.SystemLibrary.capsule_trace_single_by_profile(w,start,end,34,76,'Pawn',False,
                [hero,npc,officer],unreal.DrawDebugTrace.NONE,False)
            return hit and hit.to_tuple()[0] and hit.to_tuple()[9]==sites[2]
        def fight(index):
            army=unreal.TGHeroStateLibrary.get_hero_state(w)
            assert army.get_unit_count('Human_Peasant')==1
            nav.cancel_click_movement()
            hero.character_movement.stop_movement_immediately()
            warp(test_points['Guardian_'+'ABC'[index]]+unreal.Vector(-110,0,0))
            test_report['attack_requested']=False
            advance('engage')
        npc=one(unreal.TGQuestVillager)
        officer=one(unreal.TGRecruiter)
        if phase=='spawn':
            army=unreal.TGHeroStateLibrary.get_hero_state(w)
            assert len(army.get_army())==1 and army.get_unit_count('Human_Peasant')==1 and army.get_gold()==2500
            assert quest.get_quest_status('MT_ClearPatrols')==S.ACTIVE
            assert quest.get_quest_status('MT_BuriedCache')==S.AVAILABLE
            for actor,part in [(npc,'Peasant'),(officer,'Archer')]:
                assert any(part in c.skeletal_mesh_asset.get_path_name() for c in actor.get_components_by_class(unreal.SkeletalMeshComponent) if c.skeletal_mesh_asset)
            warp(officer.get_actor_location()+unreal.Vector(92,0,0))
            advance('recruit')
        elif phase=='recruit' and age>.5:
            assert hud.open_recruitment(officer)
            hud.close_menu()
            warp(npc.get_actor_location()+unreal.Vector(-95,0,0))
            advance('villager')
        elif phase=='villager' and age>1:
            assert npc.try_keyboard_dialogue(pc)
            ui=hud.get_active_menu()
            assert ui.select_choice(0) and ui.select_choice(0)
            assert quest.get_quest_status('MT_BuriedCache')==S.ACTIVE
            hud.close_menu()
            advance('start_walk')
        elif phase=='start_walk' and age>1.4:
            pc.call_method('ToggleExplorationView')
            assert nav.try_move_to_location(test_points['Dig_Shelf'])==unreal.TGClickMoveResult.ACCEPTED
            advance('walk_to_cache')
        elif phase=='walk_to_cache' and (hero.get_actor_location()-test_points['Dig_Shelf']).length()<145:
            assert hud.dig_for_treasure() and quest.get_quest_status('MT_BuriedCache')==S.READY_TO_TURN_IN
            hud.close_menu()
            warp(npc.get_actor_location()+unreal.Vector(-95,0,0))
            advance('return_cache')
        elif phase=='return_cache' and age>.7:
            assert quest.try_turn_in_quest('MT_BuriedCache',npc)
            assert quest.get_quest_status('MT_BuriedCache')==S.COMPLETED
            nav.cancel_click_movement()
            hero.character_movement.stop_movement_immediately()
            warp(test_points['Camp_Start'])
            advance('save_recovery')
        elif phase=='save_recovery' and saves.can_save_campaign():
            assert saves.save_campaign(test_slot)
            warp(test_points['Crystal_01']+unreal.Vector(-520,50,20))
            advance('crystal_hint')
        elif phase=='crystal_hint' and age>1.1:
            assert sites[0].hint.is_visible() and all(not c.get_editor_property('bShattered') for c in sites)
            check_growths(0)
            assert not sites[1].hint.is_visible()
            fight(0)
        elif phase=='reloaded_after_defeat' and not saves.is_busy():
            assert not any(c.get_editor_property('bShattered') for c in sites)
            check_growths(0)
            assert list(quest.get_quest_progress('MT_ClearPatrols').objective_counts)==[0]
            assert not defeat_menu(pc)
            test_report['defeat_checked']=True
            warp(test_points['Camp_Start'])
            advance('regroup')
        elif phase=='regroup' and age>2.5:
            fight(0)
        elif phase=='engage' and age>2.5 and not test_report['attack_requested']:
            guard=next(e for e in unreal.GameplayStatics.get_all_actors_of_class(w,guard_class)
                       if e.get_editor_property('EncounterId')==sites[test_report['patrols']].guardian_id)
            assert nav.try_attack_enemy(guard)
            test_report['attack_requested']=True
        elif phase=='battle_ready':
            count=test_report['patrols']+1
            if list(quest.get_quest_progress('MT_ClearPatrols').objective_counts)!=[count] or not sites[count-1].get_editor_property('bShattered'):return
            assert [c.get_editor_property('bShattered') for c in sites]==[i<count for i in range(3)]
            check_growths(count)
            assert sites[count-1].rubble.is_visible() and not sites[count-1].hint.is_visible()
            fragments=shards(sites[count-1])
            assert any(c.get_class()==unreal.StaticMeshComponent.static_class() for c in fragments)
            growth_chips=next(c for c in fragments if c.get_class()==unreal.InstancedStaticMeshComponent.static_class())
            test_report.setdefault('growth_shard_counts',[]).append(growth_chips.get_instance_count())
            test_report['patrols']=count
            if count==1:
                advance('save_first')
            elif count<3:
                assert not cave_passage_open() and seal_blocks_capsule()
                test_report['seal_blocked_before_guardian']=True
                fight(count)
            else:
                assert quest.get_quest_status('MT_ClearPatrols')==S.COMPLETED
                assert len(test_report['growth_shard_counts'])==3 and min(test_report['growth_shard_counts'])>0
                advance('cave_open')
        elif phase=='save_first' and age>1.5 and saves.can_save_campaign():
            assert saves.save_campaign(test_slot)
            assert saves.load_campaign(test_slot)
            advance('reload_first')
        elif phase=='reload_first' and not saves.is_busy() and age>1.5:
            assert [c.get_editor_property('bShattered') for c in sites]==[True,False,False]
            check_growths(1)
            assert not shards(sites[0])
            assert list(quest.get_quest_progress('MT_ClearPatrols').objective_counts)==[1]
            fight(1)
        elif phase=='cave_open' and age>1.5:
            assert sites[2].static_mesh_component.get_collision_enabled()==unreal.CollisionEnabled.NO_COLLISION
            assert not seal_blocks_capsule()
            if not cave_passage_open(): return
            test_report['seal_open_after_guardian']=True
            if saves.can_save_campaign():
                assert saves.save_campaign(test_slot)
                assert saves.load_campaign(test_slot)
                advance('reload_cave')
        elif phase=='reload_cave' and not saves.is_busy() and age>1.5:
            assert all(c.get_editor_property('bShattered') for c in sites)
            check_growths(3)
            assert not any(shards(site) for site in sites)
            assert not seal_blocks_capsule()
            if not cave_passage_open(): return
            test_report['seal_open_after_reload']=True
            assert nav.try_move_to_location(test_points['Crystal_03'])==unreal.TGClickMoveResult.ACCEPTED
            advance('cross_cave_entrance')
        elif phase=='cross_cave_entrance' and (hero.get_actor_location()-test_points['Crystal_03']).length()<145:
            assert hero.character_movement.is_moving_on_ground()
            advance('cleared')
        elif phase=='cleared' and age>2:
            nav.cancel_click_movement()
            hero.character_movement.stop_movement_immediately()
            warp(test_points['Crystal_03']+unreal.Vector(0,0,20))
            advance('upper_ledge')
        elif phase=='upper_ledge' and age>.65:
            assert hero.character_movement.is_moving_on_ground()
            assert nav.try_move_to_location(test_points['Shortcut_Bend'])==unreal.TGClickMoveResult.ACCEPTED
            advance('walk_off_ledge')
        elif phase=='walk_off_ledge':
            position=hero.get_actor_location()
            trace=test_report.setdefault('descent_samples',[])
            if not trace or (position-unreal.Vector(*trace[-1])).length()>125:
                trace.append([round(v) for v in (position.x,position.y,position.z)])
                test_write()
            assert position.z>3000,'Hero left the return shelf'
            if (position-test_points['Shortcut_Bend']).length()>=145:return
            assert hero.character_movement.is_moving_on_ground()
            test_report['descents']=test_report.get('descents',0)+1
            if test_report['descents']<3:
                nav.cancel_click_movement()
                hero.character_movement.stop_movement_immediately()
                warp(test_points['Crystal_03']+unreal.Vector(45*test_report['descents'],-60,20))
                advance('upper_ledge')
                return
            advance('all_three_sites_cleared')
            end_test()
    except Exception:
        end_test(traceback.format_exc())

test_handle=unreal.register_slate_post_tick_callback(test_tick)
test_write()
test_levels.editor_request_begin_play()
