import unreal as u
from collections import defaultdict
V=u.Vector
ea=u.get_editor_subsystem(u.EditorActorSubsystem)
levels=u.get_editor_subsystem(u.LevelEditorSubsystem)
path="/Game/Greybox/Maps/L_M6_Energy_B1"
assert not u.EditorAssetLibrary.does_asset_exist(path)
assert levels.new_level(path)
block=u.load_class(None,"/Script/Rouge.GreyboxBlock")
def pos(x,y,z):return V(34900+y*100,x*100,z)
wall=(.105,.17,.21); dark=(.035,.055,.075); steel=(.21,.28,.32)
teal=(.025,.46,.46); amber=(.70,.31,.045)
def box(name,x,y,z,sx,sy,sz,col,collision=True,tag=None):
    a=ea.spawn_actor_from_class(block,pos(x,y,z),u.Rotator())
    a.set_actor_label("B1_"+name)
    a.set_editor_property("block_size",V(sy*100,sx*100,sz))
    a.set_editor_property("block_color",u.LinearColor(*col,1))
    a.set_editor_property("block_collision",collision)
    if tag:a.set_editor_property("tags",[u.Name(tag)])
    a.refresh_block()
    return a
def wb(name,loc,size,col,collision=True,tag=None):
    a=ea.spawn_actor_from_class(block,V(*loc),u.Rotator())
    a.set_actor_label("B1_"+name)
    a.set_editor_property("block_size",V(*size))
    a.set_editor_property("block_color",u.LinearColor(*col,1))
    a.set_editor_property("block_collision",collision)
    if tag:a.set_editor_property("tags",[u.Name(tag)])
    a.refresh_block()
    return a
box("Floor",0,0,-10,36,32,20,wall)
box("Roof",0,0,910,36,32,20,dark)
for x in (-17.9,17.9):box("SideWall",x,0,450,.2,32,900,wall)
box("NorthWall",0,15.9,450,36,.2,900,wall)
# South wall leaves a 3 m opening for the primary lift.
for x in (-9.75,9.75):box("SouthWall",x,-15.9,450,16.5,.2,900,wall)
box("Header",0,-15.9,595,3,.2,610,wall)
box("NorthEnergy",0,13,240,16,4,480,steel)
for x in (-16,16):box("SideEnergy",x,0,190,2,10,380,steel)
for x in (-12.25,12.25):
    for y in (-10.25,10.25):box("Column",x,y,450,2,2,900,wall)
# Main lift arrival anchors.
wb("CabFloor",(33100,0,-10),(400,400,20),dark,True,"RougeLift_Cab")
wb("CabRear",(32890,0,160),(20,440,320),wall)
wb("CabHeader",(33290,0,420),(20,300,260),dark)
for s in (-1,1):
    wb("CabSide",(33100,s*210,160),(400,20,320),wall)
    wb("Door",(33290,s*75,145),(12,150,290),wall,True,"RougeLift_Left" if s<0 else "RougeLift_Right")
wb("Call",(33425,0,1),(246,484,2),teal,False,"RougeLift_Call")
for key,x,y in [("A",0,5),("B",-10,0),("C",10,0)]:
    a=box("Spawn"+key,x,y,1,.7,.7,2,teal,False,"RougeSpawn_"+key)
    a.set_actor_hidden_in_game(True)
    a.get_component_by_class(u.StaticMeshComponent).set_visibility(False)
# Reserved backup cab, open towards the arena. It is activated after the rooftop stage.
box("BackupFloor",15.5,-13.5,-4,4,4,8,dark)
box("BackupRear",15.5,-15.4,160,4,.2,320,wall)
for x in (13.6,17.4):box("BackupSide",x,-13.5,160,.2,4,320,wall)
box("BackupRoof",15.5,-13.5,330,4,4,20,dark)
box("BackupHeader",15.5,-11.6,300,4,.2,40,wall)
# Baked cosmetic damage is retained in the destination lift.
for x,y,z,sx,sy,sz in [
    (33000,-197,188,80,5,108),(33110,197,230,90,5,80)]:
    wb("CabScorch",(x,y,z),(sx,sy,sz),dark,False)
a=wb("CabBentPanel",(33125,-75,306),(110,110,8),steel,False)
a.set_actor_rotation(u.Rotator(pitch=-12,roll=8),False)
# Architectural surfaces and trim use instancing.
folder="/Game/Environment/Energy/Materials"
u.EditorAssetLibrary.make_directory(folder)
master=u.load_asset("/Game/Environment/Shopping/Materials/M_ShoppingSurface")
assert master
lib=u.MaterialEditingLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
palette=[("Slate",(.12,.19,.23)),("Steel",(.24,.31,.34)),("Dark",(.045,.07,.085)),
         ("Teal",(.025,.38,.39)),("Amber",(.65,.31,.045)),("Pale",(.48,.54,.53))]
mats=[]
for n,col in palette:
    name="MI_Energy_"+n
    m=u.load_asset(folder+"/"+name)
    if not m:m=tools.create_asset(name,folder,u.MaterialInstanceConstant,u.MaterialInstanceConstantFactoryNew())
    assert m
    lib.set_material_instance_parent(m,master)
    lib.set_material_instance_vector_parameter_value(m,"Tint",u.LinearColor(*col,1))
    lib.update_material_instance(m)
    assert u.EditorAssetLibrary.save_loaded_asset(m)
    mats.append(m)
