"""Editable Ukrainian save/load window and passive result message."""
import unreal,json
from pathlib import Path
assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()
tools=unreal.AssetToolsHelpers.get_asset_tools();folder='/Game/Prototype/UI/Save'
def struct(cls,**props):
    v=cls()
    for k,x in props.items():v.set_editor_property(k,x)
    return v
def create(name,parent):
    assert not unreal.EditorAssetLibrary.does_asset_exist(folder+'/'+name)
    factory=unreal.WidgetBlueprintFactory();factory.set_editor_property('parent_class',parent.static_class())
    return tools.create_asset(name,folder,unreal.WidgetBlueprint,factory)
def widget(cls,name):
    w=cls(outer=tree,name=name);unreal.TGWidgetEditingLibrary.set_designer_variable(w,True);return w
def text(name,value,size=18,color=None):
    w=widget(unreal.TextBlock,name);w.set_text(value);w.set_auto_wrap_text(True)
    w.set_font(struct(unreal.SlateFontInfo,font_object=unreal.load_asset('/Engine/EngineFonts/Roboto'),typeface_font_name='Regular',size=size))
    w.set_color_and_opacity(struct(unreal.SlateColor,specified_color=color or unreal.LinearColor(.96,.91,.79,1)));return w
def button(name,caption,box,label_name=None):
    b=widget(unreal.Button,name);b.set_background_color(unreal.LinearColor(.11,.17,.25,1))
    b.set_content(text(label_name or 'Text_'+name,caption,17));b.get_content_slot().set_padding(unreal.Margin(14,10,14,10))
    slot=box.add_child(b)
    if isinstance(slot,unreal.HorizontalBoxSlot):slot.set_size(struct(unreal.SlateChildSize,value=1,size_rule=unreal.SlateSizeRule.FILL))
    slot.set_padding(unreal.Margin(4,4,4,4));return b
def fill_canvas(slot,a,b):
    slot.set_anchors(struct(unreal.Anchors,minimum=unreal.Vector2D(*a),maximum=unreal.Vector2D(*b)));slot.set_offsets(unreal.Margin())
def compile_save(bp):
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    errors={g.get_name():[n.get_node_title() for n in unreal.BlueprintGraphEditor.get_graph_editor(g).list_nodes_with_errors()] for g in unreal.BlueprintEditorLibrary.list_graphs(bp)}
    assert not any(errors.values()),errors
    assert unreal.EditorAssetLibrary.save_loaded_asset(bp,False)

bp=create('WBP_SaveLoadMenu',unreal.TGSaveMenuWidget)
tree=unreal.TGWidgetEditingLibrary.get_designer_tree(bp)
root=widget(unreal.CanvasPanel,'SaveRoot');unreal.TGWidgetEditingLibrary.set_designer_root(tree,root)
shade=widget(unreal.Border,'Backdrop');shade.set_brush_color(unreal.LinearColor(0,0,0,.66));fill_canvas(root.add_child_to_canvas(shade),(0,0),(1,1))
fit=widget(unreal.ScaleBox,'WindowFit');fit.set_stretch(unreal.Stretch.SCALE_TO_FIT);fit.set_stretch_direction(unreal.StretchDirection.DOWN_ONLY)
fill_canvas(root.add_child_to_canvas(fit),(.12,.08),(.88,.92))
size=widget(unreal.SizeBox,'WindowSize');size.set_width_override(820);size.set_height_override(650);fit.set_content(size)
frame=widget(unreal.Border,'Frame');frame.set_brush_color(unreal.LinearColor(.63,.45,.17,1));frame.set_padding(unreal.Margin(2,2,2,2));size.set_content(frame)
panel=widget(unreal.Border,'Panel');panel.set_brush_color(unreal.LinearColor(.025,.04,.065,1));panel.set_padding(unreal.Margin(24,18,24,18));frame.set_content(panel)
column=widget(unreal.VerticalBox,'Content');panel.set_content(column)
column.add_child_to_vertical_box(text('Text_Title','Збереження та завантаження',28,unreal.LinearColor(1,.8,.4,1))).set_padding(unreal.Margin(4,0,4,10))
for i,name in enumerate(['1','2','3','Quick']):
    b=button('Btn_Quick' if name=='Quick' else 'Btn_Slot'+name,'Швидке збереження\nПорожній слот' if name=='Quick' else 'Ручне збереження '+name+'\nПорожній слот',column,'Text_Quick' if name=='Quick' else 'Text_Slot'+name)
    b.get_content_slot().set_horizontal_alignment(unreal.HorizontalAlignment.H_ALIGN_FILL)
    b.get_content_slot().set_vertical_alignment(unreal.VerticalAlignment.V_ALIGN_FILL)
    b.get_content_slot().set_padding(unreal.Margin(14,8,14,8))
    b.slot.set_size(struct(unreal.SlateChildSize,value=1,size_rule=unreal.SlateSizeRule.FILL))
    b.get_content().set_editor_property('justification',unreal.TextJustify.CENTER)
    font=b.get_content().get_editor_property('font');font.set_editor_property('size',16);b.get_content().set_font(font)
