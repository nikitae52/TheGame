from pathlib import Path
from PIL import Image,ImageDraw
import json,hashlib
root=Path('C:/Unreal projects/TheGame')
work=root/'Content/UI/RecruitmentShop/_Review'
baseline={}
for folder in ['Content','Source','Config']:
    for p in (root/folder).rglob('*'):
        if not p.is_file() or root/'Content/UI/RecruitmentShop' in p.parents:continue
        st=p.stat(); row={'size':st.st_size,'mtime':st.st_mtime_ns}
        if folder!='Content' or root/'Content/UI' in p.parents:row['sha256']=hashlib.sha256(p.read_bytes()).hexdigest()
        baseline[p.relative_to(root).as_posix()]=row
(work/'baseline.json').write_text(json.dumps(baseline,indent=2),encoding='utf-8')
art=Path('C:/Users/User/OneDrive/Desktop/TheGame/UI/ShopUI')
files=[p for p in art.glob('*.png') if p.name.startswith('WBG_')]+[p for p in art.glob('*.png') if any(s in p.name for s in ['Елітний','Портрет','Пошрамований'])]
sheet=Image.new('RGB',(1000,((len(files)+3)//4)*210),(70,70,70));draw=ImageDraw.Draw(sheet)
info=[]
for i,p in enumerate(files):
    im=Image.open(p).convert('RGBA');alpha=im.getchannel('A');box=alpha.getbbox()
    info.append({'name':p.name,'size':im.size,'alpha_range':alpha.getextrema(),'alpha_bbox':box})
    preview=im.copy();preview.thumbnail((230,165));x=(i%4)*250;y=(i//4)*210
    sheet.paste(preview,(x+(250-preview.width)//2,y),preview)
    draw.text((x+4,y+166),str(i)+' '+p.stem[4:28],font_size=12,fill='white')
sheet.save(work/'source_contact_sheet.png')
(work/'source_images.json').write_text(json.dumps(info,ensure_ascii=False,indent=2),encoding='utf-8')
print(json.dumps(info,ensure_ascii=False))
