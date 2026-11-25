"""Restore exactly the named test files, preserving any pre-existing player saves."""
import unreal,json,base64
from pathlib import Path
assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
root=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())).resolve()
folder=(root/'Saved/SaveGames/Campaign').resolve()
assert folder.is_relative_to(root)
backup=root/'Content/Developers/Codex/SaveLoad/slot_baseline.json'
if backup.exists():
    entries=json.loads(backup.read_text(encoding='utf-8'))
    allowed={'QA_Roundtrip','QA_Backup','QA_Corrupt','QA_Completed','Manual1','Quick'}
    for name,data in entries.items():
        assert name in {'FG_'+s+'.sav'+suffix for s in allowed for suffix in ['', '.bak','.tmp']}
        path=(folder/name).resolve();assert path.parent==folder
        if data is None:
            if path.is_dir():path.rmdir()
            elif path.exists():path.unlink()
        else:path.write_bytes(base64.b64decode(data))
    backup.replace(backup.with_name('last_slot_baseline.json'))
print('Only test slot files restored to their previous state.')
