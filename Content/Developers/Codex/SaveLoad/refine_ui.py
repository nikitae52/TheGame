"""Make slot text use the whole row and keep all four rows equally tall."""
import unreal
assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
bp=unreal.load_asset('/Game/Prototype/UI/Save/WBP_SaveLoadMenu')
tree=unreal.TGWidgetEditingLibrary.get_designer_tree(bp)
widgets={w.get_name():w for w in unreal.ObjectIterator(unreal.Widget) if w.get_outer()==tree}
for suffix in ['Slot1','Slot2','Slot3','Quick']:
    b=widgets['Btn_'+suffix];text=widgets['Text_'+suffix]
    b.get_content_slot().set_horizontal_alignment(unreal.HorizontalAlignment.H_ALIGN_FILL)
    b.get_content_slot().set_vertical_alignment(unreal.VerticalAlignment.V_ALIGN_FILL)
    b.get_content_slot().set_padding(unreal.Margin(14,8,14,8))
    text.set_editor_property('justification',unreal.TextJustify.CENTER);text.set_editor_property('wrap_text_at',0.0)
    font=text.get_editor_property('font');font.set_editor_property('size',16);text.set_font(font)
    size=unreal.SlateChildSize();size.set_editor_property('value',1);size.set_editor_property('size_rule',unreal.SlateSizeRule.FILL)
    b.slot.set_size(size)
unreal.BlueprintEditorLibrary.compile_blueprint(bp)
assert unreal.EditorAssetLibrary.save_loaded_asset(bp,False)
print('Four evenly sized save slots with full-width labels saved.')
