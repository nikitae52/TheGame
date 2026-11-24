from pathlib import Path
import zipfile,json,hashlib
root=Path(__file__).resolve().parents[4]
dest=root/'docs/rollback/before_save_load_2026-11-23.zip'
assert not dest.exists()
files=[p for p in (root/'Source/TheGame').rglob('*') if p.is_file()]
files += [root/'Content/Intro/UI/FantasyMenu/WBP_MainMenu.uasset']
manifest={'purpose':'Campaign and main menu before persistent save/load','files':{}}
with zipfile.ZipFile(dest,'x',zipfile.ZIP_DEFLATED) as z:
    for p in files:
        rel=p.relative_to(root).as_posix();data=p.read_bytes();z.writestr(rel,data)
        manifest['files'][rel]={'size':len(data),'sha256':hashlib.sha256(data).hexdigest()}
    z.writestr('manifest.json',json.dumps(manifest,indent=2))
with zipfile.ZipFile(dest) as z:assert z.testzip() is None
print('Save/load checkpoint:',len(files),'files')
