import unreal
assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()
dirty=unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()
allowed={'/Game/Blueprints/Spells/Spell_Effects/BP_Effect_Poison1T','/Game/Blueprints/Spells/Spell_Effects/BP_Effect_Poison'}
# Read-only inspection initially used GetDesignerTree, whose implementation calls Modify().
allowed.add('/Game/UI/QuestJournal/WBP_QuestJournal')
assert all(p.get_name() in allowed for p in dirty),[p.get_name() for p in dirty]
if dirty:
    print('Discarding only test-induced poison Blueprint changes from disk.')
    print('RELOAD_RESULT',unreal.EditorLoadingAndSavingUtils.reload_packages(dirty,unreal.ReloadPackagesInteractionMode.ASSUME_POSITIVE))
print('DIRTY_AFTER',[p.get_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()])
assert not unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()
unreal.SystemLibrary.quit_editor()
