import unreal
from pathlib import Path
_context_menu_test_mode=False
_context_menu_test_report='native_menu_rollback_runtime.json'
source=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()),'Developers/Codex/TopDownInteraction/test_context_menu.py')
exec(compile(source.read_text(encoding='utf-8'),str(source),'exec'))
