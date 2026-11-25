from pathlib import Path
import zipfile
import json
import hashlib
root=Path(__file__).resolve().parents[4]
archive_path=root/'docs/rollback/context_menu_before_blueprint_2026-11-21.zip'
with zipfile.ZipFile(archive_path) as z:
    entries={name:z.read(name) for name in z.namelist() if name!='manifest.json'}
    manifest=json.loads(z.read('manifest.json'))
name='Source/TheGame/TheGame.Build.cs'
assert name not in entries
entries[name]=(root/name).read_bytes()
manifest['files'][name]={'sha256':hashlib.sha256(entries[name]).hexdigest(),'size':len(entries[name])}
temporary=archive_path.with_suffix('.extended.zip')
assert not temporary.exists()
with zipfile.ZipFile(temporary,'x',compression=zipfile.ZIP_DEFLATED) as z:
    for path,data in entries.items(): z.writestr(path,data)
    z.writestr('manifest.json',json.dumps(manifest,indent=2))
with zipfile.ZipFile(temporary) as z:
    assert z.testzip() is None
    for name,item in manifest['files'].items(): assert hashlib.sha256(z.read(name)).hexdigest()==item['sha256']
temporary.replace(archive_path)
print('Verified checkpoint extended with the unchanged module build settings.')
