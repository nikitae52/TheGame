from pathlib import Path
base=Path('Content/UI/RecruitmentShop/_Review');work=base/'Refinement2'
s=(base/'Fixes/preview.py').read_text(encoding='utf-8').replace('/_Review/Fixes','/_Review/Refinement2')
s=s.replace("screenshot('shop_1920x1080');advance('reschange')","screenshot('shop_1920x1080');advance('row0')")
s=s.replace('Two-resolution rendering only; actual mouse hover recorded separately in mouse_verification.json','Native Hovered brushes rendered separately for all three rows')
(work/'preview.py').write_text(s,encoding='utf-8')
m=(base/'Fixes/mouse_preview.py').read_text(encoding='utf-8').replace('/_Review/Fixes','/_Review/Refinement2')
m=m.replace("work/'preview_verification.json'", "work/'mouse_verification.json'")
m=m.replace("screenshot('shop_1920x1080')","screenshot('mouse_normal')")
m=m.replace("                unreal.SystemLibrary.execute_console_command(world,'r.SetRes 2560x1440w',pc);advance('normal1440')","                advance('finish')")
m=m.replace("'Rendered at 1920x1080 and 2560x1440'","'Physical mouse verification at 1920x1080; two resolutions rendered separately'")
(work/'mouse_preview.py').write_text(m,encoding='utf-8')
