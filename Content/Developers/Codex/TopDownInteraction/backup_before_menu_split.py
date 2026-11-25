from pathlib import Path
import zipfile,json,hashlib
root=Path(__file__).resolve().parents[4]
dest=root/'docs/rollback/context_menu_before_split_2026-11-21.zip'
assert not dest.exists(), 'Do not overwrite the pre-split snapshot'
paths=['Content/Prototype/UI/ContextMenu/WBP_WorldContextMenu.uasset','Content/ThirdPerson/Blueprints/BP_ThirdPersonPlayerController.uasset','docs/CONTEXT_MENU_BLUEPRINT.md','Content/Developers/Codex/TopDownInteraction/README.md']
manifest={'purpose':'Combined editable context-menu checkpoint before separating Designers','files':{}}
dest.parent.mkdir(parents=True,exist_ok=True)
with zipfile.ZipFile(dest,'x',compression=zipfile.ZIP_DEFLATED) as z:
    for name in paths:
        data=(root/name).read_bytes();z.writestr(name,data)
        manifest['files'][name]={'size':len(data),'sha256':hashlib.sha256(data).hexdigest()}
    z.writestr('manifest.json',json.dumps(manifest,indent=2))
with zipfile.ZipFile(dest) as z:
    assert z.testzip() is None
    assert all(hashlib.sha256(z.read(n)).hexdigest()==v['sha256'] for n,v in manifest['files'].items())
print('Pre-split snapshot saved and verified:',dest)
