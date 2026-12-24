"""Finish exposed rooftop approach without covering the landing markings."""
import unreal as u
from random import Random
V=u.Vector
world=u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
assert world.get_path_name().split('.')[0]=='/Game/Greybox/Maps/L_M6_Rooftop'
actors=u.get_editor_subsystem(u.EditorActorSubsystem)
assert not any(a.get_actor_label()=='M7_RoofFinish' for a in actors.get_all_level_actors())
actor=actors.spawn_actor_from_class(u.Actor,V(),u.Rotator())
actor.set_actor_label('M7_RoofFinish')
sub=u.get_engine_subsystem(u.SubobjectDataSubsystem)
h,e=sub.add_new_subobject(u.AddNewSubobjectParams(parent_handle=sub.k2_gather_subobject_data_for_instance(actor)[0],new_class=u.HierarchicalInstancedStaticMeshComponent))
library=u.SubobjectDataBlueprintFunctionLibrary
c=library.get_associated_object(library.get_data(h))
c.set_static_mesh(u.load_asset('/Engine/BasicShapes/Cube.Cube'))
c.set_material(0,u.load_asset('/Game/Environment/Lobby/Materials/M_LobbyBatch'))
c.set_collision_profile_name('NoCollision')
c.set_cast_shadow(False)
c.set_num_custom_data_floats(8)
r=Random(5)
transforms=[]
for x in range(40500,43501,100):
    for y in range(-1100,1101,100):
        if 41250<x<42750 and abs(y)<760: continue
        transforms.append(u.Transform(location=V(x,y,3.5),scale=V(.98,.98,.015)))
indices=c.add_instances(transforms,True,True,False)
for index in indices:
    k=r.uniform(.88,1.10)
    for slot,value in enumerate((.20*k,.26*k,.29*k,.68,.015,.68,0,0)):
        assert c.set_custom_data_value(index,slot,value,index==indices[-1] and slot==7)
print('Roof finish',len(indices))
