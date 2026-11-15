"""Restore only previously clean generated build files and logs rotated by UBT."""
from pathlib import Path
import subprocess,json
root=Path(__file__).resolve().parents[4]
assert root.name=='FriendGame' and (root/'.git').is_dir()
def git(*args):return subprocess.check_output(['git',*args],cwd=root)
generated=git('diff','--name-only','-z','--','tools/WorkspaceBuild/').decode('utf-8').split('\0')
paths=[p for p in generated if p.startswith(('tools/WorkspaceBuild/bin/','tools/WorkspaceBuild/obj/'))]
backups=git('ls-files','-z','--','docs/native_build-backup*.json','docs/native_build-backup*.log').decode('utf-8').split('\0')
paths.extend(p for p in backups if p and not (root/p).exists())
for p in paths:
    dest=(root/p).resolve()
    assert dest.is_relative_to(root) and not dest.is_relative_to(root/'.git')
    dest.parent.mkdir(parents=True,exist_ok=True)
    dest.write_bytes(git('show','HEAD:'+p))
print(json.dumps({'restored_generated_or_rotated_files':paths}))
