"""Batch static, non-colliding decoration cubes in the M5 art map.
Run only after preserving a copy of the source map and validating the 3-tile proof.
"""
from collections import defaultdict
from pathlib import Path
import json, math
import unreal as u

ea=u.get_editor_subsystem(u.EditorActorSubsystem)
levels=u.get_editor_subsystem(u.LevelEditorSubsystem)
world=u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
assert world.get_name()=="L_M5_Lobby_Art"
sub=u.get_engine_subsystem(u.SubobjectDataSubsystem)
api=u.SubobjectDataBlueprintFunctionLibrary
mat=u.load_asset("/Game/Environment/Lobby/Materials/M_LobbyBatch")
cube=u.load_asset("/Engine/BasicShapes/Cube.Cube")
assert mat and cube
all_actors=ea.get_all_level_actors()
blocks=[a for a in all_actors if a.get_class().get_name()=="GreyboxBlock"]
eligible=[a for a in blocks if not a.get_editor_property("block_collision") and not a.tags and a.get_attach_parent_actor() is None and not a.get_attached_actors()]
assert len(eligible)==1555
assert not any(a.get_actor_label().startswith("M5_Batch_Cell") for a in all_actors)
proof=next(a for a in all_actors if a.get_actor_label()=="M5_Batch_Proof")
groups=defaultdict(list)
manifest=[]
def surface_type(n):
    low=n.lower()
    if any(x in low for x in ("lamp_lens","lamplens","lens","shade","gold","accent","beacon","stripe","calllamp","canopylight","border","strip","inlay")):
        return "accent"
    if any(x in low for x in ("reception", "bark", "trunk","branch","seat")) and not any(x in low for x in ("paper","screen","lamp","logo","directory","monitor","base","gold","edge")):
        return "wood"
    if any(x in low for x in ("leaf","leaves","shrub","grass","paper","print")):
        return "organic"
    if any(x in low for x in ("landmark","shutter","gate","conduit","pipe","pier","column","grille","fixture","beam","trim")):
        return "metal"
    return "stone"
for a in eligible:
    t=a.get_actor_transform()
    p=a.get_actor_location()
    c=a.get_editor_property("block_color")
    shadow=bool(a.get_component_by_class(u.StaticMeshComponent).get_editor_property("cast_shadow"))
    category=surface_type(a.get_actor_label())
    key=(math.floor((p.x+1200)/800),math.floor((p.y+1500)/800),shadow)
    groups[key].append((a,t,c,category))
    manifest.append({"label":a.get_actor_label(),"folder":str(a.get_folder_path()),"position":[p.x,p.y,p.z],"rotation":[t.rotation.x,t.rotation.y,t.rotation.z,t.rotation.w],"scale":[t.scale3d.x,t.scale3d.y,t.scale3d.z],"color":[c.r,c.g,c.b,c.a],"shadow":shadow,"surface":category})
# Save original design data separately for later texture and layout changes.
manifest_path=Path(u.Paths.project_dir())/"Tools"/"m5_lobby_batch_manifest.json"
manifest_path.write_text(json.dumps(manifest,ensure_ascii=False,indent=2),encoding="utf-8")
created=[]
for key,group in sorted(groups.items()):
    gx,gy,shadow=key
    a=ea.spawn_actor_from_class(u.Actor,u.Vector(0,0,0),u.Rotator())
    a.set_actor_label(f"M5_Batch_Cell_{gx}_{gy}_{int(shadow)}")
    a.set_folder_path(u.Name("M5 Optimized Geometry"))
    # A SubobjectDataSubsystem instance component survives save and reload.
    h=sub.k2_gather_subobject_data_for_instance(a)[0]
    params=u.AddNewSubobjectParams(parent_handle=h,new_class=u.HierarchicalInstancedStaticMeshComponent)
    handle,err=sub.add_new_subobject(params)
    comp=api.get_associated_object(api.get_data(handle))
    assert isinstance(comp,u.HierarchicalInstancedStaticMeshComponent),str(err)
    comp.set_static_mesh(cube)
    comp.set_material(0,mat)
    comp.set_mobility(u.ComponentMobility.STATIC)
    comp.set_collision_profile_name("NoCollision")
    comp.set_cast_shadow(shadow)
    comp.set_num_custom_data_floats(8)
    indices=comp.add_instances([x[1] for x in group],True,True,False)
    assert len(indices)==len(group)
    for idx,(_,t,c,category) in zip(indices,group):
        data=(c.r,c.g,c.b,.9,.35,0.,0.,float({"stone":0,"wood":1,"metal":2,"organic":3,"accent":4}[category]))
        for j,value in enumerate(data):
            if not comp.set_custom_data_value(idx,j,float(value),idx==indices[-1] and j==7):
                raise RuntimeError(f"custom data {idx}:{j} failed")
        read=comp.get_instance_transform(idx,True)
        assert read and (read.translation-t.translation).length()<.01
        assert (read.scale3d-t.scale3d).length()<.001
    assert comp.get_instance_count()==len(group)
    created.append((a,comp,len(group)))
assert sum(n for _,_,n in created)==len(eligible)
# Source actors are removed after every new instance has been created and checked.
assert ea.destroy_actor(proof)
for a in eligible:
    assert ea.destroy_actor(a),a.get_name()
ea.set_selected_level_actors([])
levels.editor_invalidate_viewports()
print({"removed_independent_blocks":len(eligible),"instance_groups":len(created),"instances":sum(n for _,_,n in created),"retained_gameplay_blocks":len(blocks)-len(eligible),"total_actors":len(ea.get_all_level_actors()),"manifest":str(manifest_path)})


