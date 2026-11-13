from pathlib import Path
base=Path('Content/UI/RecruitmentShop/_Review')
code=(base/'Centering/prepare.py').read_text(encoding='utf-8').replace('/_Review/Centering','/_Review/ProfileFit')
exec(compile(code,'prepare_baseline','exec'))
review=(base/'Centering/review.py').read_text(encoding='utf-8').replace('/_Review/Centering','/_Review/ProfileFit')
review=review.replace("crop((250,297,435,718)).resize((555,1263)).save(work/'portrait_spacing.png')", "crop((995,70,1740,1005)).save(work/'profile_edges.png')")
(base/'ProfileFit/review.py').write_text(review,encoding='utf-8')
