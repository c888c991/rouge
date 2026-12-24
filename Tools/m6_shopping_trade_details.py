import unreal as u
from collections import defaultdict
ea=u.get_editor_subsystem(u.EditorActorSubsystem)
path="/Game/Greybox/Maps/L_M6_Shopping_2F"
assert u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world().get_path_name().split(".")[0]==path
assert not any(a.get_actor_label().startswith("M61_Trade_") for a in ea.get_all_level_actors())
groups=defaultdict(list)
V=u.Vector
def add(x,y,z,sx,sy,sz,k):
    groups[k].append(u.Transform(location=V(5300+y*100,-1200+x*100,z),rotation=u.Rotator(),scale=V(sy/100,sx/100,sz/100)))
# Pixel shirt silhouettes on the fashion shop rear wall above the rail.
shirt=["1100011","1110111","1111111","0111110","0111110","0111110","0111110"]
for y in (14.5,16.6,18.7):
    add(.27,y,293,6,96,75,0)
    for row,line in enumerate(shirt):
        for col,bit in enumerate(line):
            if bit=="1":add(.32,y+(col-3)*.09,315-row*7,5,8,6,1 if y<17 else 4)
# Electronics display screens and bezels on the east store wall.
for y in (14.3,15.8,17.3,18.8):
    add(23.70,y,285,8,115,65,0)
    add(23.64,y,286,5,99,49,2)
    for j in range(3):
        add(23.60,y-.3+j*.30,280+j*7,3,18,5,5)
# Convenience shelf labels and small bottle silhouettes.
for y in (1.5,2.5,3.5,4.5,5.5):
    add(.28,y,270,6,72,32,0)
    for j in range(3):
        add(.34,y-.22+j*.22,270,5,12,18,1+j)
# Supply cross above the counter.
for dy,dz in [(0,0),(-.13,0),(.13,0),(0,13),(0,-13)]:
    add(22.65,3.4+dy,235+dz,6,12,12,5)
sub=u.get_engine_subsystem(u.SubobjectDataSubsystem)
sl=u.SubobjectDataBlueprintFunctionLibrary
cube=u.load_asset("/Engine/BasicShapes/Cube.Cube")
for k,trs in groups.items():
    mi=u.load_asset("/Game/Environment/Shopping/Materials/MI_Shopping_Goods_%d"%k)
    a=ea.spawn_actor_from_class(u.Actor,V(),u.Rotator())
    a.set_actor_label("M61_Trade_%d"%k)
    h,err=sub.add_new_subobject(u.AddNewSubobjectParams(parent_handle=sub.k2_gather_subobject_data_for_instance(a)[0],new_class=u.HierarchicalInstancedStaticMeshComponent))
    c=sl.get_associated_object(sl.get_data(h))
    assert isinstance(c,u.HierarchicalInstancedStaticMeshComponent),str(err)
    c.set_static_mesh(cube)
    c.set_material(0,mi)
    c.set_collision_profile_name("NoCollision")
    c.set_editor_property("cast_shadow",False)
    assert len(c.add_instances(trs,True,True,False))==len(trs)
assert u.EditorAssetLibrary.save_asset(path,only_if_is_dirty=False)
print("M61_TRADE_SAVED",sum(len(v) for v in groups.values()))
