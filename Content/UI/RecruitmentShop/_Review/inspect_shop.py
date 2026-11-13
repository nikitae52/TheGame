import unreal, json
from pathlib import Path
work=Path(unreal.Paths.project_dir())/'Content/UI/RecruitmentShop/_Review'
report={}
for name in ['WBP_UnitProfileWindow','WBP_Spellbook']:
    bp=unreal.load_asset('/Game/UI/'+name)
    tree=unreal.find_object(bp,'WidgetTree')
    rows=[]
    for w in unreal.ObjectIterator(unreal.Widget):
        if not w.get_path_name().startswith(tree.get_path_name()+'.'):continue
        if not isinstance(w,unreal.Widget):continue
        row={'name':w.get_name(),'type':w.get_class().get_name()}
        for prop in ['brush','background','brush_color','widget_style','font','text','color_and_opacity','background_color','content_color_and_opacity','visibility']:
            try:row[prop]=str(w.get_editor_property(prop))
            except Exception:pass
        if isinstance(w,unreal.Image):
            resource=w.get_editor_property('brush').get_editor_property('resource_object')
            if resource:
                row['resource']=resource.get_path_name()
                if isinstance(resource,unreal.Texture2D):row['source']=resource.get_editor_property('asset_import_data').get_first_filename()
        slot=w.get_editor_property('slot')
        if isinstance(slot,unreal.CanvasPanelSlot):
            row['position']=str(slot.get_position());row['size']=str(slot.get_size());row['anchors']=str(slot.get_anchors())
        rows.append(row)
    report[name]=rows
report['profile_textures']=[]
for path in unreal.EditorAssetLibrary.list_assets('/Game/UI/UI_Images/ProfileUI'):
    a=unreal.load_asset(path)
    if isinstance(a,unreal.Texture2D):
        report['profile_textures'].append({'path':path,'source':a.get_editor_property('asset_import_data').get_first_filename()})
        if '/ProfileImages/' in path and any(s in path for s in ['2eyus','shphl']):
            task=unreal.AssetExportTask();task.set_editor_property('object',a)
            task.set_editor_property('filename',str(work/(a.get_name()+'.png')))
            task.set_editor_property('automated',True);task.set_editor_property('prompt',False)
            task.set_editor_property('exporter',unreal.TextureExporterPNG())
            print('EXPORT',unreal.Exporter.run_asset_export_task(task))
report['font']={}
for p in ['/Game/Intro/UI/FantasyMenu/FF_MenuSerif','/Game/Intro/UI/Fonts/FF_IntroRoboto_Font']:
    a=unreal.load_asset(p)
    if a:report['font'][p]=a.get_class().get_name()
(work/'source_inspection.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8')
print('SHOP_INSPECTION_DONE')
