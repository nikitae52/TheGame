import unreal,json
from pathlib import Path
work=Path(unreal.Paths.project_dir())/'Content/UI/RecruitmentShop/_Review/ArcherExample'
table=unreal.load_asset('/Game/DT_HumanUnits')
rows=json.loads(unreal.DataTableFunctionLibrary.export_data_table_to_json_string(table))
candidates=[r for r in rows if 'archer' in (str(r.get('Name',''))+' '+str(r.get('UnitName',''))).lower()]
(work/'archer_rows.json').write_text(json.dumps(candidates,ensure_ascii=False,indent=2),encoding='utf-8')
print('ARCHER_ROWS',[(r.get('Name'),r.get('UnitName'),r.get('UnitPortrait')) for r in candidates])
for row in candidates:
    portrait=row.get('UnitPortrait','')
    if not portrait or portrait=='None':continue
    texture=unreal.load_asset(portrait.split("'")[1] if "'" in portrait else portrait)
    if not isinstance(texture,unreal.Texture2D):continue
    task=unreal.AssetExportTask();task.object=texture;task.filename=str(work/(row['Name']+'_portrait.png'));task.automated=True;task.prompt=False;task.exporter=unreal.TextureExporterPNG()
    assert unreal.Exporter.run_asset_export_task(task)
