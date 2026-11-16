"""Read-only unit-data/UI baseline before connecting campaign state."""
import unreal,json,hashlib
from pathlib import Path
root=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())).resolve()
out=root/'Content/Developers/Codex/HeroState'
table=unreal.load_asset('/Game/DT_HumanUnits')
rows=json.loads(unreal.DataTableFunctionLibrary.export_data_table_to_json_string(table))
r={'playing':unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor(),
   'dirty_content':[p.get_path_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()],
   'dirty_maps':[p.get_path_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()],
   'unit_rows':[{k:row.get(k) for k in ('Name','UnitName','Leadership','MaxHealth','UnitPortrait')} for row in rows],
   'asset_hashes':{}}
for rel in ('Content/DT_HumanUnits.uasset','Content/UI/OpenWorld/Army/WBP_HeroArmyPanel.uasset','Content/UI/OpenWorld/Army/WBP_ArmyUnitSlot.uasset','Content/UI/RecruitmentShop/WBP_RecruitmentShop.uasset'):
    r['asset_hashes'][rel]=hashlib.sha256((root/rel).read_bytes()).hexdigest()
(out/'before.json').write_text(json.dumps(r,indent=2),encoding='utf-8')
assert not r['playing'] and not r['dirty_content'] and not r['dirty_maps'],r
print(json.dumps(r['unit_rows']))
