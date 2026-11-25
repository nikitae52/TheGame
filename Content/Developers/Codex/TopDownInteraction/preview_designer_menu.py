"""Visual smoke check after changing only Designer fonts/padding, with no C++ rebuild."""
import unreal
import time
import json
import traceback
from pathlib import Path
_pv_levels=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
assert not _pv_levels.is_in_play_in_editor()
_pv={'phase':0,'since':time.monotonic()}
_pv_out=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()))/'Developers/Codex/TopDownInteraction'
def _pv_tick(dt):
    try:
        world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
        if not world or unreal.GameplayStatics.get_time_seconds(world)<1.5:return
        pc=unreal.GameplayStatics.get_player_controller(world,0)
        hero=unreal.GameplayStatics.get_player_character(world,0)
        if not pc or not hero:return
        cam=pc.get_component_by_class(unreal.TGExplorationCameraComponent)
        age=time.monotonic()-_pv['since']
        if _pv['phase']==0:
            pc.call_method('ToggleExplorationView');hero.set_actor_location(unreal.Vector(-1930,-1500,60),False,True)
            _pv['phase']=1;_pv['since']=time.monotonic()
        elif _pv['phase']==1 and age>1:
            npc=unreal.GameplayStatics.get_all_actors_of_class(world,unreal.TGRecruiter)[0]
            point=unreal.GameplayStatics.project_world_to_screen(pc,npc.get_actor_location()+unreal.Vector(0,0,100),True)
            pc.set_mouse_location(round(point.x),round(point.y));_pv['phase']=2;_pv['since']=time.monotonic()
        elif _pv['phase']==2 and age>0.5:
            cam.begin_right_mouse_action();cam.end_right_mouse_action()
            menu=cam.get_context_menu();assert menu and menu.get_editor_property('bDesignerMenu')
            assert str(menu.call_method('GetActionText'))=='Нанять войска'
            _pv['phase']=3;_pv['since']=time.monotonic()
        elif _pv['phase']==3 and age>0.5:
            unreal.SystemLibrary.execute_console_command(world,'Shot showui',pc)
            _pv['phase']=4;_pv['since']=time.monotonic()
        elif _pv['phase']==4 and age>1:
            (_pv_out/'designer_visual_smoke.json').write_text(json.dumps({'passed':True,'mode':'Widget Blueprint','designer_only_style_change':True}),encoding='utf-8')
            unreal.unregister_slate_post_tick_callback(_pv_handle);_pv_levels.editor_request_end_play()
    except Exception:
        (_pv_out/'designer_visual_smoke.json').write_text(json.dumps({'passed':False,'error':traceback.format_exc()}),encoding='utf-8')
        unreal.unregister_slate_post_tick_callback(_pv_handle);_pv_levels.editor_request_end_play()
_pv_levels.editor_request_begin_play()
_pv_handle=unreal.register_slate_post_tick_callback(_pv_tick)
