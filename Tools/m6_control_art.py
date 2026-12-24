import unreal as u
from collections import defaultdict
V=u.Vector
ea=u.get_editor_subsystem(u.EditorActorSubsystem)
path="/Game/Greybox/Maps/L_M6_Control_4F"
assert u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world().get_path_name().split(".")[0]==path
assert not any(a.get_actor_label().startswith("M63_Art_") for a in ea.get_all_level_actors())
lib=u.MaterialEditingLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
folder="/Game/Environment/Security/Materials"
u.EditorAssetLibrary.make_directory(folder)
master=u.load_asset("/Game/Environment/Shopping/Materials/M_ShoppingSurface")
assert master
palette=[
    ("Slate",(.12,.19,.25)),("Steel",(.24,.33,.39)),("Dark",(.047,.075,.095)),
    ("Teal",(.025,.36,.39)),("Amber",(.65,.33,.07)),("Ivory",(.52,.57,.55))]
mats=[]
for name,color in palette:
    n="MI_Control_"+name
    mi=u.load_asset(folder+"/"+n)
    if not mi:mi=tools.create_asset(n,folder,u.MaterialInstanceConstant,u.MaterialInstanceConstantFactoryNew())
    assert mi
    lib.set_material_instance_parent(mi,master)
    lib.set_material_instance_vector_parameter_value(mi,"Tint",u.LinearColor(*color,1))
    lib.update_material_instance(mi)
    assert u.EditorAssetLibrary.save_loaded_asset(mi)
    mats.append(mi)
groups=defaultdict(list)
def pos(x,y,z):return V(24900+y*100,x*100,z)
def add(x,y,z,sx,sy,sz,k):
    groups[k].append(u.Transform(location=pos(x,y,z),scale=V(sy/100,sx/100,sz/100)))
# Floor and ceiling modules.
for x in range(-16,16):
    for y in range(-13,13):
        add(x+.5,y+.5,.7,98,98,1.2,0)
        add(x+.5,y+.5,578,98,98,3,0)
# Wall panels, skirting and upper trim.
for side in (-1,1):
    for y in range(-12,13):
        add(side*15.77,y,270,5,94,460,0 if y%2 else 1)
        add(side*15.72,y,28,8,95,32,2)
        add(side*15.71,y,508,9,96,10,3)
for x in range(-15,16):
    for y in (-12.77,12.77):
        if y<0 and abs(x)<3:continue
        add(x,y,270,94,5,460,0 if x%2 else 1)
        add(x,y,28,95,8,32,2)
        add(x,y,508,96,9,10,3)
# Decorate the visible solid fixtures without changing their collision.
for x,y,sx,sy,h,kind in [
    (-9.5,-1.5,2,5,300,"wall"),(-5.75,3.25,2.5,2.5,115,"desk"),
    (5.75,-3.25,2.5,2.5,115,"desk"),(9.5,1.5,2,5,300,"wall"),
    (0,0,2,6,260,"wall"),(0,11,10,2,125,"desk"),
    (13.6,-10.25,.7,2.7,105,"desk")]:
    for side in (-1,1):
        xx=x+side*(sx/2+.015)
        add(xx,y,20,5,sy*95,16,2)
        add(xx,y,h-12,5,sy*96,8,3 if kind=="wall" else 4)
        count=max(1,round(sy/.8))
        for j in range(count):
            yy=y-sy*.46+(j+.5)*sy*.92/count
            add(xx,yy,h*.49,4,sy*78/count,h*.64,1 if j%2 else 0)
        yy=y+side*(sy/2+.015)
        add(x,yy,h*.48,sx*92,4,h*.75,1)
    if kind=="desk":
        add(x,y,h+2,sx*96,sy*96,4,1)
        for j in range(max(1,int(sy))):
            yy=y-sy*.35+(j+.5)*sy*.7/max(1,int(sy))
            add(x,yy,h+8,25,24,8,2)
            add(x,yy,h+13,18,17,3,3)
# Floor edge bands and ceiling beams.
for x in (-14.8,14.8):
    for y in range(-11,12):
        add(x,y,1.5,5,72,1,3)
for y in (-7,8):
    for x in range(-14,15):
        add(x,y,1.6,72,4,1,4)
for x in range(-14,15,3):
    for y in (-9,0,9):
        add(x,y,564,180,48,9,1)
        add(x,y,558,150,32,5,5)
# Dark plaques behind the location labels.
for x,y,z,sx,sy,sz in [
    (-9.5,-4.02,225,190,5,55),(9.5,-1.02,225,190,5,55),
    (0,-3.02,225,190,5,55),(0,9.98,92,260,5,50),
    (13.23,-10.25,76,5,220,48)]:
    add(x,y,z,sx,sy,sz,2)
# Shop frame and lift trim.
for x in (10.1,13.9):
    add(x,-10.25,150,8,340,10,4)
for x in (-1.65,1.65):
    add(x,-12.78,150,8,6,290,4)
sub=u.get_engine_subsystem(u.SubobjectDataSubsystem)
sl=u.SubobjectDataBlueprintFunctionLibrary
cube=u.load_asset("/Engine/BasicShapes/Cube.Cube")
for k,trs in groups.items():
    a=ea.spawn_actor_from_class(u.Actor,V(),u.Rotator())
    a.set_actor_label("M63_Art_Batch_%d"%k)
    h,err=sub.add_new_subobject(u.AddNewSubobjectParams(parent_handle=sub.k2_gather_subobject_data_for_instance(a)[0],new_class=u.HierarchicalInstancedStaticMeshComponent))
    c=sl.get_associated_object(sl.get_data(h))
    assert isinstance(c,u.HierarchicalInstancedStaticMeshComponent),str(err)
    c.set_static_mesh(cube);c.set_material(0,mats[k])
    c.set_collision_profile_name("NoCollision");c.set_editor_property("cast_shadow",False)
    assert len(c.add_instances(trs,True,True,False))==len(trs)
def sign(name,text,x,y,z,yaw,size=42):
    a=ea.spawn_actor_from_class(u.TextRenderActor,pos(x,y,z),u.Rotator(yaw=yaw))
    a.set_actor_label("M63_Art_Sign_"+name)
    c=a.get_component_by_class(u.TextRenderComponent)
    c.set_text(text);c.set_world_size(size)
    c.set_horizontal_alignment(u.HorizTextAligment.EHTA_CENTER)
    c.set_text_render_color(u.Color(207,237,232,255))
sign("Lift","LIFT  /  04",0,-12.78,365,0)
sign("West","WEST  /  04",-9.5,-4.06,205,180,30)
sign("East","EAST  /  04",9.5,-1.06,205,180,30)
sign("Center","CONTROL  /  04",0,-3.06,205,180,25)
sign("North","NORTH  /  LINK",0,9.94,72,180,28)
sign("Supply","SUPPLY",13.19,-10.25,58,-90,30)
# Enclose the lift cabin overhead.
block=u.load_class(None,"/Script/Rouge.GreyboxBlock")
a=ea.spawn_actor_from_class(block,V(23400,0,330),u.Rotator())
a.set_actor_label("M63_Art_CabCeiling")
a.set_editor_property("block_size",V(400,440,20))
a.set_editor_property("block_color",u.LinearColor(.047,.075,.095,1))
a.refresh_block()
assert u.EditorAssetLibrary.save_asset(path,only_if_is_dirty=False)
print("M63_ART_SAVED",sum(map(len,groups.values())))
