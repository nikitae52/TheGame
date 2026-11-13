import unreal
from pathlib import Path
work=Path(unreal.Paths.project_dir())/'Content/UI/RecruitmentShop/_Review'
lines=[]
for cls in [unreal.UserWidget,unreal.NamedSlot,unreal.SystemLibrary]:
    lines.append(cls.__name__+' '+str([x for x in dir(cls) if any(t in x.lower() for t in ['slot','property'])]))
try:
    w=unreal.new_object(unreal.load_class(None,'/Game/UI/WBP_UnitProfileWindow.WBP_UnitProfileWindow_C'))
    w.set_editor_property('NamedSlotBindings',[],unreal.PropertyAccessChangeNotifyMode.NEVER)
    lines.append('NAMED_BINDING_OK '+str(w.get_editor_property('NamedSlotBindings')))
except Exception as e:lines.append('NAMED_BINDING_ERROR '+str(e))
try:
    f=unreal.new_object(unreal.Font)
    cf=f.get_editor_property('composite_font')
    lines.append('CF '+str(cf))
    cf.import_text('(DefaultTypeface=(Fonts=((Name="Regular",Font=(FontFaceAsset="/Script/Engine.FontFace\'/Game/Intro/UI/FantasyMenu/FF_MenuSerif.FF_MenuSerif\'")))))')
    f.set_editor_property('composite_font',cf)
    lines.append('FONT_OK '+str(f.get_editor_property('composite_font')))
except Exception as e:lines.append('FONT_ERROR '+str(e))
(work/'api_probe.txt').write_text('\n'.join(lines),encoding='utf-8')
print('SHOP_PROBE_DONE')
