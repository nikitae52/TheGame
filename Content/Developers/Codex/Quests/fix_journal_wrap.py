"""Preserve the journal Designer while letting long live text wrap to its actual width."""
import unreal,json,hashlib,zipfile
from pathlib import Path
assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()
root=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
rel='Content/UI/QuestJournal/WBP_QuestJournal.uasset'
backup=root/'docs/rollback/before_quest_journal_wrap_2026-11-22.zip'
assert not backup.exists()
payload=(root/rel).read_bytes()
with zipfile.ZipFile(backup,'x',zipfile.ZIP_DEFLATED) as z:
    z.writestr(rel,payload);z.writestr('manifest.json',json.dumps({'files':{rel:{'size':len(payload),'sha256':hashlib.sha256(payload).hexdigest()}}},indent=2))
bp=unreal.load_asset('/Game/UI/QuestJournal/WBP_QuestJournal')
tree=next(t for t in unreal.ObjectIterator(unreal.WidgetTree) if t.get_outer()==bp)
controls={unreal.Object.get_name(w):w for w in unreal.ObjectIterator(unreal.Widget) if w.get_outer()==tree}
bp.modify()
for name in ['Text_Objectives','Text_Description','Text_Reward']:
    w=controls[name];w.modify();w.set_editor_property('wrap_text_at',0.0);w.set_auto_wrap_text(True)
unreal.BlueprintEditorLibrary.compile_blueprint(bp)
assert unreal.EditorAssetLibrary.save_loaded_asset(bp,False)
print('Journal live text uses its actual allotted width; original artwork and fonts preserved.')
