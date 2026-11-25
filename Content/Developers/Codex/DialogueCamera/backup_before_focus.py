from pathlib import Path
import zipfile,json,hashlib
root=Path(__file__).resolve().parents[4]
dest=root/'docs/rollback/before_dialogue_camera_2026-11-21.zip'
assert not dest.exists()
paths=['Source/TheGame/Public/TGExplorationCameraComponent.h','Source/TheGame/Private/TGExplorationCameraComponent.cpp','Source/TheGame/Public/TGExplorationHUDSubsystem.h','Source/TheGame/Private/TGExplorationHUDSubsystem.cpp','Content/Prototype/UI/Dialogue/WBP_Dialogue.uasset','Content/UI/RecruitmentShop/WBP_RecruitmentShop.uasset','docs/DIALOGUE_SYSTEM.md']
m={'purpose':'Before matched dialogue/shop layout and collision-aware dialogue camera','files':{}}
with zipfile.ZipFile(dest,'x',zipfile.ZIP_DEFLATED) as z:
    for p in paths:
        data=(root/p).read_bytes();z.writestr(p,data)
        m['files'][p]={'sha256':hashlib.sha256(data).hexdigest(),'size':len(data)}
    z.writestr('manifest.json',json.dumps(m,indent=2))
with zipfile.ZipFile(dest) as z:
    assert z.testzip() is None
    assert all(hashlib.sha256(z.read(n)).hexdigest()==v['sha256'] for n,v in m['files'].items())
print('Dialogue camera checkpoint saved and verified')
