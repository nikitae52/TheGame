import unreal
assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
bp=unreal.load_asset('/Game/Prototype/UI/ContextMenu/WBP_WorldContextMenu')
tree=unreal.TGWidgetEditingLibrary.get_designer_tree(bp)
for item in unreal.ObjectIterator(unreal.Widget):
    if item.get_outer()!=tree:continue
    name=unreal.Object.get_name(item)
    if name=='Popup':item.modify();item.set_padding(unreal.Margin(6,6,6,6))
    if name in ['Title_Recruit','Title_Attack','Text_Recruit','Text_Attack']:
        font=unreal.SlateFontInfo()
        font.set_editor_property('font_object',unreal.load_asset('/Engine/EngineFonts/Roboto'))
        font.set_editor_property('typeface_font_name','Bold')
        font.set_editor_property('size',13 if name.startswith('Title_') else 15)
        item.modify();item.set_font(font)
unreal.BlueprintEditorLibrary.compile_blueprint(bp)
assert unreal.EditorAssetLibrary.save_loaded_asset(bp,False)
print('Designer-only styling saved: matching font weight and four-sided padding; no C++ rebuild.')
