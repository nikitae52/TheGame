"""PIE: same-view entry, smooth collision detour, NPC composition, shop handoff and restoration."""
import unreal,json,time,traceback,math
from pathlib import Path
_fc_out=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()))/'Developers/Codex/DialogueCamera'
_fc_screens=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()))/'Screenshots/WindowsEditor'
_fc_old={str(p) for p in _fc_screens.glob('*.png')}
_fc_levels=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
assert not _fc_levels.is_in_play_in_editor()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()
_fc_bp=unreal.load_asset('/Game/ThirdPerson/Blueprints/BP_ThirdPersonPlayerController')
_fc_e=next(unreal.Object.get_name(o) for o in unreal.ObjectIterator(unreal.Object) if o.get_outer()==_fc_bp.generated_class() and o.get_class().get_name()=='Function' and unreal.Object.get_name(o).startswith('InpActEvt_E_'))
_fc_enemy_class=unreal.EditorAssetLibrary.load_blueprint_class('/Game/Prototype/Encounters/BP_WorldEncounter')
_fc={'phase':'start','since':time.monotonic(),'checks':{},'samples':[]}
_fc_temp={}
def _fc_p(o,n):return o.get_editor_property(n)
def _fc_vec(v):return [v.x,v.y,v.z]
def _fc_rot(r):return [r.pitch,r.yaw,r.roll]
def _fc_dist(a,b):return math.sqrt(sum((a[i]-b[i])**2 for i in range(3)))
def _fc_check(n,v):_fc['checks'][n]=bool(v);assert v,n
def _fc_phase(n,w):_fc.update(phase=n,since=time.monotonic(),game_since=unreal.GameplayStatics.get_time_seconds(w))
def _fc_finish(error=None):
    if error:_fc['error']=error
    _fc['passed']=not error and all(_fc['checks'].values())
    _fc['screenshots']=sorted(str(p) for p in _fc_screens.glob('*.png') if str(p) not in _fc_old)
    (_fc_out/'focus_runtime.json').write_text(json.dumps(_fc,indent=2),encoding='utf-8')
    _fc_temp.clear();unreal.unregister_slate_post_tick_callback(_fc_handle);_fc_levels.editor_request_end_play()
    print('DIALOGUE_FOCUS_RUNTIME',_fc['passed'],json.dumps(_fc['checks']))
def _fc_record(cam):
    rig=cam.get_dialogue_camera()
    if rig:
        p=_fc_vec(rig.get_actor_location());_fc['samples'].append(p)
        if 'box_min' in _fc:
            lo,hi=_fc['box_min'],_fc['box_max']
            _fc_check('camera_stays_outside_obstacle',not all(lo[i]<p[i]<hi[i] for i in range(3)))
