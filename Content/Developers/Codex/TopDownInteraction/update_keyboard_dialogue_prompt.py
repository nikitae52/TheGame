import unreal
from pathlib import Path
root=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
path=root/'Content/Prototype/UI/WBP_InteractionPrompt.uasset'
backup=root/'docs/rollback/WBP_InteractionPrompt_before_keyboard_dialogue_2026-11-21.uasset.bak'
assert not backup.exists()
backup.write_bytes(path.read_bytes())
bp=unreal.load_asset('/Game/Prototype/UI/WBP_InteractionPrompt')
tree=unreal.TGWidgetEditingLibrary.get_designer_tree(bp)
text=next(w for w in unreal.ObjectIterator(unreal.TextBlock) if w.get_outer()==tree)
assert str(text.get_text())=='Press E - to hire troops'
text.set_text('E — поговорить')
unreal.BlueprintEditorLibrary.compile_blueprint(bp)
assert unreal.EditorAssetLibrary.save_loaded_asset(bp,False)
print('Nearby NPC prompt: E — поговорить')
