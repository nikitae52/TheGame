from pathlib import Path
import unreal
source=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()),'Developers/Codex/TopDownInteraction/create_context_menu_base.py').read_text(encoding='utf-8')
exec(compile(source[source.index('# Empty parent layout'):],'finish_split_base','exec'))
