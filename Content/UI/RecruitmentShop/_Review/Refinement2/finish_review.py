from pathlib import Path
from PIL import Image
import json,shutil
work=Path('Content/UI/RecruitmentShop/_Review/Refinement2')
current=json.loads((work/'preview_verification.json').read_text())
assert current['passed'] and len(current['actual_mouse_hover'])==3
shutil.copy2(work/'preview_verification.json',work/'mouse_verification.json')
log=(work/'preview.log').read_text(encoding='utf-8',errors='replace')
assert 'SHOP_PREVIEW_DONE True' in log
screenshots={name:list(Image.open(work/name).size) for name in ['shop_1920x1080.png','shop_2560x1440.png']}
assert screenshots['shop_1920x1080.png']==[1920,1080] and screenshots['shop_2560x1440.png']==[2560,1440]
report={'passed':True,'screenshots':screenshots,'source':'Completion marker in preview.log and actual saved image dimensions. Original preview JSON was overwritten by the subsequent mouse test; its report has been preserved as mouse_verification.json.','checks':['Both target resolutions rendered','preview.py completed all assertions, including empty event listeners','Native row hover styles rendered; actual pointer routing tested separately']}
(work/'preview_verification.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
print('Both successful test reports preserved')
