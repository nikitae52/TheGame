"""Disk restore in a new GameInstance; real main-menu buttons and campaign reset."""
import unreal,time,json,traceback
from pathlib import Path
_sf_out=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()))/'Developers/Codex/SaveLoad'
_sf_levels=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
assert not _sf_levels.is_in_play_in_editor()
_sf_expected=json.loads((_sf_out/'expected.json').read_text(encoding='utf-8'))
_sf_sub=unreal.get_default_object(unreal.load_class(None,'/Script/Engine.SubsystemBlueprintLibrary'))
_sf_enemy=unreal.EditorAssetLibrary.load_blueprint_class('/Game/Prototype/Encounters/BP_WorldEncounter')
_sf={'phase':'fresh','since':time.monotonic(),'checks':{}}
def _sf_check(n,v):_sf['checks'][n]=bool(v);assert v,n
def _sf_phase(p):
    _sf.update(phase=p,since=time.monotonic());(_sf_out/'fresh_progress.json').write_text(json.dumps(_sf,indent=2),encoding='utf-8')
def _sf_click(widget,name):widget.get_editor_property(name).get_editor_property('OnClicked').broadcast()
def _sf_main(pc,index):
    caption=['NEW GAME','CONTINUE','LOAD GAME','SETTINGS','QUIT'][index]
    rows=list(unreal.ObjectIterator(unreal.TGFantasyMenuButton))
    for row in rows:
        labels=[t for t in unreal.ObjectIterator(unreal.TextBlock) if t.get_outer() and t.get_outer().get_outer()==row]
        if any(str(t.get_text())==caption for t in labels):
            button=next(b for b in unreal.ObjectIterator(unreal.Button) if b.get_outer() and b.get_outer().get_outer()==row and b.get_name()=='FantasyButton')
            button.get_editor_property('OnClicked').broadcast();return
    raise RuntimeError('Main menu button not found: '+caption)
def _sf_finish(error=None):
    if error:_sf['error']=error
    _sf['passed']=not error and all(_sf['checks'].values())
    (_sf_out/'fresh.json').write_text(json.dumps(_sf,indent=2),encoding='utf-8')
    unreal.unregister_slate_post_tick_callback(_sf_handle)
    w=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
    if w:unreal.GameplayStatics.set_game_paused(w,False)
    _sf_levels.editor_request_end_play();print('SAVE_FRESH_SESSION',json.dumps(_sf))
def _sf_validate(prefix,s,q,gi,hero,cam):
    view=cam.capture_view_state();location=hero.get_actor_location()
    actual=dict(gold=s.get_gold(),leadership=s.get_leadership(),army=[dict(squad=str(a.squad_id),unit=str(a.unit_id),count=a.count,hp=a.wounded_unit_health) for a in s.get_army()],
        main=str(q.get_quest_status('ClearPatrols')),side=str(q.get_quest_status('VillagerTreasure')),
        treasures=sorted(t.get_treasure_key() for t in unreal.GameplayStatics.get_all_actors_of_class(hero,unreal.TGBuriedTreasure) if t.is_collected()),
        defeated=sorted('Navigation_Playground_Encounter_0'+str(i) for i in range(1,5) if gi.is_defeated('Navigation_Playground_Encounter_0'+str(i))),
        location=[location.x,location.y,location.z],topdown=view.get_editor_property('bTopDown'),arm=view.get_editor_property('TopDownArmLength'))
    for k in ['gold','leadership','army','main','side','treasures','defeated','topdown','arm']:_sf_check(prefix+'_'+k,actual[k]==_sf_expected[k])
    _sf_check(prefix+'_position',sum((a-b)**2 for a,b in zip(actual['location'],_sf_expected['location']))<4)
