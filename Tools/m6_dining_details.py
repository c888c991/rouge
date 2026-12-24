import unreal as u
import math
from collections import defaultdict
V=u.Vector
levels=u.get_editor_subsystem(u.LevelEditorSubsystem)
ea=u.get_editor_subsystem(u.EditorActorSubsystem)
path="/Game/Greybox/Maps/L_M6_Dining_3F"
assert levels.load_level(path)
assert not any(a.get_actor_label().startswith("M62_Detail_") for a in ea.get_all_level_actors())
block=u.load_class(None,"/Script/Rouge.GreyboxBlock")
def pos(x,y,z):return V(15100+y*100,x*100,z)
tables=[a for a in ea.get_all_level_actors() if a.get_actor_label()=="M62_StageTable"]
assert len(tables)==2,len(tables)
for a in tables:
    p=a.get_actor_location()
    a.set_actor_location(V(p.x,p.y,205),False,False)
    a.set_editor_property("block_size",V(180,100,10))
    a.refresh_block()
def solid(x,y,z,sx,sy,sz,col):
    a=ea.spawn_actor_from_class(block,pos(x,y,z),u.Rotator())
    a.set_actor_label("M62_Detail_Solid")
    a.set_editor_property("block_size",V(sy*100,sx*100,sz))
    a.set_editor_property("block_color",u.LinearColor(*col,1))
    a.refresh_block()
for x in (-2.7,2.7):
    solid(x,0,160,.22,.35,80,(.16,.19,.22))
    for y in (-1.35,1.35):
        solid(x,y,145,.65,.65,50,(.28,.14,.07))
groups=defaultdict(list)
def add(x,y,z,sx,sy,sz,k):
    groups[k].append(u.Transform(location=pos(x,y,z),scale=V(sy/100,sx/100,sz/100)))
# Platform fascia panels and table legs / chair upholstery.
for x in range(-4,4):
    if x in (-2,-1,0,1):continue
    for y in (-3.01,3.01):
        add(x+.5,y,62,86,4,78,2)
        add(x+.5,y,105,90,6,5,4)
for x in (-4.01,4.01):
    for y in range(-3,3):
        if y in (-2,-1,0,1):continue
        add(x,y+.5,64,4,86,78,2)
for x in (-2.7,2.7):
    for y in (-1.35,1.35):
        add(x,y,172,62,62,10,3)
        add(x,y+(.27 if y>0 else -.27),196,62,8,43,3)
        add(x,y,125,65,65,8,2)
# Food counters get striped awnings within their footprints.
for x,y,sx,sy in [(-12.5,6.25,3,4.5),(13,-2,2,4)]:
    for j in range(10):
        yy=y-sy/2+(j+.5)*sy/10
        add(x,yy,245,sx*100,sy*10,12,3 if j%2 else 1)
        add(x-sx/2,yy,232,8,sy*10,24,3 if j%2 else 1)
    for yy in (y-sy*.43,y+sy*.43):
        add(x,yy,193,5,5,100,4)
    add(x,y,253,sx*95,sy*98,5,4)
# Upholstered booth backs and seats inside existing footprints.
for x,y,sx,sy in [(-13,-2.5,2,7),(12.75,6,2.5,5)]:
    for side in (-1,1):
        xx=x+side*(sx/2-.18)
        add(xx,y,132,25,sy*92,46,3)
        add(x+side*(sx/2-.42),y,112,42,sy*92,12,1)
# Wall-mounted framed menu boards.
for x in (-15.9,15.9):
    for y in (-8,0,8):
        add(x,y,300,7,260,110,4)
        add(x+(.05 if x<0 else -.05),y,300,8,245,96,2)
        for z in (278,298,318):
            add(x+(.1 if x<0 else -.1),y, z,9,180 if z!=318 else 125,4,1)
# Hanging light rows above the room perimeter.
for x in (-10,10):
    for y in (-8,0,8):
        add(x,y,525,130,55,14,4)
        add(x,y,516,112,42,7,1)
        add(x,y,556,5,5,52,2)
sub=u.get_engine_subsystem(u.SubobjectDataSubsystem)
sl=u.SubobjectDataBlueprintFunctionLibrary
cube=u.load_asset("/Engine/BasicShapes/Cube.Cube")
mats=["MI_Shopping_00","MI_Shopping_01","MI_Shopping_02","MI_Shopping_Goods_0","MI_Shopping_Goods_3"]
for k,trs in groups.items():
    mat=u.load_asset("/Game/Environment/Shopping/Materials/"+mats[k])
    assert mat
    a=ea.spawn_actor_from_class(u.Actor,V(),u.Rotator())
    a.set_actor_label("M62_Detail_Art_"+str(k))
    h,err=sub.add_new_subobject(u.AddNewSubobjectParams(parent_handle=sub.k2_gather_subobject_data_for_instance(a)[0],new_class=u.HierarchicalInstancedStaticMeshComponent))
    c=sl.get_associated_object(sl.get_data(h))
    assert isinstance(c,u.HierarchicalInstancedStaticMeshComponent),str(err)
    c.set_static_mesh(cube);c.set_material(0,mat)
    c.set_collision_profile_name("NoCollision");c.set_editor_property("cast_shadow",False)
    assert len(c.add_instances(trs,True,True,False))==len(trs)
assert u.EditorAssetLibrary.save_asset(path,only_if_is_dirty=False)
print("M62_DETAIL_SAVED",sum(len(v) for v in groups.values()))
