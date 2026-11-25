from pathlib import Path
import zipfile,json,hashlib
root=Path(__file__).resolve().parents[4]
dest=root/'docs/rollback/before_quests_2026-11-22.zip'
assert not dest.exists(),dest
paths=list((root/'Source/TheGame').rglob('*'))
paths += list((root/'Content/Prototype/UI/ContextMenu').rglob('*.uasset'))
paths += list((root/'Content/Prototype/UI/Dialogue').rglob('*.uasset'))
paths += [root/p for p in ['Content/ThirdPerson/Blueprints/BP_ThirdPersonPlayerController.uasset','Content/Prototype/NPC/BP_RecruiterNPC.uasset','Content/Prototype/NavigationTest/Maps/L_NavigationPlayground.umap','Config/DefaultGame.ini']]
manifest={'purpose':'Working state before editable quest framework and villager','files':{}}
with zipfile.ZipFile(dest,'x',zipfile.ZIP_DEFLATED) as z:
    for p in sorted(set(p for p in paths if p.is_file())):
        rel=p.relative_to(root).as_posix();data=p.read_bytes();z.writestr(rel,data)
        manifest['files'][rel]={'size':len(data),'sha256':hashlib.sha256(data).hexdigest()}
    z.writestr('manifest.json',json.dumps(manifest,indent=2))
with zipfile.ZipFile(dest) as z:assert z.testzip() is None
print('Quest checkpoint created:',len(manifest['files']),'files')
