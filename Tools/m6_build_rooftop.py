import unreal as u
V=u.Vector
R=u.Rotator
levels=u.get_editor_subsystem(u.LevelEditorSubsystem)
ea=u.get_editor_subsystem(u.EditorActorSubsystem)
path="/Game/Greybox/Maps/L_M6_Rooftop"
assert not u.EditorAssetLibrary.does_asset_exist(path)
assert levels.new_level(path)
block=u.load_class(None,"/Script/Rouge.GreyboxBlock")
def pos(x,y,z):return V(42000+x*100,y*100,z)
def box(name,x,y,z,sx,sy,sz,col,collision=True,tags=()):
    a=ea.spawn_actor_from_class(block,pos(x,y,z),R())
    a.set_actor_label("M65_"+name)
    a.set_editor_property("block_size",V(sx*100,sy*100,sz))
    a.set_editor_property("block_color",u.LinearColor(*col,1))
    a.set_editor_property("block_collision",collision)
    if tags:a.set_editor_property("tags",[u.Name(t) for t in tags])
    a.refresh_block()
    return a
slate=(.13,.21,.27); steel=(.26,.37,.43); dark=(.045,.075,.095)
teal=(.035,.46,.43); amber=(.78,.39,.065); pale=(.58,.66,.67)
# Open roof, low silhouette and safe boundary collision.
box("RoofDeck",0,0,-15,32,24,30,slate)
for x in range(-15,16):
    for y in range(-11,12):
        if (x+y)%5==0:box("DeckTile",x+.5,y+.5,1,1,1,2,steel,False)
for y in (-12,12):
    box("Parapet",0,y,65,32,.35,130,steel,True)
for x in (-16,16):
    box("Parapet",x,0,65,.35,24,130,steel,True)
    box("EdgeBeacon",x,0,145,.24,1,28,amber,False)
# Elevator exits east into a clear straight approach.
box("CabFloor",-14,0,-8,4,4,16,dark,True,("RougeRooftop","RougeLift_Cab"))
box("CabRear",-16,0,160,.2,4,320,pale)
box("CabLeft",-14,-2,160,4,.2,320,pale)
box("CabRight",-14,2,160,4,.2,320,pale)
box("DoorLeft",-12.1,-1.0,145,.12,2.0,290,pale,True,("RougeRooftop","RougeLift_Left"))
box("DoorRight",-12.1,1.0,145,.12,2.0,290,pale,True,("RougeRooftop","RougeLift_Right"))
box("Call",-10.6,0,1,1.5,2.2,2,teal,False,("RougeRooftop","RougeLift_Call"))
for key,x,y in (("A",-7,0),("B",-9,-2),("C",-9,2)):
    a=box("Spawn"+key,x,y,1,.4,.4,2,teal,False,("RougeRooftop","RougeSpawn_"+key))
    a.set_actor_hidden_in_game(True)
    a.get_component_by_class(u.StaticMeshComponent).set_visibility(False)
box("HelipadBase",7,0,2,14,14,4,dark,False)
box("HelipadBorder",7,0,5,14.5,14.5,2,amber,False)
for x in (1.5,12.5):box("PadMark",x,0,6,.42,4.8,2,pale,False)
box("PadMark",7,0,6,.42,4.8,2,pale,False)
for y in (-4.8,4.8):box("PadMark",7,y,6,4.2,.42,2,pale,False)
box("HeliLanding",7,0,8,.2,.2,2,amber,False,("RougeRooftop","RougeHeliLanding"))
for y in (-9,9):
    box("VentHousing",-7,y,75,5,3,150,steel,True)
    for x in (-8,-7,-6):box("VentSlat",x,y,153,.16,2.5,5,teal,False)
def sign(text,x,y,z,yaw,size,col):
    a=ea.spawn_actor_from_class(u.TextRenderActor,pos(x,y,z),R(yaw=yaw))
    a.set_actor_label("M65_Sign_"+text)
    c=a.get_component_by_class(u.TextRenderComponent)
    c.set_text(text);c.set_world_size(size);c.set_horizontal_alignment(u.HorizTextAligment.EHTA_CENTER)
    c.set_text_render_color(u.Color(*col,255))
sign("ROOFTOP  /  EVAC",-14,0,385,90,38,(176,242,227))
sign("LANDING  /  H",-1,0,30,90,50,(255,211,131))
for x,y in ((-9,-9),(-9,9),(0,-10),(0,10),(14,-10),(14,10)):
    a=ea.spawn_actor_from_class(u.PointLight,pos(x,y,550),R())
    a.set_actor_label("M65_RoofLight")
    c=a.get_component_by_class(u.PointLightComponent)
    c.set_editor_property("intensity",3500)
    c.set_editor_property("attenuation_radius",1300)
    c.set_editor_property("light_color",u.Color(166,222,224,255))
    c.set_editor_property("cast_shadows",False)
nav=ea.spawn_actor_from_class(u.NavMeshBoundsVolume,pos(0,0,300),R())
nav.set_actor_scale3d(V(17,13,8))
assert levels.save_current_level()
print("M65_ROOFTOP_SAVED")
