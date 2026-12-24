"""Attach one packed texture and per-surface roughness to the optimized M5 lobby material."""
from collections import defaultdict
from pathlib import Path
import json, math
import unreal as u
lib=u.MaterialEditingLibrary
ea=u.get_editor_subsystem(u.EditorActorSubsystem)
world=u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
assert world.get_name()=="L_M5_Lobby_Art"
mat=u.load_asset("/Game/Environment/Lobby/Materials/M_LobbyBatch")
tex=u.load_asset("/Game/Environment/Lobby/Materials/T_LobbySurfacePatterns")
assert mat and tex
tex.set_editor_property("filter",u.TextureFilter.TF_NEAREST)
assert u.EditorAssetLibrary.save_loaded_asset(tex)
lib.delete_all_material_expressions(mat)
def node(cls,x,y): return lib.create_material_expression(mat,cls,x,y)
def con(s,d,name="",out=""):
    assert lib.connect_material_expressions(s,out,d,name),str((s.get_class().get_name(),d.get_class().get_name(),name,out,list(lib.get_material_expression_input_names(d))))
def data(i,default,y):
    n=node(u.MaterialExpressionPerInstanceCustomData,-1300,y)
    n.set_editor_property("data_index",i)
    n.set_editor_property("const_default_value",default)
    n.set_editor_property("desc",["Red","Green","Blue","Roughness","Emissive","Pattern strength","Metallic","Surface class"][i])
    vi=node(u.MaterialExpressionVertexInterpolator,-1075,y)
    con(n,vi)
    return vi
r,g,b=[data(i,.5,200*i-750) for i in range(3)]
rg=node(u.MaterialExpressionAppendVector,-865,-670)
con(r,rg,"A"); con(g,rg,"B")
color=node(u.MaterialExpressionAppendVector,-650,-650)
con(rg,color,"A"); con(b,color,"B")
rough=data(3,.8,-70)
em=data(4,.12,130)
detail=data(5,.6,330)
metal=data(6,0.,530)
kind=data(7,0.,730)
sample=node(u.MaterialExpressionTextureSample,-1300,1000)
sample.set_editor_property("texture",tex)
sample.set_editor_property("sampler_type",u.MaterialSamplerType.SAMPLERTYPE_MASKS)
# Two threshold comparisons select the appropriate packed channel without another texture sample.
def selector(x,y,threshold,lower_out,higher):
    n=node(u.MaterialExpressionIf,x,y)
    n.set_editor_property("const_b",threshold)
    names=list(lib.get_material_expression_input_names(n))
    # If inputs are ordered A, B, A > B, A == B, A < B.
    assert len(names)==5,str(names)
    con(kind,n,names[0])
    if isinstance(higher,str): con(sample,n,names[2],higher); con(sample,n,names[3],higher)
    else: con(higher,n,names[2]); con(higher,n,names[3])
    con(sample,n,names[4],lower_out)
    return n
wood_or_metal=selector(-850,970,1.5,"G","B")
pattern=selector(-620,880,.5,"R",wood_or_metal)
factor=node(u.MaterialExpressionMultiply,-400,880)
factor.set_editor_property("const_b",2.0)
con(pattern,factor,"A")
blend=node(u.MaterialExpressionLinearInterpolate,-180,680)
blend.set_editor_property("const_a",1.)
con(factor,blend,"B")
con(detail,blend,"Alpha")
final_color=node(u.MaterialExpressionMultiply,100,-480)
con(color,final_color,"A")
con(blend,final_color,"B")
glow=node(u.MaterialExpressionMultiply,100,40)
con(color,glow,"A"); con(em,glow,"B")
assert lib.connect_material_property(final_color,"",u.MaterialProperty.MP_BASE_COLOR)
assert lib.connect_material_property(rough,"",u.MaterialProperty.MP_ROUGHNESS)
assert lib.connect_material_property(metal,"",u.MaterialProperty.MP_METALLIC)
assert lib.connect_material_property(glow,"",u.MaterialProperty.MP_EMISSIVE_COLOR)
lib.set_material_usage(mat,u.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)
lib.recompile_material(mat)
assert u.EditorAssetLibrary.save_loaded_asset(mat)
# Update material values independently of instance transforms.
manifest=json.loads((Path(u.Paths.project_dir())/"Tools"/"m5_lobby_batch_manifest.json").read_text(encoding="utf-8"))
groups=defaultdict(list)
for entry in manifest:
    x,y,z=entry["position"]
    groups[(math.floor((x+1200)/800),math.floor((y+1500)/800),entry["shadow"])].append(entry)
actors={a.get_actor_label():a for a in ea.get_all_level_actors()}
surface_counts=defaultdict(int)
for (gx,gy,shadow),group in groups.items():
    o=actors[f"M5_Batch_Cell_{gx}_{gy}_{int(shadow)}"]
    c=o.get_component_by_class(u.HierarchicalInstancedStaticMeshComponent)
    assert c.get_instance_count()==len(group)
    for index,entry in enumerate(group):
        name=entry["label"].lower()
        category=entry["surface"]
        roughness,emissive,amount,metallic={
            "stone":(.72,.16,.68,0.),
            "wood":(.62,.13,.74,0.),
            "metal":(.44,.12,.58,.28),
            "organic":(.86,.12,.28,0.),
            "accent":(.55,.43,.12,0.)
        }[category]
        if "art_tile" in name:
            roughness,amount,emissive=.48,.78,.17
        if any(x in name for x in ("lens","lampshade","canopylight","cablamp","calllamp")):
            emissive=1.4
        if "art_cassette" in name:
            roughness,emissive=.84,.13
        if "planter_leaf" in name:
            emissive=.15
        vals=tuple(entry.get("material_values",(roughness,emissive,amount,metallic)))
        for j,value in enumerate(vals,3):
            assert c.set_custom_data_value(index,j,value,index==len(group)-1 and j==6)
        surface_counts[category]+=1
print({"surface_counts":dict(surface_counts),"material_nodes":lib.get_num_material_expressions(mat),"texture":tex.get_path_name(),"instance_count":len(manifest)})