message_size=widget(unreal.SizeBox,'MessageSize');message_size.set_min_desired_height(55)
column.add_child_to_vertical_box(message_size).set_padding(unreal.Margin(4,8,4,8));message_size.set_content(text('Text_Message','Оберіть слот.',17))
actions=widget(unreal.HorizontalBox,'Actions');column.add_child_to_vertical_box(actions)
button('Btn_Save','Зберегти',actions);button('Btn_Load','Завантажити',actions)
footer=widget(unreal.HorizontalBox,'Footer');column.add_child_to_vertical_box(footer)
button('Btn_Close','Повернутися',footer);button('Btn_MainMenu','Головне меню',footer)

confirm=widget(unreal.Border,'ConfirmPanel');confirm.set_brush_color(unreal.LinearColor(.035,.05,.075,.99));confirm.set_padding(unreal.Margin(22,22,22,22));confirm.set_visibility(unreal.SlateVisibility.COLLAPSED)
cs=root.add_child_to_canvas(confirm);cs.set_anchors(struct(unreal.Anchors,minimum=unreal.Vector2D(.5,.5),maximum=unreal.Vector2D(.5,.5)));cs.set_alignment(unreal.Vector2D(.5,.5));cs.set_auto_size(True)
confirm_size=widget(unreal.SizeBox,'ConfirmWidth');confirm_size.set_width_override(530);confirm.set_content(confirm_size)
cv=widget(unreal.VerticalBox,'ConfirmContent');confirm_size.set_content(cv)
cv.add_child_to_vertical_box(text('Text_Confirm','Перезаписати збереження?',21)).set_padding(unreal.Margin(0,0,0,20))
buttons=widget(unreal.HorizontalBox,'ConfirmButtons');cv.add_child_to_vertical_box(buttons)
button('Btn_Confirm','Так',buttons);button('Btn_Cancel','Скасувати',buttons)
compile_save(bp)

status=create('WBP_SaveStatus',unreal.TGSaveStatusWidget)
tree=unreal.TGWidgetEditingLibrary.get_designer_tree(status)
root=widget(unreal.CanvasPanel,'StatusRoot');unreal.TGWidgetEditingLibrary.set_designer_root(tree,root)
box=widget(unreal.Border,'StatusPanel');box.set_brush_color(unreal.LinearColor(.025,.04,.065,.95));box.set_padding(unreal.Margin(18,12,18,12))
s=root.add_child_to_canvas(box);s.set_anchors(struct(unreal.Anchors,minimum=unreal.Vector2D(.5,.88),maximum=unreal.Vector2D(.5,.88)));s.set_alignment(unreal.Vector2D(.5,1));s.set_auto_size(True)
width=widget(unreal.SizeBox,'StatusWidth');width.set_width_override(470);box.set_content(width)
width.set_content(text('Text_Message','Гру збережено.',18))
compile_save(status)
print('Editable Ukrainian save/load menu and status widgets created.')
