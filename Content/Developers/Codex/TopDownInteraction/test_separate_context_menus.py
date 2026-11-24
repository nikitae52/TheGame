import unreal
from pathlib import Path
_context_menu_test_mode=True
_context_menu_test_report='separate_menus_runtime.json'
_context_menu_real_buttons=True
_context_menu_test_classes={role:'/Game/Prototype/UI/ContextMenu/'+name+'.'+name+'_C' for role,name in [('recruiter','WBP_RecruiterContextMenu'),('enemy','WBP_EnemyContextMenu')]}
source=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()),'Developers/Codex/TopDownInteraction/test_context_menu.py')
exec(compile(source.read_text(encoding='utf-8'),str(source),'exec'))