def _fc_tick(dt):
    try:
        if time.monotonic()-_fc['since']>80:raise RuntimeError('Timeout '+_fc['phase'])
        w=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
        if not w or unreal.GameplayStatics.get_time_seconds(w)<1.5:return
        pc=unreal.GameplayStatics.get_player_controller(w,0);hero=unreal.GameplayStatics.get_player_character(w,0)
        if not pc or not hero:return
        hud=unreal.TGExplorationHUDLibrary.get_presenter(pc)
        cam=pc.get_component_by_class(unreal.TGExplorationCameraComponent)
        nav=pc.get_component_by_class(unreal.TGClickNavigationComponent)
        npc=unreal.GameplayStatics.get_all_actors_of_class(w,unreal.TGRecruiter)[0]
        manager=unreal.GameplayStatics.get_player_camera_manager(w,0)
        phase=_fc['phase'];age=unreal.GameplayStatics.get_time_seconds(w)-_fc.get('game_since',0)
        _fc_record(cam)
        if phase=='start':
            for e in unreal.GameplayStatics.get_all_actors_of_class(w,_fc_enemy_class):e.character_movement.disable_movement()
            hero.set_actor_location(unreal.Vector(-1930,-1500,60),False,True)
            _fc_phase('third_ready',w)
        elif phase=='third_ready' and age>.7:
            _fc['third_start']=_fc_vec(manager.get_camera_location())
            _fc['third_rotation']=_fc_rot(pc.get_control_rotation())
            pc.call_method(_fc_e,(unreal.Key(),))
            rig=cam.get_dialogue_camera()
            _fc_check('third_person_e_starts_dialogue_focus',isinstance(hud.get_active_menu(),unreal.TGDialogueWidget) and rig is not None)
            _fc_check('entry_has_no_position_jump',_fc_dist(_fc_vec(rig.get_actor_location()),_fc['third_start'])<1)
            _fc_check('entry_keeps_controller_rotation',_fc_rot(pc.get_control_rotation())==_fc['third_rotation'])
            _fc_phase('third_focus',w)
        elif phase=='third_focus' and _fc_p(cam,'DialogueCameraProgress')>=1:
            _fc_check('third_person_moves_to_npc',_fc_dist(_fc_vec(cam.get_dialogue_camera().get_actor_location()),_fc['third_start'])>30)
            point=unreal.GameplayStatics.project_world_to_screen(pc,npc.get_actor_location()+unreal.Vector(0,0,110),True)
            size=unreal.WidgetLayoutLibrary.get_viewport_size(pc)
            _fc['third_npc_screen']=[point.x/size.x,point.y/size.y]
            _fc_check('npc_visible_beside_dialogue',.55<point.x/size.x<.98 and .15<point.y/size.y<.8)
            unreal.SystemLibrary.execute_console_command(w,'Shot showui',pc)
            _fc_phase('third_shop',w)
        elif phase=='third_shop' and age>.6:
            before=cam.get_dialogue_camera();position=_fc_vec(before.get_actor_location())
            row=_fc_p(hud.get_active_menu(),'Box_Choices').get_child_at(1)
            _fc_p(_fc_p(row,'Btn_Choice'),'OnClicked').broadcast()
            _fc_check('shop_handoff_keeps_same_camera',hud.get_shop_presenter() is not None and cam.get_dialogue_camera()==before and not _fc_p(cam,'bDialogueCameraReturning'))
            _fc_check('shop_handoff_has_no_camera_jump',_fc_dist(position,_fc_vec(before.get_actor_location()))<.1)
            unreal.SystemLibrary.execute_console_command(w,'Shot showui',pc)
            _fc_phase('shop_close',w)
        elif phase=='shop_close' and age>.6:
            hud.close_menu()
            _fc_check('shop_close_starts_smooth_return',cam.get_dialogue_camera() is not None and _fc_p(cam,'bDialogueCameraReturning'))
            _fc_phase('third_return',w)
        elif phase=='third_return' and cam.get_dialogue_camera() is None:
            _fc_phase('third_return_settled',w)
        elif phase=='third_return_settled' and age>.4:
            _fc['third_returned']=_fc_vec(manager.get_camera_location())
            _fc_check('third_person_returns_to_original_view',pc.get_view_target()==hero and _fc_dist(_fc['third_returned'],_fc['third_start'])<30 and _fc_rot(pc.get_control_rotation())==_fc['third_rotation'])
            _fc_check('third_person_input_restored',not _fc_p(nav,'bUIBlocked') and not pc.is_move_input_ignored() and not pc.is_look_input_ignored())
            pc.call_method('ToggleExplorationView');_fc_phase('top_ready',w)
        elif phase=='top_ready' and age>.8:
            _fc['top_start']=_fc_vec(manager.get_camera_location());_fc['top_rotation']=_fc_rot(pc.get_control_rotation())
            _fc['top_distance']=_fc_p(cam,'DesiredArmLength')
            _fc_check('topdown_dialogue_starts_focus',hud.open_dialogue(npc) and cam.get_dialogue_camera() is not None)
            _fc_check('topdown_entry_has_no_position_jump',_fc_dist(_fc_vec(cam.get_dialogue_camera().get_actor_location()),_fc['top_start'])<1)
            _fc_phase('top_focus',w)
        elif phase=='top_focus' and _fc_p(cam,'DialogueCameraProgress')>=1:
            _fc_check('topdown_focus_preserves_preferences',_fc_p(cam,'bTopDownCameraEnabled') and _fc_p(cam,'DesiredArmLength')==_fc['top_distance'] and _fc_rot(pc.get_control_rotation())==_fc['top_rotation'])
            _fc['top_focused']=_fc_vec(cam.get_dialogue_camera().get_actor_location())
            unreal.SystemLibrary.execute_console_command(w,'Shot showui',pc)
            _fc_phase('top_close',w)
        elif phase=='top_close' and age>.6:
            _fc_p(_fc_p(hud.get_active_menu(),'Btn_Close'),'OnClicked').broadcast();_fc_phase('top_return',w)
        elif phase=='top_return' and cam.get_dialogue_camera() is None:
            _fc_phase('top_return_settled',w)
        elif phase=='top_return_settled' and age>.4:
            _fc_check('topdown_returns_to_original_view',pc.get_view_target()==hero and _fc_dist(_fc_vec(manager.get_camera_location()),_fc['top_start'])<30)
            # Place a tall test wall across the direct camera route; all edits remain inside PIE.
            start=manager.get_camera_location();end=unreal.Vector(*_fc['top_focused']);middle=(start+end)*.5
            _fc_check('obstructed_dialogue_can_open',hud.open_dialogue(npc))
            wall=next(o for o in unreal.GameplayStatics.get_all_actors_of_class(w,unreal.StaticMeshActor) if o.get_actor_label()=='01_DetourWall')
            _fc_temp['wall']=wall;_fc_temp['transform']=wall.get_actor_transform().copy()
            mesh=wall.get_component_by_class(unreal.StaticMeshComponent);_fc_temp['mobility']=mesh.get_editor_property('mobility')
            mesh.set_mobility(unreal.ComponentMobility.MOVABLE)
            wall.set_actor_location(middle,False,True);wall.set_actor_rotation(unreal.Rotator(0,0,0),True);wall.set_actor_scale3d(unreal.Vector(.8,.8,1.6))
            _fc['box_min']=[middle.x-45,middle.y-45,middle.z-85];_fc['box_max']=[middle.x+45,middle.y+45,middle.z+85]
            _fc_phase('obstacle_ready',w)
        elif phase=='obstacle_ready':
            path=cam.get_dialogue_camera_path()
            if len(path)<=2 and _fc_p(cam,'DialogueCameraProgress')<.8:return
            _fc['obstacle_path']=[_fc_vec(p) for p in path]
            _fc_check('obstacle_has_planned_detour',len(path)>2)
            _fc_phase('obstacle_focus',w)
        elif phase=='obstacle_focus' and _fc_p(cam,'DialogueCameraProgress')>=1:
            _fc_check('collision_route_reaches_npc',_fc_dist(_fc_vec(cam.get_dialogue_camera().get_actor_location()),_fc['top_start'])>30)
            hud.close_menu();_fc_phase('obstacle_return',w)
        elif phase=='obstacle_return' and cam.get_dialogue_camera() is None:
            _fc_check('obstacle_return_completes',not _fc_p(nav,'bUIBlocked'))
            wall=_fc_temp.pop('wall');wall.set_actor_transform(_fc_temp.pop('transform'),False,True)
            wall.get_component_by_class(unreal.StaticMeshComponent).set_mobility(_fc_temp.pop('mobility'))
            del _fc['box_min'];del _fc['box_max']
            _fc_check('camera_transition_has_intermediate_samples',len(_fc['samples'])>15)
            _fc_phase('finished',w)
        elif phase=='finished' and age>.4:_fc_finish()
    except Exception:_fc_finish(traceback.format_exc())
_fc_handle=unreal.register_slate_post_tick_callback(_fc_tick)
_fc_levels.editor_request_begin_play()
print('Started dialogue camera checks')
