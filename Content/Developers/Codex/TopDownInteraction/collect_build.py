"""Preserve this build report; remove generated diffs that were clean at task start."""
from pathlib import Path
import subprocess
import json
import sys

root = Path(__file__).resolve().parents[4]
assert root.name == 'FriendGame'
out = Path(__file__).resolve().parent
def git(*args):
    return subprocess.check_output(['git', '-c', 'filter.lfs.process=', '-c', 'filter.lfs.required=false', '-c', 'filter.lfs.clean=cat', *args], cwd=root)

raw = (root / (sys.argv[1] if len(sys.argv) > 1 else 'Saved/CameraAndPaceBuild.txt')).read_bytes()
report = raw.decode('utf-16') if raw.startswith((b'\xff\xfe', b'\xfe\xff')) else raw.decode('utf-8')
assert 'Result: Succeeded' in report
(out / (sys.argv[2] if len(sys.argv) > 2 else 'native_build.log')).write_text(report, encoding='utf-8')
changed = git('diff', '--name-only', '-z').decode('utf-8').split('\0')
paths = [p for p in changed if p.startswith(('tools/WorkspaceBuild/bin/', 'tools/WorkspaceBuild/obj/', 'docs/native_build'))]
for p in paths:
    dest = (root / p).resolve()
    assert dest.is_relative_to(root) and not dest.is_relative_to(root / '.git')
    original = git('show', 'HEAD:' + p)
    assert not original.startswith(b'version https://git-lfs.github.com/spec/v1')
    dest.write_bytes(original)
print(json.dumps({'restored_generated_outputs': paths}))
