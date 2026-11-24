"""Capture exact pre-migration files, including uncommitted work from earlier tasks."""
from pathlib import Path
import hashlib
import json
import zipfile

root = Path(__file__).resolve().parents[4]
out = root / 'docs/rollback/context_menu_before_blueprint_2026-11-21.zip'
assert not out.exists(), 'Do not overwrite the pre-migration backup'
paths = [
    'Source/TheGame/Public/TGWorldContextMenu.h', 'Source/TheGame/Private/TGWorldContextMenu.cpp',
    'Source/TheGame/Public/TGExplorationCameraComponent.h', 'Source/TheGame/Private/TGExplorationCameraComponent.cpp',
    'Source/TheGame/Public/TGModalInputState.h', 'Source/TheGame/Private/TGModalInputState.cpp',
    'Content/ThirdPerson/Blueprints/BP_ThirdPersonPlayerController.uasset',
    'Content/Developers/Codex/TopDownInteraction/README.md',
    'Content/Developers/Codex/TopDownInteraction/context_menu_runtime.json',
]
out.parent.mkdir(parents=True, exist_ok=True)
manifest = {'purpose': 'Exact native-context-menu checkpoint before editable Blueprint migration', 'files': {}}
with zipfile.ZipFile(out, 'x', compression=zipfile.ZIP_DEFLATED) as archive:
    for name in paths:
        data = (root / name).read_bytes()
        manifest['files'][name] = {'sha256': hashlib.sha256(data).hexdigest(), 'size': len(data)}
        archive.writestr(name, data)
    archive.writestr('manifest.json', json.dumps(manifest, indent=2))
with zipfile.ZipFile(out) as archive:
    assert archive.testzip() is None
    for name, record in manifest['files'].items():
        assert hashlib.sha256(archive.read(name)).hexdigest() == record['sha256']
print(json.dumps({'backup': str(out), 'files': len(paths), 'integrity_verified': True}))
