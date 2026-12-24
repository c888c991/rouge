import unreal as u
V=u.Vector
levels=u.get_editor_subsystem(u.LevelEditorSubsystem)
ea=u.get_editor_subsystem(u.EditorActorSubsystem)
path="/Game/Greybox/Maps/L_M6_Control_4F"
assert not u.EditorAssetLibrary.does_asset_exist(path)
assert levels.new_level(path)
block=u.load_class(None,"/Script/Rouge.GreyboxBlock")
def pos(x,y,z):return V(24900+y*100,x*100,z)
def box(name,x,y,z,sx,sy,sz,col,collision=True,tag=None):
    a=ea.spawn_actor_from_class(block,pos(x,y,z),u.Rotator())
    a.set_actor_label("M63_"+name)
    a.set_editor_property("block_size",V(sy*100,sx*100,sz))
    a.set_editor_property("block_color",u.LinearColor(*col,1))
    a.set_editor_property("block_collision",collision)
    if tag:a.set_editor_property("tags",[u.Name(tag)])
    a.refresh_block()
    return a
wall=(.12,.18,.23); dark=(.045,.065,.085); panel=(.19,.27,.32)
accent=(.04,.47,.49); amber=(.63,.32,.06)
box("Floor",0,0,-10,32,26,20,wall)
box("Roof",0,0,590,32,26,20,dark)
for x in (-15.9,15.9):box("SideWall",x,0,290,.2,26,580,wall)
box("NorthWall",0,12.9,290,32,.2,580,wall)
for x in (-8.75,8.75):box("SouthWall",x,-12.9,290,14.5,.2,580,wall)
box("WallHeader",0,-12.9,435,3,.2,290,wall)
for name,x,y,sx,sy,h,col in [
    ("W1",-9.5,-1.5,2,5,300,wall),("W2",-5.75,3.25,2.5,2.5,115,panel),
    ("E1",5.75,-3.25,2.5,2.5,115,panel),("E2",9.5,1.5,2,5,300,wall),
    ("Divider",0,0,2,6,260,wall),("NorthDesk",0,11,10,2,125,panel),
    ("SupplyCounter",13.6,-10.25,.7,2.7,105,accent)]:
    box(name,x,y,h/2,sx,sy,h,col)
# Lift uses the same relative transform as the preceding floors.
def wb(name,loc,size,col,collision=True,tag=None):
    a=ea.spawn_actor_from_class(block,V(*loc),u.Rotator())
    a.set_actor_label("M63_"+name)
    a.set_editor_property("block_size",V(*size))
    a.set_editor_property("block_color",u.LinearColor(*col,1))
    a.set_editor_property("block_collision",collision)
    if tag:a.set_editor_property("tags",[u.Name(tag)])
    a.refresh_block()
    return a
wb("CabFloor",(23400,0,-10),(400,400,20),dark,True,"RougeLift_Cab")
wb("CabRear",(23190,0,160),(20,440,320),wall)
wb("CabHeader",(23590,0,420),(20,300,260),dark)
for s in (-1,1):
    wb("CabSide",(23400,s*210,160),(400,20,320),wall)
    wb("Door",(23590,s*75,145),(12,150,290),wall,True,"RougeLift_Left" if s<0 else "RougeLift_Right")
wb("Call",(23725,0,1),(246,484,2),accent,False,"RougeLift_Call")
for key,x,y in [("A",-8,10.8),("B",-14,3),("C",14,3)]:
    a=box("Spawn"+key,x,y,1,.7,.7,2,accent,False,"RougeSpawn_"+key)
    a.set_actor_hidden_in_game(True)
    a.get_component_by_class(u.StaticMeshComponent).set_visibility(False)
a=box("ShopZone",12,-10.25,1,3.5,3,2,accent,False,"RougeZone_Shop")
a.set_actor_hidden_in_game(True)
a.get_component_by_class(u.StaticMeshComponent).set_visibility(False)
nav=ea.spawn_actor_from_class(u.NavMeshBoundsVolume,V(24900,0,280),u.Rotator())
nav.set_actor_scale3d(V(32,38,7))
sun=ea.spawn_actor_from_class(u.DirectionalLight,V(24900,0,900),u.Rotator(pitch=-64,yaw=35))
sun.get_component_by_class(u.DirectionalLightComponent).set_mobility(u.ComponentMobility.MOVABLE)
sun.get_component_by_class(u.DirectionalLightComponent).set_editor_property("intensity",5)
ea.spawn_actor_from_class(u.SkyAtmosphere,V(24900,0,0),u.Rotator())
sky=ea.spawn_actor_from_class(u.SkyLight,V(24900,0,350),u.Rotator())
sky.get_component_by_class(u.SkyLightComponent).set_editor_property("real_time_capture",True)
assert levels.save_current_level()
print("M63_MAP_SAVED",path)
