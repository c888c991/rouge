import unreal as u
from collections import defaultdict
ea=u.get_editor_subsystem(u.EditorActorSubsystem)
path="/Game/Greybox/Maps/L_M6_Shopping_2F"
world=u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
assert world.get_path_name().split(".")[0]==path
actors=ea.get_all_level_actors()
assert not any(a.get_actor_label().startswith("M61_Finish_") for a in actors)
for a in actors:
    if a.get_actor_label().startswith("M61_Detail_") and isinstance(a,u.TextRenderActor):
        a.get_component_by_class(u.TextRenderComponent).set_text_render_color(u.Color(255,244,209,255))
V=u.Vector
groups=defaultdict(list)
def add(x,y,z,sx,sy,sz,k):
    groups[k].append(u.Transform(location=V(5300+y*100,-1200+x*100,z),rotation=u.Rotator(),scale=V(sy/100,sx/100,sz/100)))
icons=[
["11111","10001","11111","01110","00100"],
["10001","11011","11111","01110","01110"],
["11111","10001","10101","10001","11111"],
["00100","01110","11111","01110","00100"]]
for i,(face,mid,normal) in enumerate([(4.5,3.4,1),(4.5,16.6,1),(19.5,16.6,-1),(19.5,3.4,-1)]):
    # Small block icons on the side of each sign, with striped projecting canopy.
    for row,line in enumerate(icons[i]):
        for col,b in enumerate(line):
            if b=="1":
                add(face+normal*.17,mid+2.25+(col-2)*.10,345+(2-row)*10,5,8,8,5)
    for j in range(24):
        y=mid-2.88+j*.25
        add(face+normal*.14,y,305,28,24,5,2 if j%2 else 5)
# Decorative bands and panels on the four shop counters.
for x,y in [(2.3,2.0),(2.3,15.3),(21.3,14.8),(21.3,3.4)]:
    for side in (-1,1):
        yy=y+side*.73
        add(x,yy,50,55,3,65,0)
        add(x,yy+side*.02,76,47,3,5,3)
    for side in (-1,1):
        xx=x+side*.325
        add(xx,y,50,3,130,65,0)
        for j in range(4):
            add(xx+side*.02,y-.48+j*.32,54,3,23,40,2)
sub=u.get_engine_subsystem(u.SubobjectDataSubsystem)
sl=u.SubobjectDataBlueprintFunctionLibrary
cube=u.load_asset("/Engine/BasicShapes/Cube.Cube")
folder="/Game/Environment/Shopping/Materials"
for k,trs in groups.items():
    mi=u.load_asset(folder+"/MI_Shopping_Goods_%d"%k)
    a=ea.spawn_actor_from_class(u.Actor,V(),u.Rotator())
    a.set_actor_label("M61_Finish_%d"%k)
    h,err=sub.add_new_subobject(u.AddNewSubobjectParams(parent_handle=sub.k2_gather_subobject_data_for_instance(a)[0],new_class=u.HierarchicalInstancedStaticMeshComponent))
    c=sl.get_associated_object(sl.get_data(h))
    assert isinstance(c,u.HierarchicalInstancedStaticMeshComponent),str(err)
    c.set_static_mesh(cube)
    c.set_material(0,mi)
    c.set_collision_profile_name("NoCollision")
    c.set_editor_property("cast_shadow",False)
    assert len(c.add_instances(trs,True,True,False))==len(trs)
assert u.EditorAssetLibrary.save_asset(path,only_if_is_dirty=False)
print("M61_FINISH_SAVED",sum(len(v) for v in groups.values()))
