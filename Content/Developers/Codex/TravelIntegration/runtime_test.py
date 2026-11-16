"""Real hard-travel integration, recruitment UI, and both camera modes."""
import unreal,json,time,traceback,re
from pathlib import Path
root=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())).resolve()
out=root/'Content/Developers/Codex/TravelIntegration'
levels=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
assert not levels.is_in_play_in_editor()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()
_ti_enemy_class=unreal.EditorAssetLibrary.load_blueprint_class('/Game/Prototype/Encounters/BP_WorldEncounter')
_ti_npc_class=unreal.EditorAssetLibrary.load_blueprint_class('/Game/Prototype/NPC/BP_RecruiterNPC')
_ti_menu_class=unreal.EditorAssetLibrary.load_blueprint_class('/Game/Prototype/UI/WBP_RecruitmentMenu')
_ti_widgetlib=type(unreal.get_default_object(unreal.load_class(None,'/Script/UMG.WidgetBlueprintLibrary')))
bindings=json.loads((out/'bindings.json').read_text(encoding='utf-8'))
_ti_open=next(n for n in bindings['controller']['functions'] if n.startswith('InpActEvt_E_'))
_ti_close=next(n for n in bindings['menu']['functions'] if n.startswith('BndEvt__WBP_RecruitmentMenu_BTN_Close_'))
_ti={'started':time.monotonic(),'phase':'start','checks':{},'samples':[]}
_ti_handle=None

def _ti_check(name,value):
    _ti['checks'][name]=bool(value)
    assert value,name

def _ti_phase(name):
    _ti['phase']=name;_ti['phase_started']=time.monotonic()
    (out/'runtime_progress.json').write_text(json.dumps({'phase':name,'checks':_ti['checks']},indent=2),encoding='utf-8')

def _ti_view(cam):
    s=cam.capture_view_state()
    def rot(name):
        v=s.get_editor_property(name);return [unreal.MathLibrary.normalize_axis(v.pitch),unreal.MathLibrary.normalize_axis(v.yaw),v.roll]
    return {'valid':s.get_editor_property('bValid'),'topdown':s.get_editor_property('bTopDown'),
            'third_rotation':rot('ThirdPersonRotation'),'third_arm':s.get_editor_property('ThirdPersonArmLength'),
            'has_topdown':s.get_editor_property('bHasTopDownView'),'top_rotation':rot('TopDownRotation'),
            'top_arm':s.get_editor_property('TopDownArmLength')}

def _ti_same(a,b):return len(a)==len(b) and all(abs(unreal.MathLibrary.normalize_axis(x-y))<0.1 for x,y in zip(a,b))

def _ti_return_position(encounter_id):
    text=(root/'Saved/Logs/TheGame.log').read_text(encoding='utf-8',errors='replace')
    matches=re.findall(r'ENCOUNTER_START id='+re.escape(encounter_id)+r' return=\S+ position=X=([-\d.]+) Y=([-\d.]+) Z=([-\d.]+)',text)
    assert matches,'Return-position log missing'
    return [float(v) for v in matches[-1]]

def _ti_finish(error=None):
    if error:_ti['error']=error
    _ti['passed']=not error and all(_ti['checks'].values())
    (out/'runtime.json').write_text(json.dumps(_ti,indent=2),encoding='utf-8')
    unreal.unregister_slate_post_tick_callback(_ti_handle)
    levels.editor_request_end_play()
    print('TRAVEL_INTEGRATION_RUNTIME:',_ti['passed'],json.dumps(_ti['checks']))

