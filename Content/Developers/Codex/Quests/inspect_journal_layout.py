import unreal
bp=unreal.load_asset('/Game/UI/QuestJournal/WBP_QuestJournal')
tree=next(o for o in unreal.ObjectIterator(unreal.WidgetTree) if o.get_outer()==bp)
for w in unreal.ObjectIterator(unreal.Widget):
    if w.get_outer()!=tree:continue
    name=unreal.Object.get_name(w)
    if any(s in name for s in ['Details','Objective','Description','Reward']):
        slot=w.slot
        print('JOURNAL_WIDGET',name,w.get_class().get_name(),'parent',unreal.Object.get_name(w.get_parent()) if w.get_parent() else None,'slot',slot.get_class().get_name() if slot else None)
        if isinstance(slot,unreal.VerticalBoxSlot):print('SLOT_SIZE',str(slot.get_editor_property('size')),'padding',str(slot.get_editor_property('padding')))
        if isinstance(w,unreal.SizeBox):print('SIZE_OVERRIDES',[(p,str(w.get_editor_property(p))) for p in ['height_override','width_override','min_desired_height','max_desired_height']])
        if isinstance(w,unreal.TextBlock):print('TEXT_PROPERTIES',name,[(p,str(w.get_editor_property(p))) for p in ['render_transform','line_height_percentage','wrap_text_at','min_desired_width','font']])
