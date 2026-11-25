"""Create the actual editable UMG hierarchy; runtime C++ does not construct this tree."""
import unreal

path = '/Game/Prototype/UI/ContextMenu/WBP_WorldContextMenu'
assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
assert not unreal.EditorAssetLibrary.does_asset_exist(path), 'Designer asset already exists'
factory = unreal.WidgetBlueprintFactory()
factory.set_editor_property('parent_class', unreal.TGWorldContextMenu.static_class())
bp = unreal.AssetToolsHelpers.get_asset_tools().create_asset('WBP_WorldContextMenu', '/Game/Prototype/UI/ContextMenu', unreal.WidgetBlueprint, factory)
assert bp
tree = unreal.TGWidgetEditingLibrary.get_designer_tree(bp)
assert tree

def struct(cls, **props):
    obj = cls()
    for name, value in props.items(): obj.set_editor_property(name, value)
    return obj
def widget(cls, name):
    obj = cls(outer=tree, name=name)
    unreal.TGWidgetEditingLibrary.set_designer_variable(obj, True)
    return obj
def label(name, value, size, color):
    obj = widget(unreal.TextBlock, name)
    obj.set_text(value)
    font = struct(unreal.SlateFontInfo, font_object=unreal.load_asset('/Engine/EngineFonts/Roboto'), typeface_font_name='Bold', size=size)
    obj.set_font(font)
    obj.set_color_and_opacity(struct(unreal.SlateColor, specified_color=color))
    return obj

root = widget(unreal.CanvasPanel, 'ContextRoot')
unreal.TGWidgetEditingLibrary.set_designer_root(tree, root)
dismiss = widget(unreal.Button, 'Btn_Dismiss')
empty = struct(unreal.SlateBrush, draw_as=unreal.SlateBrushDrawType.NO_DRAW_TYPE)
dismiss.set_style(struct(unreal.ButtonStyle, normal=empty, hovered=empty, pressed=empty, disabled=empty))
slot = root.add_child_to_canvas(dismiss)
slot.set_anchors(struct(unreal.Anchors, minimum=unreal.Vector2D(0,0), maximum=unreal.Vector2D(1,1)))
slot.set_offsets(unreal.Margin(0))

popup = widget(unreal.Border, 'Popup')
popup.set_brush_color(unreal.LinearColor(0.025,0.025,0.032,0.98))
popup.set_padding(unreal.Margin(6,6,6,6))
slot = root.add_child_to_canvas(popup)
slot.set_position(unreal.Vector2D(400,250))
slot.set_size(unreal.Vector2D(230,90))
column = widget(unreal.VerticalBox, 'MenuContent'); popup.set_content(column)
for suffix, caption in [('Recruit','Рекрутер'), ('Attack','Противник')]:
    title = label('Title_' + suffix, caption, 13, unreal.LinearColor(0.7,0.7,0.72,1))
    column.add_child_to_vertical_box(title).set_padding(unreal.Margin(8,3,8,8))
    if suffix == 'Attack': title.set_visibility(unreal.SlateVisibility.COLLAPSED)
for suffix, caption, color in [('Recruit','Нанять войска',unreal.LinearColor(0.3,0.23,0.09,1)), ('Attack','Атаковать',unreal.LinearColor(0.55,0.07,0.045,1))]:
    button = widget(unreal.Button, 'Btn_' + suffix)
    button.set_background_color(color)
    text = label('Text_' + suffix, caption, 15, unreal.LinearColor(1,0.94,0.8,1))
    button.set_content(text)
    column.add_child_to_vertical_box(button).set_size(struct(unreal.SlateChildSize, value=1.0, size_rule=unreal.SlateSizeRule.FILL))
    if suffix == 'Attack': button.set_visibility(unreal.SlateVisibility.COLLAPSED)

unreal.BlueprintEditorLibrary.compile_blueprint(bp)
cdo = unreal.get_default_object(bp.generated_class())
cdo.set_editor_property('bDesignerMenu', True)
unreal.BlueprintEditorLibrary.compile_blueprint(bp)
assert unreal.EditorAssetLibrary.save_loaded_asset(bp, False)
print('Saved editable Designer tree: Popup / title / recruit button / attack button / dismiss backdrop.')
