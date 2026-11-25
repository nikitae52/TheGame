import unreal
from pathlib import Path
_requested_context_menu_mode=False
source=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()),'Developers/Codex/TopDownInteraction/set_menu_implementation.py')
exec(compile(source.read_text(encoding='utf-8'),str(source),'exec'))
