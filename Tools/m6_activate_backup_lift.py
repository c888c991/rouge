import unreal as u
levels=u.get_editor_subsystem(u.LevelEditorSubsystem)
ea=u.get_editor_subsystem(u.EditorActorSubsystem)
assert levels.load_level("/Game/Greybox/Maps/L_M6_Energy_B1")
actors=ea.get_all_level_actors()
cab=next((a for a in actors if a.get_actor_label()=="B1_BackupFloor"),None)
assert cab,cab
tags=list(cab.get_editor_property("tags"))
if u.Name("RougeEscape") not in tags:
    tags.append(u.Name("RougeEscape"));cab.set_editor_property("tags",tags)
tags.append(u.Name("RougeEscape_Cab"));cab.set_editor_property("tags",tags)
def pos(x,y,z):return u.Vector(34900+y*100,x*100,z)
def block(name,location,size,color,tags):
    a=ea.spawn_actor_from_class(u.load_class(None,"/Script/Rouge.GreyboxBlock"),location,u.Rotator())
    a.set_actor_label("B1_"+name)
    a.set_editor_property("block_size",u.Vector(*size))
    a.set_editor_property("block_color",u.LinearColor(*color,1))
    a.set_editor_property("block_collision",True)
    a.set_editor_property("tags",[u.Name(t) for t in tags])
    a.refresh_block();return a
steel=(.22,.32,.36);teal=(.02,.52,.48)
# The B1 reserve cab opens east, at local north y=-11.6.
block("BackupDoorLeft",pos(14.55,-11.62,145),[12,190,290],(.52,.60,.61),("RougeEscape","RougeEscape_Left"))
block("BackupDoorRight",pos(16.45,-11.62,145),[12,190,290],(.52,.60,.61),("RougeEscape","RougeEscape_Right"))
block("BackupCall",pos(15.5,-10.15,1),[250,360,2],teal,("RougeEscape","RougeEscape_Call"))
block("EscapeGuide",pos(15.5,-9,3),[24,80,2],(.70,.35,.04),())
assert levels.save_current_level()
print("B1_BACKUP_LIFT_ACTIVATED")
