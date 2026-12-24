import unreal as u
levels=u.get_editor_subsystem(u.LevelEditorSubsystem)
editor=u.get_editor_subsystem(u.UnrealEditorSubsystem)
tower="/Game/Greybox/Maps/L_M6_Tower"
roof="/Game/Greybox/Maps/L_M6_Rooftop"
assert levels.load_level(tower)
world=editor.get_editor_world()
existing=[level for level in u.EditorLevelUtils.get_levels(world) if roof in level.get_path_name()]
if not existing:
    stream=u.EditorLevelUtils.add_level_to_world(world,roof,u.LevelStreamingDynamic)
    assert stream
    stream.set_editor_property("should_be_loaded",False)
    stream.set_editor_property("should_be_visible",False)
assert u.EditorAssetLibrary.save_asset(tower,only_if_is_dirty=False)
print("M65_ROOF_CONNECTED")
