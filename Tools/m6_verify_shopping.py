import unreal as u
levels=u.get_editor_subsystem(u.LevelEditorSubsystem)
editor=u.get_editor_subsystem(u.UnrealEditorSubsystem)
levels.load_level("/Game/Greybox/Maps/L_M6_Tower")
w=editor.get_editor_world()
for s in u.EditorLevelUtils.get_levels(w):
    print("M61_STREAM",s.get_path_name())
levels.load_level("/Game/Greybox/Maps/L_M6_Shopping_2F")
a=u.get_editor_subsystem(u.EditorActorSubsystem).get_all_level_actors()
tags={}
for actor in a:
    for tag in actor.get_editor_property("tags"):
        tags[str(tag)]=tags.get(str(tag),0)+1
print("M61_TAGS",tags,"ACTORS",len(a))

