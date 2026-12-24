import unreal as u
import random
from collections import Counter
V=u.Vector
ea=u.get_editor_subsystem(u.EditorActorSubsystem)
world=u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
path="/Game/Greybox/Maps/L_M6_Shopping_2F"
assert world.get_path_name().split(".")[0]==path, world.get_path_name()
existing={a.get_actor_label() for a in ea.get_all_level_actors()}
assert "M61_Art_Batch" not in existing
mat=u.load_asset("/Game/Environment/Lobby/Materials/M_LobbyBatch")
cube=u.load_asset("/Engine/BasicShapes/Cube.Cube")
assert mat and cube
rng=random.Random(6102)
parts=[]
# Coordinates are metres on the plan. Sizes and heights are centimetres.
def part(x,y,z,sx,sy,sz,c,kind=2,rough=.55,em=0,detail=.65,metal=0):
    assert min(sx,sy,sz)>0
    transform=u.Transform(location=V(5300+y*100,-1200+x*100,z),
        rotation=u.Rotator(),scale=V(sy/100,sx/100,sz/100))
    parts.append((transform,(*c,rough,em,detail,metal,float(kind))))
def tint(c,k): return tuple(v*k for v in c)
dark=(.045,.065,.078)
steel=(.19,.23,.25)
warm=(.72,.35,.065)
wood=(.38,.18,.075)
cyan=(.035,.56,.69)
# Individual inset floor tiles, with thin seams exposing the base slab.
for ix in range(24):
    for iy in range(20):
        c=(.26,.29,.29) if ix<5 or ix>=19 else (.19,.23,.24)
        if iy<3: c=(.25,.27,.24)
        part(ix+.5,iy+.5,.65,98.5,98.5,1.1,tint(c,rng.uniform(.89,1.10)),0,.74,0,.68)
# Wall skirting, upper trims and alternating inset panels along exterior walls.
for side in (.23,23.77):
    for n in range(20):
        y=n+.5
        part(side,y,18,4,96,30,dark,2,.4,0,.45,.3)
        part(side,y,360,5,98,12,warm,2,.42,.05,.4,.25)
for n in range(24):
    x=n+.5
    part(x,19.77,20,96,4,34,dark,2,.45)
    part(x,19.75,365,96,6,12,warm,2,.4,.04)
# South service island has inset wall panels, vertical ribs and a readable fascia.
for i in range(6):
    x=8.75+i
    part(x,3.98,170,88,4,220,tint(steel,.85 if i%2 else 1.0),2,.42,0,.48,.35)
    part(x-.46,3.95,165,5,7,260,dark,2,.38,0,.4,.4)
    part(x,3.94,285,85,8,9,warm,2,.42,.10,.4,.2)
# Rear and side island trim.
for i in range(6):
    x=10.25+i
    for y in (11.98,16.02):
        part(x,y,32,96,4,50,dark,2,.45)
        part(x,y,350,96,5,13,warm,2,.4,.05)
# Storefront ribs and fascia detailing above doors.
stores=[(4.5,3.4,1,(.10,.45,.28)),(4.5,16.6,1,(.52,.17,.30)),
        (19.5,16.6,-1,(.08,.32,.62)),(19.5,3.4,-1,(.03,.43,.58))]
for face,mid,normal,col in stores:
    front=face+normal*.035
    for off in (-3.05,-.35,.35,3.05):
        part(front,mid+off,150,6,7,285,dark,2,.38,0,.4,.45)
        for z in (20,285):
            part(front+normal*.035,mid+off,z,5,10,10,warm,2,.38,.05,.3,.3)
    for j in range(12):
        y=mid-2.75+j*.5
        part(front+normal*.10,y,374,5,32,5,col,4,.45,.18,.3)
    # Wall-side slat display backing, inset merchandise in distinct colour families.
    back=.38 if normal==1 else 23.62
    for j in range(5):
        y=mid-2+j
        part(back,y,155,5,85,225,dark,2,.42)
        for row in range(3):
            z=72+row*65
            part(back+normal*.05,y,z,12,84,6,wood,1,.65)
            for item in range(3):
                yy=y+(item-1)*.23
                color=([col,warm,steel] if normal==1 else [col,cyan,warm])[item]
                part(back+normal*.09,yy,z+19,9,17,30,tint(color,rng.uniform(.8,1.15)),2,.5,.015,.45)
# Pixel merchandise on top of existing long shelving and island displays.
for x,y,sx,sy in [(.925,3.425,.85,4.55),(.925,16.6,.85,4.6),
                    (23.225,3.45,1.05,4.5),(23,14.5,1.5,1),
                    (23,18.5,1.5,1),(12.75,15.4,5,.7)]:
    count=max(1,int(sy*3))
    for j in range(count):
        yy=y-sy*.38+sy*.76*(j+.5)/count
        xx=x+rng.uniform(-.18,.18)*sx
        c=rng.choice([warm,cyan,wood,(.53,.12,.09),(.30,.45,.20)])
        height=rng.choice([16,22,28])
        part(xx,yy,220+height/2,18,22,height,c,2,.48,.01,.5)
        part(xx,yy,220+height*.55,19,23,4,(.70,.64,.48),2,.6)
# Thin floor direction strips beside the entry, with gaps at crossings.
for x in (6.1,17.7):
    for y in [1.0,1.5,2.0,8.6,9.1,9.6,17.1,17.6,18.1]:
        part(x,y,1.5,8,28,1.2,warm,4,.5,.08,.25)
a=ea.spawn_actor_from_class(u.Actor,V(),u.Rotator())
a.set_actor_label("M61_Art_Batch")
a.set_folder_path(u.Name("M61 Art"))
sub=u.get_engine_subsystem(u.SubobjectDataSubsystem)
lib=u.SubobjectDataBlueprintFunctionLibrary
handle=sub.k2_gather_subobject_data_for_instance(a)[0]
h,err=sub.add_new_subobject(u.AddNewSubobjectParams(parent_handle=handle,new_class=u.HierarchicalInstancedStaticMeshComponent))
comp=lib.get_associated_object(lib.get_data(h))
assert isinstance(comp,u.HierarchicalInstancedStaticMeshComponent),str(err)
comp.set_static_mesh(cube)
comp.set_material(0,mat)
comp.set_mobility(u.ComponentMobility.STATIC)
comp.set_collision_profile_name("NoCollision")
comp.set_editor_property("cast_shadow",False)
comp.set_num_custom_data_floats(8)
ids=comp.add_instances([p[0] for p in parts],True,True,False)
assert len(ids)==len(parts)
for idx,(_,values) in zip(ids,parts):
    for j,value in enumerate(values):
        assert comp.set_custom_data_value(idx,j,float(value),idx==ids[-1] and j==7)
assert u.EditorAssetLibrary.save_asset(path,only_if_is_dirty=False)
print("M61_ART_SAVED",len(parts),comp.get_instance_count())
