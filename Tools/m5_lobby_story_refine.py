import unreal as u
import json,math,re
from pathlib import Path
from collections import defaultdict
world=u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
assert world.get_name()=="L_M5_Lobby_Art"
ea=u.get_editor_subsystem(u.EditorActorSubsystem)
actors={a.get_actor_label():a for a in ea.get_all_level_actors()}
p=Path(u.Paths.project_dir())/"Tools"/"m5_lobby_batch_manifest.json"
entries=json.loads(p.read_text(encoding="utf-8"))
groups=defaultdict(list)
def key(e): return (math.floor((e["position"][0]+1200)/800),math.floor((e["position"][1]+1500)/800),e["shadow"])
for e in entries: groups[key(e)].append(e)
changed=0
for (gx,gy,shadow),items in groups.items():
    c=actors[f"M5_Batch_Cell_{gx}_{gy}_{int(shadow)}"].get_component_by_class(u.HierarchicalInstancedStaticMeshComponent)
    for i,e in enumerate(items):
        n=e["label"]
        if n.startswith("M5_Story_LiftDigit"):
            a,row,j=map(int,re.search(r"LiftDigit(\d+)_(\d+)_(\d+)",n).groups())
            e["position"]=[-1167,-108.4-(a*4+j)*3.2,358-row*4]
            e["scale"]=[.02,.027,.036]
        elif n.startswith("M5_Detail_Damage_Rubble2_") or n.startswith("M5_Detail_Damage_Rubble3_"):
            e["position"][0]+=148
        else: continue
        assert key(e)==(gx,gy,shadow)
        t=c.get_instance_transform(i,True)
        t.translation=u.Vector(*e["position"])
        t.scale3d=u.Vector(*e["scale"])
        assert c.update_instance_transform(i,t,True,True,True)
        changed+=1
p.write_text(json.dumps(entries,ensure_ascii=False,indent=2),encoding="utf-8")
print({"refined_instances":changed})

