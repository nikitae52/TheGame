"""Create the independent non-interactive notification Designer and Ukrainian short titles."""
import unreal,json
from pathlib import Path
assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()
tools=unreal.AssetToolsHelpers.get_asset_tools();path='/Game/Prototype/UI/Quests'
assert not unreal.EditorAssetLibrary.does_asset_exist(path+'/WBP_QuestNotification')
factory=unreal.WidgetBlueprintFactory();factory.set_editor_property('parent_class',unreal.TGQuestNotificationWidget.static_class())
bp=tools.create_asset('WBP_QuestNotification',path,unreal.WidgetBlueprint,factory)
tree=unreal.TGWidgetEditingLibrary.get_designer_tree(bp)
def struct(cls,**props):
    obj=cls()
    for k,v in props.items():obj.set_editor_property(k,v)
    return obj
def widget(cls,name):
    w=cls(outer=tree,name=name);unreal.TGWidgetEditingLibrary.set_designer_variable(w,True);return w
def text(name,value,size,color):
    w=widget(unreal.TextBlock,name);w.set_text(value);w.set_auto_wrap_text(True)
    w.set_font(struct(unreal.SlateFontInfo,font_object=unreal.load_asset('/Engine/EngineFonts/Roboto'),typeface_font_name='Regular',size=size))
    w.set_color_and_opacity(struct(unreal.SlateColor,specified_color=color));return w
root=widget(unreal.CanvasPanel,'NotificationRoot');unreal.TGWidgetEditingLibrary.set_designer_root(tree,root)
size=widget(unreal.SizeBox,'NoticeWidth');size.set_width_override(540)
slot=root.add_child_to_canvas(size)
slot.set_anchors(struct(unreal.Anchors,minimum=unreal.Vector2D(.5,0),maximum=unreal.Vector2D(.5,0)))
slot.set_alignment(unreal.Vector2D(.5,0));slot.set_position(unreal.Vector2D(0,44));slot.set_auto_size(True)
frame=widget(unreal.Border,'NoticeFrame');frame.set_brush_color(unreal.LinearColor(.68,.49,.19,.95));frame.set_padding(unreal.Margin(2,2,2,2));size.set_content(frame)
panel=widget(unreal.Border,'NoticePanel');panel.set_brush_color(unreal.LinearColor(.025,.04,.065,.96));panel.set_padding(unreal.Margin(20,14,20,14));frame.set_content(panel)
column=widget(unreal.VerticalBox,'NoticeContent');panel.set_content(column)
column.add_child_to_vertical_box(text('Text_Status','Завдання виконано',15,unreal.LinearColor(1,.77,.36,1))).set_padding(unreal.Margin(0,0,0,4))
column.add_child_to_vertical_box(text('Text_Title','Безпечні дороги',23,unreal.LinearColor(1,.95,.82,1))).set_padding(unreal.Margin(0,0,0,5))
column.add_child_to_vertical_box(text('Text_Detail','+750 золота',17,unreal.LinearColor(.83,.88,.82,1)))
unreal.BlueprintEditorLibrary.compile_blueprint(bp)
errors={g.get_name():[n.get_node_title() for n in unreal.BlueprintGraphEditor.get_graph_editor(g).list_nodes_with_errors()] for g in unreal.BlueprintEditorLibrary.list_graphs(bp)}
assert not any(errors.values()),errors
assert unreal.EditorAssetLibrary.save_loaded_asset(bp,False)
for name,title in [('DA_Quest_ClearPatrols','Безпечні дороги'),('DA_Quest_VillagerTreasure','Забутий сховок')]:
    quest=unreal.load_asset('/Game/Prototype/Quests/'+name);quest.modify();quest.set_editor_property('NotificationTitle',title)
    assert unreal.EditorAssetLibrary.save_loaded_asset(quest,False)
out=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()))/'Developers/Codex/QuestNotifications'
(out/'assets.json').write_text(json.dumps({'widget':bp.get_path_name(),'duration':5,'width':540,'language':'uk','blueprint_errors':errors},indent=2),encoding='utf-8')
print('Ukrainian quest notification Designer created.')
