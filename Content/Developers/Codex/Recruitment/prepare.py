import unreal,json,hashlib,shutil
from pathlib import Path
root=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())).resolve()
out=root/'Content/Developers/Codex/Recruitment'
r={'playing':unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor(),
   'dirty_content':[p.get_path_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()],
   'dirty_maps':[p.get_path_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()],
   'hashes':{}}
assert not r['playing'] and not r['dirty_content'] and not r['dirty_maps'],r
for rel in ('Content/Prototype/NPC/BP_RecruiterNPC.uasset','Content/UI/RecruitmentShop/WBP_RecruitmentShop.uasset','Content/UI/RecruitmentShop/WBP_RecruitmentProfile.uasset','Content/UI/RecruitmentShop/WBP_RecruitmentUnitRow.uasset','Content/UI/OpenWorld/Army/WBP_HeroArmyPanel.uasset','Content/DT_HumanUnits.uasset'):
    r['hashes'][rel]=hashlib.sha256((root/rel).read_bytes()).hexdigest()
    if 'BP_RecruiterNPC' in rel and not (out/'BP_RecruiterNPC.uasset.before.bak').exists():shutil.copy2(root/rel,out/'BP_RecruiterNPC.uasset.before.bak')
(out/'before.json').write_text(json.dumps(r,indent=2),encoding='utf-8')
print(json.dumps(r))
