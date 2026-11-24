import unreal
from pathlib import Path
_requested_split_context_menus=False
source=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()),'Developers/Codex/TopDownInteraction/set_menu_layout.py')
exec(compile(source.read_text(encoding='utf-8'),str(source),'exec'))
