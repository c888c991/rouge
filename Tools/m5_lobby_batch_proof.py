import unreal as u
from pathlib import Path
ea=u.get_editor_subsystem(u.EditorActorSubsystem)
world=u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
assert world.get_name()=="L_M5_Lobby_Art"
lib=u.MaterialEditingLibrary
assets=u.AssetToolsHelpers.get_asset_tools()
asset_path="/Game/Environment/Lobby/Materials/M_LobbyBatch"
mat=u.load_asset(asset_path)
if not mat:
    mat=assets.create_asset("M_LobbyBatch","/Game/Environment/Lobby/Materials",u.Material,u.MaterialFactoryNew())
    assert mat
    def node(cls,x,y): return lib.create_material_expression(mat,cls,x,y)
    def connect(s,d,name=""):
        if not lib.connect_material_expressions(s,"",d,name):
            assert lib.connect_material_expressions(s,"",d,"Input"),str((s,d,name))
    def data(i,default,y):
        n=node(u.MaterialExpressionPerInstanceCustomData,-900,y)
        n.set_editor_property("data_index",i)
        n.set_editor_property("const_default_value",default)
        vi=node(u.MaterialExpressionVertexInterpolator,-670,y)
        connect(n,vi)
        return vi
    r,g,b=[data(i,.5,200*i-500) for i in range(3)]
    rg=node(u.MaterialExpressionAppendVector,-450,-420)
    connect(r,rg,"A")
    connect(g,rg,"B")
    color=node(u.MaterialExpressionAppendVector,-240,-350)
    connect(rg,color,"A")
    connect(b,color,"B")
    rough=data(3,.9,200)
    em=data(4,.35,400)
    mul=node(u.MaterialExpressionMultiply,-100,400)
    connect(color,mul,"A")
    connect(em,mul,"B")
    assert lib.connect_material_property(color,"",u.MaterialProperty.MP_BASE_COLOR)
    assert lib.connect_material_property(rough,"",u.MaterialProperty.MP_ROUGHNESS)
    assert lib.connect_material_property(mul,"",u.MaterialProperty.MP_EMISSIVE_COLOR)
lib.set_material_usage(mat,u.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)
lib.recompile_material(mat)
assert u.EditorAssetLibrary.save_loaded_asset(mat)
# Add a real map-local HISM component to the generic actor using the editor subsystem.
sub=u.get_engine_subsystem(u.SubobjectDataSubsystem)
f=u.SubobjectDataBlueprintFunctionLibrary
a=ea.spawn_actor_from_class(u.Actor,u.Vector(),u.Rotator())
a.set_actor_label("M5_Batch_Proof")
a.set_folder_path(u.Name("M5 Optimized Geometry"))
h=sub.k2_gather_subobject_data_for_instance(a)[0]
p=u.AddNewSubobjectParams(parent_handle=h,new_class=u.HierarchicalInstancedStaticMeshComponent)
handle,err=sub.add_new_subobject(p)
print("component creation",str(err))
comp=f.get_associated_object(f.get_data(handle))
assert isinstance(comp,u.HierarchicalInstancedStaticMeshComponent),str(comp)
comp.set_static_mesh(u.load_asset("/Engine/BasicShapes/Cube.Cube"))
comp.set_material(0,mat)
comp.set_mobility(u.ComponentMobility.STATIC)
comp.set_collision_profile_name("NoCollision")
comp.set_num_custom_data_floats(5)
source=[q for q in ea.get_all_level_actors() if q.get_actor_label() in ("M5_Art_Tile_1_8","M5_Art_Tile_1_9","M5_Art_Tile_1_10")]
assert len(source)==3
indices=comp.add_instances([q.get_actor_transform() for q in source],True,True,False)
assert len(indices)==3
for index,q in zip(indices,source):
    c=q.get_editor_property("block_color")
    for j,val in enumerate((c.r,c.g,c.b,.9,.35)):
        assert comp.set_custom_data_value(index,j,float(val),j==4)
print({"proof_instances":comp.get_instance_count(),"actor_components":len(a.get_components_by_class(u.HierarchicalInstancedStaticMeshComponent)),"material":mat.get_path_name(),"transforms":[str(comp.get_instance_transform(i,True)) for i in indices]})

