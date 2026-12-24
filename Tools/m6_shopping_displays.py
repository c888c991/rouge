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
actors=ea.get_all_level_actors()
assert not any(a.get_actor_label().startswith("M61_Display_") for a in actors)
for a in actors:
    if any(str(t).startswith("RougeSpawn_") or str(t)=="RougeZone_Shop" for t in a.get_editor_property("tags")):
        a.set_actor_hidden_in_game(True)
        mesh=a.get_component_by_class(u.StaticMeshComponent)
        if mesh: mesh.set_visibility(False)
V=u.Vector
groups=defaultdict(list)
def add(x,y,z,sx,sy,sz,k):
    groups[k].append(u.Transform(location=V(5300+y*100,-1200+x*100,z),rotation=u.Rotator(),scale=V(sy/100,sx/100,sz/100)))
# Shelf fronts on both sides of the existing high display fixtures.
for x1,y1,x2,y2 in ns["high"]:
    along_y=(y2-y1)>(x2-x1)
    length=(y2-y1) if along_y else (x2-x1)
    if length<1.3:continue
    count=max(1,int(length/.42))
    for side in (-1,1):
        edge=(x1 if side<0 else x2) if along_y else (y1 if side<0 else y2)
        def face(t,z,width,depth,height,k):
            if along_y: add(edge+side*depth/200,y1+t,z,depth,width,height,k)
            else: add(x1+t,edge+side*depth/200,z,width,depth,height,k)
        for z in (35,90,145,200):
            face(length/2,z,length*94,10,7,0)
        for row in range(3):
            for i in range(count):
                t=length*(i+.5)/count
                height=(24,31,27)[(i+row)%3]
                face(t,39+row*55+height/2,min(27,length*80/count),9,height,1+(i+row*2)%4)
                face(t,46+row*55,min(24,length*75/count),10,4,5)
lib=u.MaterialEditingLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
folder="/Game/Environment/Shopping/Materials"
master=u.load_asset(folder+"/M_ShoppingSurface")
palette=[(.08,.13,.15),(.54,.16,.10),(.04,.39,.48),(.65,.32,.065),(.30,.42,.18),(.72,.64,.43)]
sub=u.get_engine_subsystem(u.SubobjectDataSubsystem)
sl=u.SubobjectDataBlueprintFunctionLibrary
cube=u.load_asset("/Engine/BasicShapes/Cube.Cube")
for k,trs in groups.items():
    name="MI_Shopping_Goods_%d"%k
    mi=u.load_asset(folder+"/"+name)
    if not mi:mi=tools.create_asset(name,folder,u.MaterialInstanceConstant,u.MaterialInstanceConstantFactoryNew())
    lib.set_material_instance_parent(mi,master)
    lib.set_material_instance_vector_parameter_value(mi,"Tint",u.LinearColor(*palette[k],1))
    lib.update_material_instance(mi)
    assert u.EditorAssetLibrary.save_loaded_asset(mi)
    a=ea.spawn_actor_from_class(u.Actor,V(),u.Rotator())
    a.set_actor_label("M61_Display_%d"%k)
    h,err=sub.add_new_subobject(u.AddNewSubobjectParams(parent_handle=sub.k2_gather_subobject_data_for_instance(a)[0],new_class=u.HierarchicalInstancedStaticMeshComponent))
    c=sl.get_associated_object(sl.get_data(h))
    assert isinstance(c,u.HierarchicalInstancedStaticMeshComponent),str(err)
    c.set_static_mesh(cube)
    c.set_material(0,mi)
    c.set_collision_profile_name("NoCollision")
    c.set_editor_property("cast_shadow",False)
    assert len(c.add_instances(trs,True,True,False))==len(trs)
assert u.EditorAssetLibrary.save_asset(path,only_if_is_dirty=False)
print("M61_DISPLAY_SAVED", sum(len(v) for v in groups.values()))
