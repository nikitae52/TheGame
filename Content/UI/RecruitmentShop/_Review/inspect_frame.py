import unreal
from pathlib import Path
work=Path(unreal.Paths.project_dir())/'Content/UI/RecruitmentShop/_Review'
tex=unreal.load_asset('/Game/UI/UI_Images/ProfileUI/Gemini_Generated_Image_hvnhvahvnhvahvnh')
task=unreal.AssetExportTask();task.set_editor_property('object',tex);task.set_editor_property('filename',str(work/'existing_profile_frame.png'));task.set_editor_property('automated',True);task.set_editor_property('prompt',False);task.set_editor_property('exporter',unreal.TextureExporterPNG())
assert unreal.Exporter.run_asset_export_task(task)
print('FRAME_EXPORTED')
