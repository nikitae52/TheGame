from pathlib import Path
base=Path('Content/UI/RecruitmentShop/_Review')
code=(base/'Centering/prepare.py').read_text(encoding='utf-8').replace('/_Review/Centering','/_Review/CloseCorner')
exec(compile(code,'prepare_baseline','exec'))
review=(base/'Centering/review.py').read_text(encoding='utf-8').replace('/_Review/Centering','/_Review/CloseCorner')
review=review.replace("crop((250,297,435,718)).resize((555,1263)).save(work/'portrait_spacing.png')", "crop((1540,0,1830,250)).resize((870,750)).save(work/'close_corner.png')")
(base/'CloseCorner/review.py').write_text(review,encoding='utf-8')