groups=defaultdict(list)
def add(x,y,z,sx,sy,sz,k):
    groups[k].append(u.Transform(location=pos(x,y,z),scale=V(sy/100,sx/100,sz/100)))
for x in range(-18,18):
    for y in range(-16,16):
        add(x+.5,y+.5,.7,98,98,1.2,0)
        add(x+.5,y+.5,898,98,98,3,2)
for side in (-1,1):
    for y in range(-15,16):
        add(side*17.77,y,430,5,94,730,0 if y%2 else 1)
        add(side*17.72,y,32,8,96,36,2)
        add(side*17.70,y,770,8,96,12,3)
for x in range(-17,18):
    for y in (-15.77,15.77):
        if y<0 and abs(x)<3:continue
        add(x,y,430,94,5,730,0 if x%2 else 1)
        add(x,y,32,96,8,36,2)
        add(x,y,770,96,8,12,3)
# Ribbed equipment faces.
for x,y,sx,sy,h in [(0,13,16,4,480),(-16,0,2,10,380),(16,0,2,10,380)]:
    for side in (-1,1):
        xx=x+side*(sx/2+.02)
        add(xx,y,h-12,5,sy*97,10,3)
        for j in range(max(1,int(sy))):
            yy=y-sy*.45+(j+.5)*sy*.9/max(1,int(sy))
            add(xx,yy,h*.46,5,sy*72/max(1,int(sy)),h*.66,1 if j%2 else 2)
        yy=y+side*(sy/2+.02)
        add(x,yy,h*.48,sx*94,5,h*.78,1)
for x in (-12.25,12.25):
    for y in (-10.25,10.25):
        for z,k in [(20,2),(100,3),(760,3),(860,2)]:
            add(x,y,z,215,215,12 if z!=20 else 35,k)
        for side in (-1,1):
            add(x+side*1.01,y,430,5,145,620,1)
            add(x,y+side*1.01,430,145,5,620,1)
# Route edge marks and overhead ribs.
for x in (-10.5,10.5):
    for y in range(-8,9):add(x,y,1.6,6,72,1,3)
for y in (-8.5,8.5):
    for x in range(-10,11):add(x,y,1.6,72,6,1,3)
for x in range(-15,16,5):
    add(x,0,875,45,3100,25,1)
    for y in (-10,0,10):add(x,y,858,32,125,8,5)
# Decorative cab and backup trim.
for x in (13.7,17.3):add(x,-13.5,300,8,365,10,4)
for y in (-15.1,-14.2,-13.3,-12.4):add(13.72,y,150,5,72,225,1)
sub=u.get_engine_subsystem(u.SubobjectDataSubsystem)
sl=u.SubobjectDataBlueprintFunctionLibrary
cube=u.load_asset("/Engine/BasicShapes/Cube.Cube")
for k,trs in groups.items():
    a=ea.spawn_actor_from_class(u.Actor,V(),u.Rotator())
    a.set_actor_label("B1_Art_"+str(k))
    h,err=sub.add_new_subobject(u.AddNewSubobjectParams(parent_handle=sub.k2_gather_subobject_data_for_instance(a)[0],new_class=u.HierarchicalInstancedStaticMeshComponent))
    c=sl.get_associated_object(sl.get_data(h))
    assert isinstance(c,u.HierarchicalInstancedStaticMeshComponent),str(err)
    c.set_static_mesh(cube);c.set_material(0,mats[k])
    c.set_collision_profile_name("NoCollision");c.set_editor_property("cast_shadow",False)
    assert len(c.add_instances(trs,True,True,False))==len(trs)
def sign(text,x,y,z,yaw,size,col):
    a=ea.spawn_actor_from_class(u.TextRenderActor,pos(x,y,z),u.Rotator(yaw=yaw))
    a.set_actor_label("B1_Sign_"+text)
    c=a.get_component_by_class(u.TextRenderComponent)
    c.set_text(text);c.set_world_size(size);c.set_horizontal_alignment(u.HorizTextAligment.EHTA_CENTER)
    c.set_text_render_color(u.Color(*col,255))
sign("ENERGY  /  B1",0,10.96,360,180,65,(175,241,226))
sign("BACKUP  /  ROOF",15.5,-11.48,285,0,25,(255,211,132))
sign("LIFT  /  B1",0,-15.76,410,0,38,(175,241,226))
for x,y in [(-10,-7),(10,-7),(-10,7),(10,7),(0,0),(0,12)]:
    a=ea.spawn_actor_from_class(u.PointLight,pos(x,y,680),u.Rotator())
    a.set_actor_label("B1_Ambient")
    c=a.get_component_by_class(u.PointLightComponent)
    c.set_editor_property("intensity",4500)
    c.set_editor_property("attenuation_radius",1400)
    c.set_editor_property("light_color",u.Color(152,211,219,255))
    c.set_editor_property("cast_shadows",False)
nav=ea.spawn_actor_from_class(u.NavMeshBoundsVolume,pos(0,0,420),u.Rotator())
nav.set_actor_scale3d(V(40,44,10))
assert levels.save_current_level()
print("B1_MAP_SAVED",sum(map(len,groups.values())))
