from pathlib import Path
import json
import numpy as np
from PIL import Image
work=Path('C:/Unreal projects/TheGame/Content/UI/RecruitmentShop/_Review')
report={'passed':False,'resolutions':{},'button_style_changes':{}}
for width,height in [(1920,1080),(2560,1440)]:
    im=np.asarray(Image.open(work/f'shop_{width}x{height}.png').convert('RGB'))
    assert im.shape[:2]==(height,width),im.shape
    r,g,b=[im[:,:,i].astype(float) for i in range(3)]
    gold=(r>120)&(g>85)&(r>g*1.08)&(b<r*.7)
    yy,xx=np.where(gold);bounds=[int(xx.min()),int(yy.min()),int(xx.max()+1),int(yy.max()+1)]
    assert bounds[0]>width*.07 and bounds[2]<width*.94,bounds
    assert bounds[1]>height*.035 and bounds[3]<height*.96,bounds
    # Technical red outside the intentionally red close seal must be absent.
    red=(r>110)&(r>g*2.2)&(r>b*2.2)
    red[:int(height*.25),int(width*.79):]=False
    red_ratio=float(red.mean());assert red_ratio<.002,red_ratio
    report['resolutions'][f'{width}x{height}']={'gold_bounds':bounds,'normalized_bounds':[bounds[0]/width,bounds[1]/height,bounds[2]/width,bounds[3]/height],'technical_red_ratio':red_ratio}
normal=np.asarray(Image.open(work/'shop_1920x1080.png').convert('RGB')).astype(float)
for state in ['hovered','pressed','disabled']:
    im=np.asarray(Image.open(work/f'shop_{state}.png').convert('RGB')).astype(float)
    assert im.shape==normal.shape,(state,im.shape)
    report['button_style_changes'][state]={}
    factor=min(1920*.81/1356,1080*.87/819)
    ox=1920*.5-1356*factor/2;oy=1080*.495-819*factor/2
    for name,(x,y,w,h) in {'Decrease':(152,596,75,54),'Increase':(373,596,75,54),'Max':(483,596,120,54),'Recruit':(241,710,258,65),'Close':(1210,7,132,132)}.items():
        x0,y0,x1,y1=[int(v) for v in (ox+x*factor,oy+y*factor,ox+(x+w)*factor,oy+(y+h)*factor)]
        delta=float(np.abs(normal[y0:y1,x0:x1]-im[y0:y1,x0:x1]).mean())
        assert delta>.7,(state,name,delta)
        report['button_style_changes'][state][name]=delta
    # Captures must preserve layout and all pixels outside the stateful buttons.
    mask=np.ones(normal.shape[:2],dtype=bool)
    areas=[(152,596,75,54),(373,596,75,54),(483,596,120,54),(241,710,258,65),(1210,7,132,132)]
    areas += [(63,207+124*i,624,112) for i in range(3)]
    for x,y,w,h in areas:
        x0,y0,x1,y1=[int(v) for v in (ox+x*factor-5,oy+y*factor-5,ox+(x+w)*factor+5,oy+(y+h)*factor+5)]
        mask[max(0,y0):y1,max(0,x0):x1]=False
    outside_delta=float(np.abs(normal-im)[mask].mean())
    assert outside_delta<.4,(state,'Layout/static pixels changed',outside_delta)
    report['button_style_changes'][state]['unchanged_outside_buttons_mean_delta']=outside_delta
norms=[v['normalized_bounds'] for v in report['resolutions'].values()]
assert max(abs(a-b) for a,b in zip(*norms))<.003,norms
report['passed']=True
report['limitations']='Style brushes were rendered on disposable instances. Real mouse dispatch and world input are not tested or implemented.'
(work/'visual_audit.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
# Reference-versus-render comparison uses the same window crop and pixel scale.
ref=Image.open('C:/Users/User/OneDrive/Desktop/TheGame/UI/ShopUI/Шаблон.png').convert('RGB').crop((158,60,1516,874))
render=Image.open(work/'shop_1920x1080.png').convert('RGB')
render=render.crop((int(ox),int(oy),int(ox+1356*factor),int(oy+819*factor)))
ref.thumbnail((850,520));render.thumbnail((850,520))
sheet=Image.new('RGB',(1700,520),(25,29,35));sheet.paste(ref,(0,0));sheet.paste(render,(850,0));sheet.save(work/'reference_comparison.png')
print(json.dumps(report,indent=2))
