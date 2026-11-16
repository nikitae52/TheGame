"""Remove build noise only for outputs known clean before this camera/pace task."""
from pathlib import Path
import subprocess,json
root=Path(__file__).resolve().parents[4]
assert root.name=='FriendGame'
def git(*args):return subprocess.check_output(['git',*args],cwd=root)
# These two generated files were already modified before the task: leave them alone.
preserve={'tools/WorkspaceBuild/obj/Debug/net10.0/WorkspaceBuild.AssemblyInfo.cs',
          'tools/WorkspaceBuild/obj/Debug/net10.0/WorkspaceBuild.AssemblyInfoInputs.cache'}
changed=git('diff','--name-only','-z','--','tools/WorkspaceBuild/').decode('utf-8').split('\0')
paths=[p for p in changed if p.startswith(('tools/WorkspaceBuild/bin/','tools/WorkspaceBuild/obj/')) and p not in preserve]
# JSON backup logs were clean before the build and may have been rotated away by UBT.
backups=git('ls-files','-z','--','docs/native_build-backup*.json').decode('utf-8').split('\0')
paths.extend(p for p in backups if p and not (root/p).exists())
for p in paths:
    dest=(root/p).resolve()
    assert dest.is_relative_to(root) and not dest.is_relative_to(root/'.git')
    dest.parent.mkdir(parents=True,exist_ok=True)
    dest.write_bytes(git('show','HEAD:'+p))
print(json.dumps({'restored_clean_generated_outputs':paths}))
