"""Read-only widget and source brush inspection inside Unreal."""
import unreal,json
from pathlib import Path
work=Path(unreal.Paths.project_dir())/'Content/UI/RecruitmentShop/_Review/Refinement2'
report={}
for path in ['/Game/UI/WBP_UnitProfileWindow','/Game/UI/RecruitmentShop/WBP_RecruitmentShop','/Game/UI/RecruitmentShop/WBP_RecruitmentUnitRow','/Game/UI/RecruitmentShop/WBP_RecruitmentProfile']:
    bp=unreal.load_asset(path);tree=unreal.find_object(bp,'WidgetTree');rows=[]
    for w in unreal.ObjectIterator(unreal.Widget):
        if w.get_outer()!=tree:continue
        n=w.get_name()
        if path.endswith('WBP_RecruitmentShop') and not any(t in n for t in ['MiniPortrait','Selection','UnitRow','RowContent']):continue
        r={'name':n,'class':w.get_class().get_name(),'parent':str(w.get_parent()),'visibility':str(w.get_visibility())}
        for prop in ['brush','background','widget_style','render_transform']:
            try:r[prop]=str(w.get_editor_property(prop))
            except:pass
        if isinstance(w,unreal.Image):
            b=w.get_editor_property('brush');o=b.get_editor_property('resource_object');r['resource']=o.get_path_name() if o else None
            r['color']=str(w.get_editor_property('color_and_opacity'));r['brush_size']=b.image_size.export_text()
        s=w.get_editor_property('slot')
        if isinstance(s,unreal.CanvasPanelSlot):r.update(position=str(s.get_position()),size=str(s.get_size()),z=s.get_z_order(),anchors=str(s.get_anchors()))
        elif s:
            r['slot']={}
            for key in ['padding','size','horizontal_alignment','vertical_alignment']:
                try:r['slot'][key]=str(s.get_editor_property(key))
                except:pass
        rows.append(r)
    report[path]=rows
(work/'inspection.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
for name in ['RowFrame','PortraitFrame']:
    tex=unreal.load_asset('/Game/UI/RecruitmentShop/Textures/T_Shop_'+name)
    task=unreal.AssetExportTask();task.object=tex;task.filename=str(work/(name+'.png'));task.automated=True;task.prompt=False;task.exporter=unreal.TextureExporterPNG()
    assert unreal.Exporter.run_asset_export_task(task)
print('INSPECTION_DONE')
