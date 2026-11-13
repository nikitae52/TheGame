from pathlib import Path
from PIL import Image
import numpy as np,json,hashlib
p=Path('Content/UI/RecruitmentShop/_Review/Fixes')
im=Image.open(p/'shop_1920x1080.png').convert('RGB')
im.crop((325,735,895,825)).resize((1140,180)).save(p/'detail_quantity.png')
im.crop((245,295,440,715)).resize((390,840)).save(p/'detail_portraits.png')
im.crop((320,115,925,180)).resize((1210,130)).save(p/'detail_ornaments.png')
im.crop((995,60,1745,1006)).save(p/'detail_profile_bounds.png')
arr=np.asarray(im).astype(int)
report={}
for i,u in enumerate(['Archer','CityGuard','Militia']):
    other=Image.open(p/('hover_'+u+'.png')).convert('RGB');a=np.asarray(other).astype(int)
    diff=np.max(np.abs(a-arr),axis=2)>5
    ys,xs=np.where(diff)
    report[u]={'difference_bounds':[int(xs.min()),int(ys.min()),int(xs.max()),int(ys.max())]}
    assert ys.min()>=300+142*i-5 and ys.max()<=432+142*i+5,(u,report[u])
    other.crop((245,295+142*i,985,438+142*i)).resize((1480,286)).save(p/('detail_hover_'+u+'.png'))
for res in ['1920x1080','2560x1440']:
    a=Image.open(p/('shop_'+res+'.png'));assert a.size==tuple(map(int,res.split('x')))
report['changed_project_assets']=['WBP_RecruitmentShop.uasset','WBP_RecruitmentUnitRow.uasset']
report['new_materials']=['M_RecruitmentRowHover','M_MiniPortrait_Archer','M_MiniPortrait_CityGuard','M_MiniPortrait_Militia']
report['passed']=True
(p/'review.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
print(json.dumps(report,indent=2))
