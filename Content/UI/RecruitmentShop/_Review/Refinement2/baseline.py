from pathlib import Path
import hashlib,json,shutil
root=Path('C:/Unreal projects/TheGame');work=root/'Content/UI/RecruitmentShop/_Review/Refinement2'
baseline={}
for folder in ['Content','Source','Config']:
    for p in (root/folder).rglob('*'):
        if not p.is_file() or '_Review' in p.parts:continue
        st=p.stat();row={'size':st.st_size,'mtime':st.st_mtime_ns}
        if folder!='Content' or root/'Content/UI' in p.parents:row['sha256']=hashlib.sha256(p.read_bytes()).hexdigest()
        baseline[p.relative_to(root).as_posix()]=row
(work/'baseline.json').write_text(json.dumps(baseline),encoding='utf-8')
for rel in ['WBP_RecruitmentShop','WBP_RecruitmentUnitRow','WBP_RecruitmentProfile','Materials/M_RecruitmentRowHover','Materials/M_MiniPortrait_Archer','Materials/M_MiniPortrait_CityGuard','Materials/M_MiniPortrait_Militia']:
    src=root/'Content/UI/RecruitmentShop'/(rel+'.uasset');shutil.copy2(src,work/(src.stem+'.before'))
print('Baseline and target backups saved')