def _sf_tick(dt):
    try:
        age=time.monotonic()-_sf['since']
        if age>120:raise RuntimeError('Timeout '+_sf['phase'])
        w=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
        if not w:return
        pc=unreal.GameplayStatics.get_player_controller(w,0)
        if not pc:return
        s=unreal.TGHeroStateLibrary.get_hero_state(w);gi=unreal.GameplayStatics.get_game_instance(w)
        save=_sf_sub.call_method('GetGameInstanceSubsystem',(w,unreal.TGCampaignSaveSubsystem.static_class()))
        q=_sf_sub.call_method('GetGameInstanceSubsystem',(w,unreal.TGQuestSubsystem.static_class()))
        p=unreal.TGSaveMenuLibrary.get_presenter(pc);phase=_sf['phase']
        level=unreal.GameplayStatics.get_current_level_name(w,True)
        if level=='L_MainMenu' and unreal.GameplayStatics.get_time_seconds(w)>.9:
            if phase=='to_main':
                _sf_check('main_menu_load_button',len([m for m in unreal.ObjectIterator(unreal.TGMainMenuWidget) if m.is_in_viewport()])==1)
                _sf_main(pc,2);menu=p.get_menu();_sf_check('main_load_opens_slot_ui',menu is not None and menu.get_editor_property('bLoadOnly'))
                _sf_check('main_load_hides_save',menu.get_editor_property('Btn_Save').get_visibility()==unreal.SlateVisibility.COLLAPSED)
                _sf_phase('main_load_photo');unreal.SystemLibrary.execute_console_command(w,'Shot showui',pc)
            elif phase=='main_load_photo' and age>.5:
                menu=p.get_menu();menu.select_slot(0);_sf_phase('main_loading');_sf_click(menu,'Btn_Load')
            elif phase=='to_new':_sf_phase('new_game');_sf_main(pc,0)
            elif phase=='to_continue':_sf_phase('continuing');_sf_main(pc,1)
            return
        if level!='L_NavigationPlayground' or unreal.GameplayStatics.get_time_seconds(w)<1.2:return
        hero=unreal.GameplayStatics.get_player_character(w,0);hud=unreal.TGExplorationHUDLibrary.get_presenter(pc)
        if not hero or not hud or not hud.get_editor_property('bHUDShown'):return
        cam=pc.get_component_by_class(unreal.TGExplorationCameraComponent)
        for enemy in unreal.GameplayStatics.get_all_actors_of_class(w,_sf_enemy):enemy.character_movement.disable_movement()
        if phase=='fresh':
            _sf_check('fresh_gameinstance_defaults',s.get_gold()==2500 and len(s.get_army())==1 and s.get_unit_count('Human_Peasant')==1 and len(unreal.GameplayStatics.get_all_actors_of_class(w,_sf_enemy))==4)
            _sf_phase('quick_loading');p.quick_load();_sf_check('quickload_handler_started',save.is_busy())
        elif phase=='quick_loading' and not save.is_busy():
            _sf_validate('fresh_disk_restore',s,q,gi,hero,cam)
            _sf_check('collected_target_not_respawned',any(str(t.get_editor_property('TreasureId'))=='Playground_Treasure_South' and t.is_collected() for t in unreal.GameplayStatics.get_all_actors_of_class(w,unreal.TGBuriedTreasure)))
            enemy=unreal.GameplayStatics.get_all_actors_of_class(w,_sf_enemy)[0]
            hero.set_actor_location(enemy.get_actor_location()+unreal.Vector(200,0,0),False,True);_sf_check('enemy_proximity_rejects_save',not save.can_save_campaign())
            hero.set_actor_location(unreal.Vector(*_sf_expected['location']),False,True)
            p.open_menu(False);_sf_click(p.get_menu(),'Btn_MainMenu')
            _sf_check('exit_confirmation',p.get_menu().get_editor_property('ConfirmPanel').get_visibility()==unreal.SlateVisibility.VISIBLE)
            _sf_phase('to_main');_sf_click(p.get_menu(),'Btn_Confirm')
        elif phase=='main_loading' and not save.is_busy():
            _sf_validate('main_load_restore',s,q,gi,hero,cam)
            _sf_phase('to_new');p.open_menu(False);_sf_click(p.get_menu(),'Btn_MainMenu');_sf_click(p.get_menu(),'Btn_Confirm')
        elif phase=='new_game':
            _sf_check('new_game_hero_reset',s.get_gold()==2500 and len(s.get_army())==1 and s.get_unit_count('Human_Peasant')==1)
            _sf_check('new_game_enemies_reset',len(unreal.GameplayStatics.get_all_actors_of_class(w,_sf_enemy))==4)
            _sf_check('new_game_quests_reset',q.get_quest_status('ClearPatrols')==unreal.TGQuestStatus.ACTIVE and q.get_quest_status('VillagerTreasure')==unreal.TGQuestStatus.AVAILABLE)
            _sf_check('new_game_loot_reset',all(not t.is_collected() for t in unreal.GameplayStatics.get_all_actors_of_class(w,unreal.TGBuriedTreasure)))
            _sf_check('new_game_preserves_slots',save.get_slot_info('Quick').loadable and save.get_slot_info('Manual1').loadable)
            p.open_menu(False);_sf_click(p.get_menu(),'Btn_MainMenu');_sf_phase('to_continue');_sf_click(p.get_menu(),'Btn_Confirm')
        elif phase=='continuing' and not save.is_busy():
            _sf_validate('continue_latest',s,q,gi,hero,cam)
            _sf_check('shortcuts_reattached_after_travel',any(c.get_name()=='CampaignSaveInput' for c in pc.get_components_by_class(unreal.InputComponent)))
            _sf_finish()
    except Exception:_sf_finish(traceback.format_exc())
_sf_handle=unreal.register_slate_post_tick_callback(_sf_tick);_sf_levels.editor_request_begin_play()
print('Started new GameInstance save/load and main menu checks.')
