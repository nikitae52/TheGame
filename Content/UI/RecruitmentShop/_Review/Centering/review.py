from pathlib import Path
from PIL import Image
import hashlib,json
root=Path('C:/Unreal projects/TheGame');work=root/'Content/UI/RecruitmentShop/_Review/Centering'
baseline=json.loads((work/'baseline.json').read_text());changed=[];missing=[];added=[]
for rel,b in baseline.items():
    p=root/rel
    if not p.is_file():missing.append(rel);continue
    st=p.stat()
    differs=hashlib.sha256(p.read_bytes()).hexdigest()!=b['sha256'] if 'sha256' in b else st.st_size!=b['size'] or st.st_mtime_ns!=b['mtime']
    if differs:changed.append(rel)
for folder in ['Content','Source','Config']:
    for p in (root/folder).rglob('*'):
        if p.is_file() and '_Review' not in p.parts and p.relative_to(root).as_posix() not in baseline:added.append(p.relative_to(root).as_posix())
assert changed==['Content/UI/RecruitmentShop/WBP_RecruitmentShop.uasset'],changed
assert not missing and not added,(missing,added)
for name,size in [('shop_1920x1080.png',(1920,1080)),('shop_2560x1440.png',(2560,1440))]:
    assert Image.open(work/name).size==size
Image.open(work/'shop_1920x1080.png').crop((250,297,435,718)).resize((555,1263)).save(work/'portrait_spacing.png')
assert json.loads((work/'preview_verification.json').read_text())['passed']
report={'passed':True,'changed':changed,'new_project_files':added,'missing':missing,'other_project_files_unchanged':True}
(work/'file_audit.json').write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))
