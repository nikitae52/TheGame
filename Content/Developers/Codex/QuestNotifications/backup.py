from pathlib import Path
import zipfile,json,hashlib
root=Path(__file__).resolve().parents[4]
dest=root/'docs/rollback/before_quest_notifications_2026-11-23.zip'
paths=['Source/TheGame/Public/TGQuest.h','Source/TheGame/Private/TGQuest.cpp','Content/Prototype/Quests/DA_Quest_ClearPatrols.uasset','Content/Prototype/Quests/DA_Quest_VillagerTreasure.uasset']
manifest={'purpose':'Working quest system before Ukrainian quest notifications','files':{}}
assert not dest.exists()
with zipfile.ZipFile(dest,'x',zipfile.ZIP_DEFLATED) as z:
    for rel in paths:
        data=(root/rel).read_bytes();z.writestr(rel,data)
        manifest['files'][rel]={'size':len(data),'sha256':hashlib.sha256(data).hexdigest()}
    z.writestr('manifest.json',json.dumps(manifest,indent=2))
with zipfile.ZipFile(dest) as z:assert z.testzip() is None
print('Quest notification checkpoint created.')
