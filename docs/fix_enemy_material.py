import unreal
from pathlib import Path
project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())).resolve()
assert project.name == 'JRPGPrototype', project
material = unreal.load_asset('/Game/Prototype/Materials/M_Enemy')
assert material
material.set_editor_property('used_with_skeletal_mesh', True)
unreal.MaterialEditingLibrary.recompile_material(material)
assert unreal.EditorAssetLibrary.save_loaded_asset(material, False)
print('JRPG_ENEMY_MATERIAL_READY used_with_skeletal_mesh=' + str(material.get_editor_property('used_with_skeletal_mesh')))