def _ti_tick(dt):
    try:
        world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
        age=time.monotonic()-_ti.get('phase_started',_ti['started'])
        if age>100:raise RuntimeError('Timed out in phase '+_ti['phase'])
        if not world:return
        name=unreal.GameplayStatics.get_current_level_name(world,True)
        pc=unreal.GameplayStatics.get_player_controller(world,0)
        if not pc:return
        phase=_ti['phase'];gi=unreal.GameplayStatics.get_game_instance(world)
        if name=='Lvl_TopDown':
            if phase in ('approach_encounter','second_departure') and unreal.GameplayStatics.get_time_seconds(world)>0.9:
                cycle=1 if phase=='approach_encounter' else 2
                _ti_check('battle_map_entered_'+str(cycle),True)
                _ti['saved_return_'+str(cycle)]=_ti_return_position('Navigation_Playground_Encounter_01' if cycle==1 else 'Navigation_Camera_ThirdPerson_Validation')
                gi.auto_victory()
                _ti_phase('return_topdown' if cycle==1 else 'return_third_person')
            return
        if name!='L_NavigationPlayground':return
        hero=unreal.GameplayStatics.get_player_character(world,0)
        cam=pc.get_component_by_class(unreal.TGExplorationCameraComponent)
        nav=pc.get_component_by_class(unreal.TGClickNavigationComponent)
        if not hero or not cam or not nav:return
        if unreal.GameplayStatics.get_time_seconds(world)<0.8:return
        boom=hero.get_component_by_class(unreal.SpringArmComponent)
        p=hero.get_actor_location()
        if not _ti['samples'] or time.monotonic()-_ti['samples'][-1]['wall']>0.5:
            _ti['samples'].append({'wall':time.monotonic(),'phase':phase,'hero':[p.x,p.y,p.z],'speed':hero.get_velocity().length(),'active_move':nav.get_editor_property('bHasActiveMove')})
        if phase=='start':
            npcs=unreal.GameplayStatics.get_all_actors_of_class(world,_ti_npc_class)
            enemies=unreal.GameplayStatics.get_all_actors_of_class(world,_ti_enemy_class)
            _ti_check('recruiter_and_encounter_spawn',len(npcs)==1 and len(enemies)==1)
            body=next(c for c in npcs[0].get_components_by_class(unreal.SkeletalMeshComponent) if c.get_name().startswith('NPCMesh'))
            _ti_check('recruiter_has_visible_placeholder_body',body.get_editor_property('skeletal_mesh_asset') is not None)
            _ti_check('playground_uses_exploration_initialization',isinstance(unreal.GameplayStatics.get_game_mode(world),unreal.JRPGExplorationGameMode))
            _ti_check('starts_without_exploration_debug_overlay',not _ti_widgetlib.get_all_widgets_of_class(world,unreal.JRPGPrototypeWidget,True))
            pc.set_control_rotation(unreal.Rotator(pitch=-19,yaw=31,roll=0));boom.set_editor_property('target_arm_length',345)
            pc.call_method('ToggleExplorationView')
            size=unreal.WidgetLayoutLibrary.get_viewport_size(world);pc.set_mouse_location(round(size.x*0.6),round(size.y*0.6))
            _ti_phase('configure_view')
        elif phase=='configure_view' and age>0.4:
            cam.zoom_camera(-2)
            _ti_check('orbit_before_travel_available',cam.begin_orbit())
            cam.rotate_camera(unreal.Vector2D(40,-10));cam.end_orbit()
            _ti['first_view']=_ti_view(cam)
            _ti_check('route_to_recruiter_accepted',nav.try_move_to_location(unreal.Vector(-1970,-1500,0))==unreal.TGClickMoveResult.ACCEPTED)
            _ti_phase('approach_recruiter')
        elif phase=='approach_recruiter':
            if not nav.get_editor_property('bHasActiveMove') and age>0.5:
                _ti_check('recruiter_overlap_populates_reference',pc.get_editor_property('CurrentRecruiter') is not None)
                # The E event's Key data pin is unused; invoke its bound handler with a default FKey.
                pc.call_method(_ti_open,(unreal.Key(),))
                _ti_phase('menu_open')
        elif phase=='menu_open' and age>0.4:
            menus=_ti_widgetlib.get_all_widgets_of_class(world,_ti_menu_class,True)
            _ti_check('e_opens_recruitment_menu',len(menus)==1 and menus[0].is_in_viewport())
            _ti_check('recruitment_menu_blocks_world_commands',nav.try_move_to_location(unreal.Vector(-2300,-1900,0))==unreal.TGClickMoveResult.UI_BLOCKED)
            desired=cam.get_editor_property('DesiredArmLength');cam.zoom_camera(1)
            _ti_check('recruitment_menu_blocks_camera',cam.get_editor_property('DesiredArmLength')==desired and not cam.begin_orbit())
            menus[0].call_method(_ti_close)
            _ti_phase('menu_closed')
        elif phase=='menu_closed' and age>0.4:
            _ti_check('closing_menu_restores_topdown_input',pc.get_editor_property('show_mouse_cursor') and not nav.get_editor_property('bUIBlocked') and cam.get_editor_property('bTopDownCameraEnabled'))
            _ti_check('route_to_real_encounter_accepted',nav.try_move_to_location(unreal.Vector(1350,-1800,0))==unreal.TGClickMoveResult.ACCEPTED)
            _ti_phase('approach_encounter')
        elif phase=='return_topdown':
            view=_ti_view(cam);expected=_ti['first_view']
            _ti_check('victory_records_placed_encounter',gi.is_defeated(unreal.Name('Navigation_Playground_Encounter_01')))
            _ti_check('defeated_encounter_removed',len(unreal.GameplayStatics.get_all_actors_of_class(world,_ti_enemy_class))==0)
            _ti_check('recruiter_still_present',len(unreal.GameplayStatics.get_all_actors_of_class(world,_ti_npc_class))==1)
            saved=unreal.Vector(*_ti['saved_return_1']);_ti['first_return_position_error']=(p-saved).length()
            _ti_check('traveller_position_restored_exactly',_ti['first_return_position_error']<1)
            _ti_check('topdown_mode_restored',view['topdown'] and pc.get_editor_property('IsTopDownView'))
            _ti_check('topdown_orbit_restored',_ti_same(view['top_rotation'],expected['top_rotation']))
            _ti_check('topdown_zoom_restored',abs(view['top_arm']-expected['top_arm'])<0.1 and abs(boom.get_editor_property('target_arm_length')-expected['top_arm'])<0.1)
            _ti_check('cursor_and_look_lock_restored',pc.get_editor_property('show_mouse_cursor') and pc.is_look_input_ignored())
            _ti_check('old_route_and_drag_do_not_resume',not nav.get_editor_property('bHasActiveMove') and not cam.get_editor_property('bOrbiting') and hero.get_velocity().length()<5)
            pc.call_method('ToggleExplorationView')
            rot=pc.get_control_rotation()
            _ti_check('v_restores_saved_third_person_after_travel',not pc.is_look_input_ignored() and abs(boom.get_editor_property('target_arm_length')-345)<0.1 and _ti_same([rot.pitch,rot.yaw,rot.roll],[-19,31,0]))
            pc.set_control_rotation(unreal.Rotator(pitch=-11,yaw=123,roll=0));boom.set_editor_property('target_arm_length',385)
            _ti['second_view']=_ti_view(cam)
            _ti_check('second_encounter_starts_from_third_person',gi.begin_encounter(unreal.Name('Navigation_Camera_ThirdPerson_Validation'),hero))
            _ti_phase('second_departure')
        elif phase=='return_third_person':
            view=_ti_view(cam);expected=_ti['second_view']
            saved=unreal.Vector(*_ti['saved_return_2'])
            _ti_check('second_position_restored',(p-saved).length()<1)
            _ti_check('third_person_mode_restored',not view['topdown'] and not pc.get_editor_property('IsTopDownView') and not pc.get_editor_property('show_mouse_cursor') and not pc.is_look_input_ignored())
            rot=pc.get_control_rotation()
            _ti_check('third_person_angle_and_distance_restored',_ti_same([rot.pitch,rot.yaw,rot.roll],[-11,123,0]) and abs(boom.get_editor_property('target_arm_length')-385)<0.1)
            _ti_check('third_person_manual_controls_unlocked',not pc.is_move_input_ignored() and not nav.get_editor_property('bNavigationEnabled'))
            pc.call_method('ToggleExplorationView')
            view=_ti_view(cam)
            _ti_check('inactive_topdown_preferences_survive_second_travel',abs(view['top_arm']-expected['top_arm'])<0.1 and _ti_same(view['top_rotation'],expected['top_rotation']))
            _ti_check('movement_still_available_after_two_travels',nav.try_move_to_location(unreal.Vector(-2350,-1900,0))==unreal.TGClickMoveResult.ACCEPTED)
            _ti_phase('post_return_movement')
        elif phase=='post_return_movement' and age>0.5:
            _ti_check('hero_actually_moves_after_return',nav.get_editor_property('bHasActiveMove') and hero.get_velocity().length()>100)
            nav.cancel_click_movement()
            _ti_finish();return
    except Exception:_ti_finish(traceback.format_exc())

_ti_handle=unreal.register_slate_post_tick_callback(_ti_tick)
levels.editor_request_begin_play()
print('Scheduled recruitment -> real encounter -> battle -> auto-victory -> return, then third-person travel.')
