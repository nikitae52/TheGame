import unreal
asset=unreal.load_asset('/Game/Prototype/UI/ContextMenu/WBP_RecruiterContextMenu')
tree=next(o for o in unreal.ObjectIterator(unreal.WidgetTree) if o.get_outer()==asset)
button=next(o for o in unreal.ObjectIterator(unreal.Button) if o.get_outer()==tree and unreal.Object.get_name(o)=='Btn_Recruit')
delegate=button.get_editor_property('OnClicked')
print('DELEGATE_API',type(delegate),[n for n in dir(delegate) if not n.startswith('_')])
