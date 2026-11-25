"""Avoid duplicating configurable amounts/counts in authored sample dialogue."""
import unreal
assert not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()
main=unreal.load_asset('/Game/Prototype/Quests/DA_Quest_ClearPatrols')
main.modify();main.set_editor_property('Description','Разбейте вражеские отряды, перекрывшие дороги. Нужные цели перечислены в журнале; остальных противников уничтожать для этого задания не требуется.')
assert unreal.EditorAssetLibrary.save_loaded_asset(main,False)
dialogue=unreal.load_asset('/Game/Prototype/Dialogue/DA_VillagerDialogue')
nodes=list(dialogue.nodes)
for node in nodes:
    if str(node.node_id)=='Offer':node.set_editor_property('Line','На южной дороге, восточнее рекрутера, спрятан старый тайник. Подойди ближе и воспользуйся лопатой. Найденное золото оставь себе; когда вернёшься, я дам ещё награду за помощь. Её размер записан в журнале.')
    if str(node.node_id)=='Thanks':node.set_editor_property('Line','Спасибо за помощь! Вот обещанная награда. Золото из тайника тоже остаётся у тебя.')
dialogue.modify();dialogue.set_editor_property('Nodes',nodes)
assert dialogue.validate_dialogue() is not None
assert unreal.EditorAssetLibrary.save_loaded_asset(dialogue,False)
