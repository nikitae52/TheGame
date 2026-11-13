from pathlib import Path
import hashlib,json,shutil
root=Path('C:/Unreal projects/TheGame');work=root/'Content/UI/RecruitmentShop/_Review/Centering'
baseline={}
for folder in ['Content','Source','Config']:
    for p in (root/folder).rglob('*'):
        if not p.is_file() or '_Review' in p.parts:continue
        st=p.stat();r={'size':st.st_size,'mtime':st.st_mtime_ns}
        if folder!='Content' or root/'Content/UI' in p.parents:r['sha256']=hashlib.sha256(p.read_bytes()).hexdigest()
        baseline[p.relative_to(root).as_posix()]=r
(work/'baseline.json').write_text(json.dumps(baseline),encoding='utf-8')
shutil.copy2(root/'Content/UI/RecruitmentShop/WBP_RecruitmentShop.uasset',work/'WBP_RecruitmentShop.before')
s=(work.parent/'Refinement2/preview.py').read_text(encoding='utf-8').replace('/_Review/Refinement2','/_Review/Centering')
s=s.replace("screenshot('shop_1920x1080');advance('row0')","screenshot('shop_1920x1080');advance('reschange')")
s=s.replace('Native Hovered brushes rendered separately for all three rows','Layout checked at both resolutions; button styles unchanged')
(work/'preview.py').write_text(s,encoding='utf-8')
print('Fresh baseline and widget backup saved')
