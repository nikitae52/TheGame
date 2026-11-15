"""Exercise the real cursor trace, Slate UI hit testing and modal journal stop."""
import unreal,time,json,traceback
from pathlib import Path
out=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()))/'Developers/Codex/ClickNavigation'
levels=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
assert not levels.is_in_play_in_editor()
_cu={'started':time.monotonic(),'phase':0,'checks':{}}
_cu_handle=None
_cu_menu=None
_cu_menu_class=unreal.EditorAssetLibrary.load_blueprint_class('/Game/Prototype/UI/WBP_RecruitmentMenu')
assert _cu_menu_class
_cu_widgetlib=unreal.get_default_object(unreal.load_class(None,'/Script/UMG.WidgetBlueprintLibrary'))
_cu_journal=unreal.get_default_object(unreal.load_class(None,'/Script/TheGame.TGQuestJournalLibrary'))

def _cu_check(name,value):
    _cu['checks'][name]=bool(value)
    assert value,name

def _cu_end(error=None):
    global _cu_menu
    if _cu_menu:_cu_menu.remove_from_parent();_cu_menu=None
    if error:_cu['error']=error
    _cu['passed']=not error and all(_cu['checks'].values())
    (out/'cursor_ui_runtime.json').write_text(json.dumps(_cu,indent=2),encoding='utf-8')
    unreal.unregister_slate_post_tick_callback(_cu_handle)
    levels.editor_request_end_play()
    print('CLICK_CURSOR_UI_RUNTIME:',_cu['passed'],json.dumps(_cu['checks']))

def _cu_tick(dt):
    global _cu_menu
    try:
        world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
        if not world:
            if time.monotonic()-_cu['started']>45:raise RuntimeError('No PIE world')
            return
        pc=unreal.GameplayStatics.get_player_controller(world,0)
        hero=unreal.GameplayStatics.get_player_character(world,0)
        if not pc or not hero:return
        nav=pc.get_component_by_class(unreal.TGClickNavigationComponent)
        now=unreal.GameplayStatics.get_time_seconds(world)
        if now-_cu.get('last',0)<0.7:return
        _cu['last']=now
        phase=_cu['phase']
        if phase==0:
            pc.call_method('ToggleExplorationView')
            _cu['phase']=1;return
        if phase==1:
            point=pc.project_world_location_to_screen(unreal.Vector(-2200,-1700,0))
            size=unreal.WidgetLayoutLibrary.get_viewport_size(world)
            _cu['viewport']=[size.x,size.y]
            _cu_check('test_goal_visible_in_viewport',point and 0<point.x<size.x and 0<point.y<size.y)
            _cu['projected_goal']=[point.x,point.y]
            pc.set_mouse_location(round(point.x),round(point.y))
        elif phase==2:
            result=nav.try_move_to_cursor()
            _cu['world_click_result']=str(result)
            _cu['mouse_position']=pc.get_mouse_position()
            _cu_check('cursor_trace_accepts_reachable_ground',result==unreal.TGClickMoveResult.ACCEPTED)
            goal=nav.get_editor_property('CurrentDestination')
            _cu['cursor_goal']=[goal.x,goal.y,goal.z]
            _cu_check('cursor_goal_matches_clicked_ground',((goal.x+2200)**2+(goal.y+1700)**2)**0.5<15)
            nav.cancel_click_movement()
            _cu_menu=_cu_widgetlib.call_method('Create',(world,_cu_menu_class,pc))
            assert _cu_menu
            _cu_menu.add_to_viewport(500)
            size=unreal.WidgetLayoutLibrary.get_viewport_size(world)
            pc.set_mouse_location(round(size.x/2),round(size.y/2))
        elif phase==3:
            result=nav.try_move_to_cursor()
            _cu['overlay_click_result']=str(result)
            _cu_check('umg_hit_test_blocks_world_click',result==unreal.TGClickMoveResult.UI_BLOCKED and not nav.get_editor_property('bHasActiveMove'))
            _cu_menu.remove_from_parent();_cu_menu=None
            _cu_check('route_before_journal_accepted',nav.try_move_to_location(unreal.Vector(-1800,200,0))==unreal.TGClickMoveResult.ACCEPTED)
            journal=_cu_journal.call_method('OpenJournal',(pc,))
            _cu_check('journal_opens',journal is not None)
        elif phase==4:
            _cu_check('modal_journal_stops_navigation',not nav.get_editor_property('bHasActiveMove') and hero.get_velocity().length()<5)
            _cu_check('modal_journal_rejects_commands',nav.try_move_to_location(unreal.Vector(-1800,200,0))==unreal.TGClickMoveResult.UI_BLOCKED)
            _cu_journal.call_method('CloseJournal',(pc,))
        elif phase==5:
            _cu_check('journal_close_restores_navigation',nav.try_move_to_location(unreal.Vector(-1800,200,0))==unreal.TGClickMoveResult.ACCEPTED)
            nav.cancel_click_movement()
            pc.call_method('ToggleExplorationView')
            _cu_end();return
        _cu['phase']+=1
    except Exception:_cu_end(traceback.format_exc())

_cu_handle=unreal.register_slate_post_tick_callback(_cu_tick)
levels.editor_request_begin_play()
print('Scheduled cursor projection / UI overlay / modal journal checks.')
