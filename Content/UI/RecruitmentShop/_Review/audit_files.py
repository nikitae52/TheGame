from pathlib import Path
import json,hashlib
root=Path('C:/Unreal projects/TheGame');shop=root/'Content/UI/RecruitmentShop';work=shop/'_Review'
baseline=json.loads((work/'baseline.json').read_text(encoding='utf-8'))
changes=[];missing=[];new_outside=[]
for rel,row in baseline.items():
    p=root/rel
    if not p.is_file():missing.append(rel);continue
    st=p.stat()
    if 'sha256' in row:
        if hashlib.sha256(p.read_bytes()).hexdigest()!=row['sha256']:changes.append(rel)
    elif st.st_size!=row['size'] or st.st_mtime_ns!=row['mtime']:changes.append(rel)
for folder in ['Content','Source','Config']:
    for p in (root/folder).rglob('*'):
        if not p.is_file() or shop in p.parents:continue
        if p.relative_to(root).as_posix() not in baseline:new_outside.append(p.relative_to(root).as_posix())
assets=sorted(p.relative_to(root).as_posix() for p in shop.rglob('*.uasset'))
allfiles=sorted(p.relative_to(root).as_posix() for p in shop.rglob('*') if p.is_file())
report={'passed':not(changes or missing or new_outside),'changed_existing_files':changes,'missing_existing_files':missing,'new_project_files_outside_shop':new_outside,'created_assets':assets,'all_created_files':allfiles,'baseline_file_count':len(baseline),'existing_ui_source_config_hashes_checked':sum('sha256' in r for r in baseline.values()),'notes':'Unreal may update disposable Saved/Intermediate/DDC caches; these are not gameplay/source/config changes.'}
(work/'file_audit.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
(shop/'CreatedFiles.txt').write_text('New project assets (relative to C:/Unreal projects/TheGame):\n'+'\n'.join(assets)+'\n\nAll authored/review files (including scripts, logs, screenshots, documentation):\n'+'\n'.join(allfiles)+'\n',encoding='utf-8-sig')
print(json.dumps(report,indent=2))
