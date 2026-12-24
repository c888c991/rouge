import unreal as u
levels=u.get_editor_subsystem(u.LevelEditorSubsystem)
editor=u.get_editor_subsystem(u.UnrealEditorSubsystem)
tower="/Game/Greybox/Maps/L_M6_Tower"
control="/Game/Greybox/Maps/L_M6_Control_4F"
assert levels.load_level(tower)
w=editor.get_editor_world()
assert not any(control in l.get_path_name() for l in u.EditorLevelUtils.get_levels(w))
new=u.EditorLevelUtils.add_level_to_world(w,control,u.LevelStreamingDynamic)
assert new
new.set_editor_property("should_be_loaded",False)
new.set_editor_property("should_be_visible",False)
assert u.EditorAssetLibrary.save_asset(tower,only_if_is_dirty=False)
print("M63_TOWER_SAVED")
