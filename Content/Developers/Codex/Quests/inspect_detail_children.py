import unreal
bp=unreal.load_asset('/Game/UI/QuestJournal/WBP_QuestJournal')
tree=next(t for t in unreal.ObjectIterator(unreal.WidgetTree) if t.get_outer()==bp)
box=next(w for w in unreal.ObjectIterator(unreal.VerticalBox) if w.get_outer()==tree and unreal.Object.get_name(w)=='Details_Content')
for w in box.get_all_children():
    print('DETAIL_CHILD',unreal.Object.get_name(w),w.get_class().get_name(),'padding',str(w.slot.get_editor_property('padding')))
    if isinstance(w,unreal.Spacer):print('SPACER',str(w.get_editor_property('size')))
    if isinstance(w,unreal.SizeBox):print('SIZE_BOX',w.get_editor_property('height_override'))
