from pathlib import Path
import zipfile,json,hashlib
root=Path(__file__).resolve().parents[4]
dest=root/'docs/rollback/before_dialogue_2026-11-21.zip'
paths=['Content/Prototype/UI/ContextMenu/WBP_RecruiterContextMenu.uasset','Content/Prototype/NPC/BP_RecruiterNPC.uasset']
for name in ['TGRecruiter.h','TGExplorationHUDSubsystem.h','TGClickNavigationComponent.h','TGExplorationCameraComponent.h']:
    paths.append('Source/TheGame/Public/'+name)
for name in ['TGExplorationHUDSubsystem.cpp','TGClickNavigationComponent.cpp','TGExplorationCameraComponent.cpp']:
    paths.append('Source/TheGame/Private/'+name)
assert not dest.exists()
manifest={'purpose':'Working state before first dialogue prototype','files':{}}
with zipfile.ZipFile(dest,'x',zipfile.ZIP_DEFLATED) as z:
    for p in paths:
        data=(root/p).read_bytes();z.writestr(p,data)
        manifest['files'][p]={'sha256':hashlib.sha256(data).hexdigest(),'size':len(data)}
    z.writestr('manifest.json',json.dumps(manifest,indent=2))
with zipfile.ZipFile(dest) as z:assert z.testzip() is None
print('Dialogue checkpoint:',dest)
