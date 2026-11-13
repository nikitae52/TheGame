import json
from pathlib import Path
from PIL import Image,ImageDraw
work=Path('C:/Unreal projects/TheGame/Content/UI/RecruitmentShop/_Review')
d=json.loads((work/'source_inspection.json').read_text(encoding='utf-8'))
files=[]
for row in d['profile_textures']:
    p=Path(row['source'])
    if p.is_file() and '/Effects/' not in row['path']:files.append((row['path'].split('/')[-1].split('.')[0],p))
sheet=Image.new('RGB',(1000,((len(files)+3)//4)*330),(60,60,60));draw=ImageDraw.Draw(sheet)
for i,(name,p) in enumerate(files):
    im=Image.open(p).convert('RGBA');im.thumbnail((245,290));x=i%4*250;y=i//4*330
    sheet.paste(im,(x+(250-im.width)//2,y),im);draw.text((x,y+292),str(i)+' '+name[:25],font_size=12,fill='white')
sheet.save(work/'profile_contact_sheet.png')
for name in ['WBP_UnitProfileWindow','WBP_Spellbook']:
    for row in d[name]:
        if row['name'] in ['Btn_Close','Border_52','Input_Blocker']:
            print(name,row)
print('PROFILE_ART_INDEX',[(i,n,str(p)) for i,(n,p) in enumerate(files)])
