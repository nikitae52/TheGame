import unreal,json,time
from pathlib import Path
_buttons_level=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
assert not _buttons_level.is_in_play_in_editor()
_buttons_start=time.monotonic()
def _buttons_tick(dt):
    w=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
    if not w or unreal.GameplayStatics.get_time_seconds(w)<1:return
    pc=unreal.GameplayStatics.get_player_controller(w,0)
    hud=unreal.TGExplorationHUDLibrary.get_presenter(pc).get_open_world_hud()
    r={}
    for n in ('Btn_Map','Btn_Quests','Btn_Spellbook','Btn_Dig'):
        button=hud.get_editor_property(n);geo=button.get_paint_space_geometry()
        size=unreal.SlateLibrary.get_local_size(geo)
        absolute=unreal.SlateLibrary.local_to_absolute(geo,unreal.Vector2D(size.x/2,size.y/2))
        a,b=unreal.SlateLibrary.absolute_to_viewport(w,absolute)
        r[n]={'size':[size.x,size.y],'absolute':[absolute.x,absolute.y],'pixel':[a.x,a.y],'visibility':str(button.get_visibility())}
    r['viewport_size']=str(unreal.WidgetLayoutLibrary.get_viewport_size(w))
    r['all_buttons']=[]
    for button in unreal.ObjectIterator(unreal.Button):
        if button.get_world()!=w:continue
        geo=button.get_paint_space_geometry();size=unreal.SlateLibrary.get_local_size(geo)
        abspos=unreal.SlateLibrary.local_to_absolute(geo,unreal.Vector2D(size.x/2,size.y/2))
        a,b=unreal.SlateLibrary.absolute_to_viewport(w,abspos)
        r['all_buttons'].append({'path':button.get_path_name(),'parent':str(button.get_parent()),'size':[size.x,size.y],'pixel':[a.x,a.y]})
    Path(unreal.Paths.project_content_dir()+'Developers/Codex/HUDIntegration/buttons.json').write_text(json.dumps(r,indent=2),encoding='utf-8')
    unreal.unregister_slate_post_tick_callback(_buttons_handle)
    _buttons_level.editor_request_end_play()
_buttons_handle=unreal.register_slate_post_tick_callback(_buttons_tick)
_buttons_level.editor_request_begin_play()

