import unreal as u
import random, math
from collections import defaultdict
V=u.Vector
ea=u.get_editor_subsystem(u.EditorActorSubsystem)
path="/Game/Greybox/Maps/L_M6_Dining_3F"
assert u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world().get_path_name().split(".")[0]==path
assert not any(a.get_actor_label().startswith("M62_Art_") for a in ea.get_all_level_actors())
groups=defaultdict(list)
rng=random.Random(6201)
def add(x,y,z,sx,sy,sz,k,pitch=0,yaw=0):
    groups[k].append(u.Transform(location=V(15100+y*100,x*100,z),rotation=u.Rotator(pitch=pitch,yaw=yaw),scale=V(sy/100,sx/100,sz/100)))
# Floor tiles and ceiling coffers.
for x in range(-17,17):
    for y in range(-13,13):
        k=0 if (x+y)%5 else 1
        add(x+.5,y+.5,.65,98,98,1.1,k)
        add(x+.5,y+.5,582,98,98,4,0 if (x+y)%4 else 2)
# Architectural cladding, skirting and cornice.
for side in (-1,1):
    for y in range(-12,13):
        add(side*16.77,y,245,4,94,420,0 if y%2 else 2)
        add(side*16.73,y,25,7,96,30,3)
        add(side*16.72,y,490,8,96,12,4)
for x in range(-16,17):
    for y in (12.77,-12.77):
        if y<0 and abs(x)<3:continue
        add(x,y,245,94,4,420,0 if x%2 else 2)
        add(x,y,25,96,7,30,3)
        add(x,y,490,96,8,12,4)
# Platform tile surface, stair nosings, ramp edge guides.
for x in range(-4,4):
    for y in range(-3,3):add(x+.5,y+.5,120.6,97,97,1,1 if (x+y)%2 else 2)
for s in (-1,1):
    for i in range(6):
        y=s*(5.1-(i+.5)*.35)
        add(0,y,20*(i+1)+.7,288,4,1.4,4)
    for y in (-1.4,1.4):
        add(s*6.4,y,61,5,480,2,4,pitch=math.degrees(math.atan2(1.2,4.8)),yaw=180 if s>0 else 0)
# Dining booths and counters: inset panels, upholstered backs and tabletop trims.
for x,y,sx,sy,top in [(-13,-2.5,2,7,110),(-12.5,6.25,3,4.5,150),(13,-2,2,4,100),(12.75,6,2.5,5,110)]:
    for side in (-1,1):
        xx=x+side*(sx/2+.015)
        add(xx,y,top-8,5,sy*95,12,4)
        add(xx,y,25,5,sy*95,15,3)
        count=max(1,int(sy/.65))
        for j in range(count):
            yy=y-sy*.45+(j+.5)*sy*.9/count
            add(xx,yy,top*.53,4,sy*65/count,top*.46,3 if j%2 else 2)
    add(x,y,top+2,sx*96,sy*96,4,1)
# Food trays and cups on existing fixtures and stage tables.
for x,y,sx,sy,z in [(-13,-2.5,2,7,110),(-12.5,6.25,3,4.5,150),(13,-2,2,4,100),(12.75,6,2.5,5,110),(-2.7,0,1,1.8,210),(2.7,0,1,1.8,210)]:
    count=max(2,int(sy*2))
    for j in range(count):
        yy=y-sy*.4+(j+.5)*sy*.8/count
        add(x,yy,z+5,32,26,6,3)
        add(x,yy,z+13,20,18,13,4 if j%2 else 5)
# Supply shop and lift frame trim.
for x in (10.1,13.9):
    add(x,-10.25,145,8,340,8,4)
for x in (-1.6,1.6):
    add(x,-12.78,150,8,6,290,4)
for x in range(-15,16,3):
    for y in (-10,10):
        add(x,y,568,180,50,8,4)
folder="/Game/Environment/Shopping/Materials/"
mats=["MI_Shopping_00","MI_Shopping_01","MI_Shopping_02","MI_Shopping_Goods_0","MI_Shopping_Goods_3","MI_Shopping_Goods_1"]
sub=u.get_engine_subsystem(u.SubobjectDataSubsystem)
sl=u.SubobjectDataBlueprintFunctionLibrary
cube=u.load_asset("/Engine/BasicShapes/Cube.Cube")
for k,trs in groups.items():
    mat=u.load_asset(folder+mats[k])
    assert mat,mats[k]
    a=ea.spawn_actor_from_class(u.Actor,V(),u.Rotator())
    a.set_actor_label("M62_Art_%d"%k)
    h,err=sub.add_new_subobject(u.AddNewSubobjectParams(parent_handle=sub.k2_gather_subobject_data_for_instance(a)[0],new_class=u.HierarchicalInstancedStaticMeshComponent))
    c=sl.get_associated_object(sl.get_data(h))
    assert isinstance(c,u.HierarchicalInstancedStaticMeshComponent),str(err)
    c.set_static_mesh(cube);c.set_material(0,mat)
    c.set_collision_profile_name("NoCollision")
    c.set_editor_property("cast_shadow",False)
    assert len(c.add_instances(trs,True,True,False))==len(trs)
def sign(name,text,x,y,z,yaw):
    a=ea.spawn_actor_from_class(u.TextRenderActor,V(15100+y*100,x*100,z),u.Rotator(yaw=yaw))
    a.set_actor_label("M62_Art_"+name)
    c=a.get_component_by_class(u.TextRenderComponent)
    c.set_text(text);c.set_world_size(42)
    c.set_horizontal_alignment(u.HorizTextAligment.EHTA_CENTER)
    c.set_text_render_color(u.Color(255,231,171,255))
sign("StageSign","EVENT  HALL",0,-3.04,85,180)
sign("FoodSign","FOOD  COURT",-12.5,3.95,125,180)
sign("SupplySign","SUPPLY",13.4,-10.25,135,90)
sign("LiftSign","LIFT  /  03",0,-12.78,365,0)
assert u.EditorAssetLibrary.save_asset(path,only_if_is_dirty=False)
print("M62_ART_SAVED",sum(len(v) for v in groups.values()))
