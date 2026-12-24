"""Distant, non-colliding rooftop skyline. Run in L_M6_Rooftop."""
import math
import random
from collections import defaultdict
import unreal as u
V=u.Vector
world=u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
assert world.get_path_name().split(".")[0]=="/Game/Greybox/Maps/L_M6_Rooftop"
ea=u.get_editor_subsystem(u.EditorActorSubsystem)
assert not any(a.get_actor_label().startswith("M7_RoofCity_") for a in ea.get_all_level_actors())
folder="/Game/Environment/Security/Materials/MI_Control_"
mats=[u.load_asset(folder+s) for s in ("Dark","Slate","Steel","Ivory","Amber","Teal")]
assert all(mats)
rng=random.Random(7016)
groups=defaultdict(list)
def box(x,y,z,sx,sy,sz,k):
    groups[k].append(u.Transform(location=V(x,y,z),scale=V(sx/100,sy/100,sz/100)))
for ring,(radius,count) in enumerate(((8500,24),(14500,36))):
    for i in range(count):
        angle=2*math.pi*(i+.23*ring)/count
        rr=radius+rng.uniform(-380,380)
        x=42000+math.cos(angle)*rr
        y=math.sin(angle)*rr
        sx=rng.uniform(520,1050)*(1+.2*ring)
        sy=rng.uniform(520,1050)*(1+.2*ring)
        top=rng.randrange(-100,1300) if ring==0 else rng.randrange(300,2100)
        bottom=-3600
        box(x,y,(top+bottom)/2,sx,sy,top-bottom,1 if i%3 else 0)
        box(x,y,top+18,sx+35,sy+35,36,2)
        box(x,y,top+85,sx*.56,sy*.56,135,0 if i%2 else 2)
        if i%4==0:box(x,y,top+210,20,20,180,2)
        if ring==0:
            for z in range(-1000,int(top-80),155):
                if rng.random()<.14:continue
                for side in (-1,1):
                    box(x+side*(sx/2+2),y,z,4,sy*.68,25,2 if (i+z)%3 else 5)
                    box(x,y+side*(sy/2+2),z,sx*.68,4,25,2 if (i-z)%3 else 4)
sub=u.get_engine_subsystem(u.SubobjectDataSubsystem)
lib=u.SubobjectDataBlueprintFunctionLibrary
cube=u.load_asset("/Engine/BasicShapes/Cube.Cube")
total=0
for k,trs in sorted(groups.items()):
    a=ea.spawn_actor_from_class(u.Actor,V(),u.Rotator())
    a.set_actor_label("M7_RoofCity_"+str(k))
    h,err=sub.add_new_subobject(u.AddNewSubobjectParams(parent_handle=sub.k2_gather_subobject_data_for_instance(a)[0],new_class=u.HierarchicalInstancedStaticMeshComponent))
    c=lib.get_associated_object(lib.get_data(h))
    assert isinstance(c,u.HierarchicalInstancedStaticMeshComponent),str(err)
    c.set_static_mesh(cube);c.set_material(0,mats[k])
    c.set_collision_profile_name("NoCollision");c.set_editor_property("cast_shadow",False)
    assert len(c.add_instances(trs,True,True,False))==len(trs)
    total+=len(trs)
print("M7_ROOF_CITY_CREATED",total)

