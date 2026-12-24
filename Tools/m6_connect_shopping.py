import unreal as u
levels=u.get_editor_subsystem(u.LevelEditorSubsystem)
editor=u.get_editor_subsystem(u.UnrealEditorSubsystem)
levels.load_level("/Game/Greybox/Maps/L_M6_Tower")
w=editor.get_editor_world()
old=next(l for l in u.EditorLevelUtils.get_levels(w) if "L_M6_Transit_2F" in l.get_path_name())
new=u.EditorLevelUtils.add_level_to_world(w,"/Game/Greybox/Maps/L_M6_Shopping_2F",u.LevelStreamingDynamic)
if not new: raise RuntimeError("Add failed")
new.set_editor_property("should_be_loaded",False)
new.set_editor_property("should_be_visible",False)
if not u.EditorLevelUtils.remove_level_from_world(old): raise RuntimeError("Remove failed")
if not u.EditorAssetLibrary.save_asset("/Game/Greybox/Maps/L_M6_Tower", only_if_is_dirty=False): raise RuntimeError("Save failed")
print("M61_TOWER_SAVED")


