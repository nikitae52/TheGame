import unreal,json
from pathlib import Path
out=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()))/'Developers/Codex/ClickNavigation'
r={}
widgetlib=type(unreal.get_default_object(unreal.load_class(None,'/Script/UMG.WidgetBlueprintLibrary')))
layoutlib=type(unreal.get_default_object(unreal.load_class(None,'/Script/UMG.WidgetLayoutLibrary')))
slatelib=type(unreal.get_default_object(unreal.load_class(None,'/Script/UMG.SlateBlueprintLibrary')))
for cls,names in [(unreal.PlayerController,['set_mouse_location','project_world_location_to_screen','get_mouse_position']),
                  (widgetlib,['create']),
                  (layoutlib,['get_viewport_size','get_viewport_widget_geometry']),
                  (slatelib,['local_to_absolute','absolute_to_viewport','get_local_size']),
                  (unreal.Widget,['get_cached_geometry'])]:
    r[cls.__name__]={n:str(getattr(cls,n).__doc__) for n in names if hasattr(cls,n)}
bp=unreal.load_asset('/Game/Prototype/UI/WBP_RecruitmentMenu')
g=unreal.BlueprintGraphEditor.get_graph_editor_by_name(bp,'EventGraph')
event=next(n for n in g.list_all_nodes() if isinstance(n,unreal.K2Node_ComponentBoundEvent))
r['bound_event']={n:str(getattr(type(event),n).__doc__) for n in dir(type(event)) if any(s in n for s in ('event','function_name'))}
for prop in ('custom_function_name','component_property_name','delegate_property_name'):
    try:r[prop]=str(event.get_editor_property(prop))
    except Exception:pass
(out/'cursor_api.json').write_text(json.dumps(r,indent=2),encoding='utf-8')
print('Cursor and UMG test API written.')
print('Navigation test phase:',globals().get('_click_test',{}).get('phase'),'samples:',len(globals().get('_click_test',{}).get('samples',[])))
print('Latest navigation sample:',globals().get('_click_test',{}).get('samples',[None])[-1])
