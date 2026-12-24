import unreal as u
ea=u.get_editor_subsystem(u.EditorActorSubsystem)
assert u.get_editor_subsystem(u.LevelEditorSubsystem).load_level("/Game/Greybox/Maps/L_M6_Control_4F")
actors=[a for a in ea.get_all_level_actors() if a.get_actor_label().startswith("M63_Art_")]
assert len(actors)>=12,len(actors)
for a in actors: ea.destroy_actor(a)
exec(open(u.Paths.project_dir()+"Tools/m6_control_art.py",encoding="utf-8-sig").read())
