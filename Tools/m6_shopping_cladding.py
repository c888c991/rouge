import unreal as u
from pathlib import Path
from collections import defaultdict
root=Path(u.Paths.project_dir())
src=(root/"docs/progress/阶段33-平面图生成与校核.py").read_text(encoding="utf-8-sig")
ns={}
exec(src[src.index("W,H ="):src.index("# Static geometric accessibility")],ns)
ea=u.get_editor_subsystem(u.EditorActorSubsystem)
world=u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
path="/Game/Greybox/Maps/L_M6_Shopping_2F"
assert world.get_path_name().split(".")[0]==path
assert not any(a.get_actor_label().startswith("M61_Cladding_") for a in ea.get_all_level_actors())
lib=u.MaterialEditingLibrary
master=u.load_asset("/Game/Environment/Shopping/Materials/M_ShoppingSurface")
tools=u.AssetToolsHelpers.get_asset_tools()
folder="/Game/Environment/Shopping/Materials"
colors=[(.16,.22,.24),(.24,.29,.29),(.34,.24,.15),(.08,.20,.23),(.52,.34,.13)]
groups=defaultdict(list)
V=u.Vector
def add(x,y,z,sx,sy,sz,k):
    groups[k].append(u.Transform(location=V(5300+y*100,-1200+x*100,z),rotation=u.Rotator(),scale=V(sy/100,sx/100,sz/100)))
for x1,y1,x2,y2 in ns["walls"]+ns["solid"]:
    # Cover long faces of the existing solid walls with recessed-looking panels.
    if x2-x1 >= y2-y1:
        length=x2-x1
        if length<.9:continue
        count=max(1,round(length/1.15))
        for i in range(count):
            x=x1+(i+.5)*length/count
            for y in (y1-.018,y2+.018):
                add(x,y,145,length/count*94,3,240, i%2)
                add(x,y,32,length/count*96,4,18,3)
                add(x,y,280,length/count*96,4,9,4)
    else:
        length=y2-y1
        if length<.9:continue
        count=max(1,round(length/1.15))
        for i in range(count):
            y=y1+(i+.5)*length/count
            for x in (x1-.018,x2+.018):
                add(x,y,145,3,length/count*94,240,i%2)
                add(x,y,32,4,length/count*96,18,3)
                add(x,y,280,4,length/count*96,9,4)
# Ceiling panels and cross beams.
for x in range(24):
    for y in range(20):
        add(x+.5,y+.5,402,98,98,4,0 if (x+y)%4 else 1)
for x in (4.5,8,16,19.5):
    add(x,10,385,15,1990,18,3)
cube=u.load_asset("/Engine/BasicShapes/Cube.Cube")
sub=u.get_engine_subsystem(u.SubobjectDataSubsystem)
sub_lib=u.SubobjectDataBlueprintFunctionLibrary
for k,transforms in groups.items():
    name="MI_Shopping_Trim_%d"%k
    mi=u.load_asset(folder+"/"+name)
    if not mi:mi=tools.create_asset(name,folder,u.MaterialInstanceConstant,u.MaterialInstanceConstantFactoryNew())
    lib.set_material_instance_parent(mi,master)
    lib.set_material_instance_vector_parameter_value(mi,"Tint",u.LinearColor(*colors[k],1))
    lib.update_material_instance(mi)
    assert u.EditorAssetLibrary.save_loaded_asset(mi)
    a=ea.spawn_actor_from_class(u.Actor,V(),u.Rotator())
    a.set_actor_label("M61_Cladding_%d"%k)
    h,err=sub.add_new_subobject(u.AddNewSubobjectParams(parent_handle=sub.k2_gather_subobject_data_for_instance(a)[0],new_class=u.HierarchicalInstancedStaticMeshComponent))
    comp=sub_lib.get_associated_object(sub_lib.get_data(h))
    assert isinstance(comp,u.HierarchicalInstancedStaticMeshComponent),str(err)
    comp.set_static_mesh(cube)
    comp.set_material(0,mi)
    comp.set_collision_profile_name("NoCollision")
    comp.set_editor_property("cast_shadow",False)
    assert len(comp.add_instances(transforms,True,True,False))==len(transforms)
assert u.EditorAssetLibrary.save_asset(path,only_if_is_dirty=False)
print("M61_CLADDING_SAVED",sum(len(v) for v in groups.values()))
