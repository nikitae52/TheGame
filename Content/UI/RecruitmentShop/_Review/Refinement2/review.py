from pathlib import Path
from PIL import Image
import hashlib,json
root=Path('C:/Unreal projects/TheGame');work=root/'Content/UI/RecruitmentShop/_Review/Refinement2'
normal=Image.open(work/'shop_1920x1080.png')
assert normal.size==(1920,1080)
assert Image.open(work/'shop_2560x1440.png').size==(2560,1440)
normal.crop((252,298,430,720)).resize((534,1266)).save(work/'portraits_detail.png')
normal.crop((1390,270,1640,645)).resize((750,1125)).save(work/'separators_detail.png')
hover=Image.open(work/'hover_CityGuard.png')
hover.crop((250,440,440,595)).resize((950,775)).save(work/'row_corner_detail.png')
base=json.loads((work/'baseline.json').read_text());changed=[];missing=[];new=[]
for rel,b in base.items():
    p=root/rel
    if not p.exists():missing.append(rel);continue
    st=p.stat()
    different=hashlib.sha256(p.read_bytes()).hexdigest()!=b['sha256'] if 'sha256' in b else (st.st_size!=b['size'] or st.st_mtime_ns!=b['mtime'])
    if different:changed.append(rel)
for directory in ['Content','Source','Config']:
    for p in (root/directory).rglob('*'):
        if not p.is_file() or '_Review' in p.parts:continue
        rel=p.relative_to(root).as_posix()
        if rel not in base:new.append(rel)
outside=[p for p in changed+new+missing if not p.startswith('Content/UI/RecruitmentShop/')]
report={'passed':not outside,'changed':changed,'new':new,'missing':missing,'outside_shop':outside,'baseline_files':len(base)}
(work/'file_audit.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
print(json.dumps(report,indent=2))
assert not outside, outside
