from pathlib import Path
from PIL import Image
import hashlib,json
root=Path('C:/Unreal projects/TheGame');work=root/'Content/UI/RecruitmentShop/_Review/ArcherExample'
report=json.loads((work/'preview_verification.json').read_text())
assert report['passed'],report
for resolution,size in [('1920x1080',(1920,1080)),('2560x1440',(2560,1440))]:
    assert Image.open(work/('Recruitment_Archer_Selected_'+resolution+'.png')).size==size
before=json.loads((work/'asset_hashes_before.json').read_text())
changed=[rel for rel,digest in before.items() if hashlib.sha256((root/rel).read_bytes()).hexdigest()!=digest]
assert not changed,changed
(work/'asset_check.json').write_text(json.dumps({'passed':True,'shop_assets_unchanged':len(before),'changed':changed},indent=2))
print('Two screenshots verified; all shop assets unchanged')
