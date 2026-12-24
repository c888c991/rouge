import unreal as u
from pathlib import Path
root=Path(u.Paths.project_dir()).resolve()
for name in ("S_M6_Lift_Fault","S_M6_Lift_Crash"):
    path=root/"SourceAssets"/"Audio"/(name+".wav")
    assert path.exists(),path
    task=u.AssetImportTask()
    task.set_editor_property("filename",str(path))
    task.set_editor_property("destination_path","/Game/Greybox/Audio")
    task.set_editor_property("destination_name",name)
    task.set_editor_property("automated",True)
    task.set_editor_property("save",True)
    task.set_editor_property("replace_existing",False)
    u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    assert task.get_editor_property("imported_object_paths"),name
print("FAULT_AUDIO_IMPORTED")
