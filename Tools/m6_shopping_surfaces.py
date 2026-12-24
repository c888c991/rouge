import unreal as u
from collections import Counter, defaultdict
from pathlib import Path
root=Path(u.Paths.project_dir())
src=(root/"Tools/m6_shopping_art.py").read_text(encoding="utf-8-sig")
src=src[:src.index('a=ea.spawn_actor_from_class(u.Actor,V(),u.Rotator())')]
src=src.replace('assert "M61_Art_Batch" not in existing','')
ns={}
exec(src,ns)
parts=ns["parts"]
ea=ns["ea"]
path=ns["path"]
V=u.Vector
lib=u.MaterialEditingLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
folder="/Game/Environment/Shopping/Materials"
u.EditorAssetLibrary.make_directory(folder)
master=u.load_asset(folder+"/M_ShoppingSurface")
if not master:
    master=tools.create_asset("M_ShoppingSurface",folder,u.Material,u.MaterialFactoryNew())
    def node(cls,x,y):return lib.create_material_expression(master,cls,x,y)
    def connect(a,out,b,inp):assert lib.connect_material_expressions(a,out,b,inp)
    tint=node(u.MaterialExpressionVectorParameter,-600,-300)
    tint.set_editor_property("parameter_name","Tint")
    tint.set_editor_property("default_value",u.LinearColor(.3,.3,.3,1))
    tex=node(u.MaterialExpressionTextureSample,-900,200)
    tex.set_editor_property("texture",u.load_asset("/Game/Environment/Lobby/Materials/T_LobbySurfacePatterns"))
    tex.set_editor_property("sampler_type",u.MaterialSamplerType.SAMPLERTYPE_MASKS)
    scale=node(u.MaterialExpressionMultiply,-620,200)
    scale.set_editor_property("const_b",.55)
    connect(tex,"R",scale,"A")
    bias=node(u.MaterialExpressionAdd,-410,200)
    bias.set_editor_property("const_b",.7)
    connect(scale,"",bias,"A")
    mul=node(u.MaterialExpressionMultiply,-160,-100)
    connect(tint,"",mul,"A")
    connect(bias,"",mul,"B")
    assert lib.connect_material_property(mul,"",u.MaterialProperty.MP_BASE_COLOR)
    rough=node(u.MaterialExpressionConstant,0,300)
    rough.set_editor_property("r",.58)
    assert lib.connect_material_property(rough,"",u.MaterialProperty.MP_ROUGHNESS)
    lib.set_material_usage(master,u.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)
    lib.recompile_material(master)
    assert u.EditorAssetLibrary.save_loaded_asset(master)
colors=Counter(tuple(round(v*10)/10 for v in vals[:3]) for _,vals in parts)
palette=[c for c,_ in colors.most_common(20)]
groups=defaultdict(list)
for tr,vals in parts:
    c=tuple(vals[:3])
    best=min(palette,key=lambda p:sum((a-b)**2 for a,b in zip(c,p)))
    groups[best].append(tr)
cube=u.load_asset("/Engine/BasicShapes/Cube.Cube")
new=[]
for actor in list(ea.get_all_level_actors()):
    if actor.get_actor_label().startswith("M61_Surface_"):
        ea.destroy_actor(actor)
for i,(color,transforms) in enumerate(groups.items()):
    name="MI_Shopping_%02d"%i
    mi=u.load_asset(folder+"/"+name)
    if not mi:
        mi=tools.create_asset(name,folder,u.MaterialInstanceConstant,u.MaterialInstanceConstantFactoryNew())
    lib.set_material_instance_parent(mi,master)
    lib.set_material_instance_vector_parameter_value(mi,"Tint",u.LinearColor(*color,1))
    lib.update_material_instance(mi)
    assert u.EditorAssetLibrary.save_loaded_asset(mi)
    a=ea.spawn_actor_from_class(u.Actor,V(),u.Rotator())
    a.set_actor_label("M61_Surface_%02d"%i)
    sub=u.get_engine_subsystem(u.SubobjectDataSubsystem)
    libsub=u.SubobjectDataBlueprintFunctionLibrary
    handle=sub.k2_gather_subobject_data_for_instance(a)[0]
    h,err=sub.add_new_subobject(u.AddNewSubobjectParams(parent_handle=handle,new_class=u.HierarchicalInstancedStaticMeshComponent))
    comp=libsub.get_associated_object(libsub.get_data(h))
    assert isinstance(comp,u.HierarchicalInstancedStaticMeshComponent),str(err)
    comp.set_static_mesh(cube)
    comp.set_material(0,mi)
    comp.set_collision_profile_name("NoCollision")
    comp.set_editor_property("cast_shadow",False)
    ids=comp.add_instances(transforms,True,True,False)
    assert len(ids)==len(transforms)
    new.append(a)
old=next(a for a in ea.get_all_level_actors() if a.get_actor_label()=="M61_Art_Batch")
ea.destroy_actor(old)
assert u.EditorAssetLibrary.save_asset(path,only_if_is_dirty=False)
print("M61_SURFACES_SAVED", len(new), sum(len(v) for v in groups.values()))


