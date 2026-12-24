"""Add visual storytelling details using the existing 26 HISM components.
No new actors, lights, mesh assets or texture assets are created.
"""
import json, math, random
from collections import defaultdict
from pathlib import Path
import unreal as u

V=u.Vector
ea=u.get_editor_subsystem(u.EditorActorSubsystem)
world=u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
assert world.get_name()=="L_M5_Lobby_Art"
manifest_path=Path(u.Paths.project_dir())/"Tools"/"m5_lobby_batch_manifest.json"
manifest=json.loads(manifest_path.read_text(encoding="utf-8"))
assert len(manifest)==1555
assert not any(e["label"].startswith("M5_Story_") for e in manifest)
actors={a.get_actor_label():a for a in ea.get_all_level_actors()}
def grid(p,shadow):
    return (math.floor((p[0]+1200)/800),math.floor((p[1]+1500)/800),bool(shadow))
def group_actor(key):
    x,y,shadow=key
    return actors[f"M5_Batch_Cell_{x}_{y}_{int(shadow)}"].get_component_by_class(u.HierarchicalInstancedStaticMeshComponent)
groups=defaultdict(list)
for e in manifest: groups[grid(e["position"],e["shadow"])].append(e)
for k,items in groups.items(): assert group_actor(k).get_instance_count()==len(items)
new=[]
rng=random.Random(2403)
dark=(.045,.052,.058)
frame=(.10,.115,.125)
glass=(.13,.21,.25)
steel=(.21,.235,.24)
warm=(.78,.29,.025)
redrust=(.24,.075,.023)
yellow=(.85,.47,.055)
cyan=(.035,.75,.86)
stone=(.19,.19,.17)
def add(name,p,size,color,kind="metal",shadow=False,yaw=0,pitch=0,roll=0,rough=None,em=None,amount=None,metal=None):
    assert all(v>=1 for v in size)
    defaults={"metal":(.40,.12,.50,.28,2),"stone":(.74,.12,.60,0.,0),"wood":(.64,.12,.75,0.,1),"organic":(.87,.10,.20,0.,3),"accent":(.5,.55,.08,0.,4)}
    r,e,d,m,t=defaults[kind]
    vals=[r if rough is None else rough,e if em is None else em,d if amount is None else amount,m if metal is None else metal,t]
    key=grid(p,shadow)
    if key not in groups:
        shadow=True
        key=grid(p,True)
    assert key in groups
    tr=u.Transform(location=V(*p),rotation=u.Rotator(pitch=pitch,yaw=yaw,roll=roll),scale=V(*(v/100 for v in size)))
    entry={"label":"M5_Story_"+name,"folder":"M5 Environment Story","position":list(p),"rotation":[tr.rotation.x,tr.rotation.y,tr.rotation.z,tr.rotation.w],"scale":[tr.scale3d.x,tr.scale3d.y,tr.scale3d.z],"color":[*color,1],"shadow":shadow,"surface":kind,"material_values":vals[:4]}
    new.append((key,tr,entry,vals))
# Architectural clerestory: opaque service glazing with alternating pane shades and frames.
# Existing wall architecture and collision stay behind the panels.
for s in (-1,1):
    for i,x in enumerate((-865,-560,760,980)):
        yp=s*1482
        def side(n,offset,z,w,h,c,depth=5,kind="metal",front=0,em=None,rough=None):
            add(f"WindowSide{s}_{i}_{n}",(x+offset,yp-s*front,z),(w,depth,h),c,kind,False,em=em,rough=rough)
        side("Back",0,419,224,145,dark,12)
        for j,offset in enumerate((-72,0,72)):
            tint=rng.uniform(.83,1.12)
            side(f"Glass{j}",offset,419,67,122,tuple(c*tint for c in glass),6,front=8,em=.09,rough=.22)
            side(f"Reflection{j}",offset-18,443,4,58,(.24,.32,.35),3,front=13,em=.13,rough=.25)
        for q in (-1,1):
            side(f"Frame{q}",q*111,419,9,145,frame,10,front=10)
            side(f"Sill{q}",0,419+q*72,231,9,frame,10,front=10)
        for j,off in enumerate((-36,36)):
            side(f"Mullion{j}",off,419,6,126,dark,8,front=11)
        side("LowerBar",0,394,217,5,frame,8,front=11)
        if i==1 and s==-1 or i==2 and s==1:
            for j,(off,z) in enumerate([(-73,448),(-62,437),(-53,427),(-44,417),(-37,407)]):
                side(f"Crack{j}",off,z,13,10,(.055,.080,.09),3,front=14,em=.06)
# North entrance upper maintenance grilles and dark frames.
for s in (-1,1):
    y=s*845
    add(f"NorthGrille{s}_Back",(1187,y,415),(8,292,112),dark,"metal",False)
    for j in range(7):
        add(f"NorthGrille{s}_Slat{j}",(1180,y,371+j*14),(5,270,7),steel,"metal",False,rough=.56)
    for off in (-141,141):
        add(f"NorthGrille{s}_Edge{off}",(1177,y+off,415),(8,7,120),frame)
# Wall hazard marking near each spawn. The bright green/blue gameplay markers stay clear.
for key,x,y,dx,dy in [("A",1195,0,-1,0),("B",155,-1495,0,1),("C",155,1495,0,-1)]:
    def gate(name,d,off,z,w,h,col,kind="metal",em=None):
        p=(x+dx*d+dy*off,y+dy*d-dx*off,z)
        size=(5,w,h) if dx else (w,5,h)
        add(f"Gate{key}_{name}",p,size,col,kind,False,em=em)
    for side in (-1,1):
        gate(f"Plate{side}",24,side*205,217,31,61,dark)
        for j in range(4):
            gate(f"Stripe{side}_{j}",27,side*205+(-8 if j%2==0 else 8),196+j*14,12,9,yellow,"accent",.3)
        gate(f"Fastener{side}",22,side*159,75,8,12,steel)
    # Small rust/chipped paint pixels on the bottom of the shutter, away from the letter.
    for j in range(8):
        off=rng.choice((-1,1))*rng.randint(83,128)
        z=rng.randint(24,90)
        gate(f"Rust{j}",13,off,z,rng.randint(8,19),rng.randint(5,12),redrust,"stone",.06)
# Shop supply symbol, made as emissive geometry rather than another real-time light.
add("ShopSignBacking",(-1173,550,345),(8,84,78),dark)
add("ShopSignInset",(-1168,550,345),(4,66,60),(.035,.17,.21),"metal",False,rough=.25,em=.17)
add("ShopCrossH",(-1165,550,345),(3,48,14),cyan,"accent",False,em=1.35)
add("ShopCrossV",(-1164,550,345),(3,14,48),cyan,"accent",False,em=1.35)
for s in (-1,1):
    add(f"ShopHeaderStrip{s}",(-1170,550+s*104,345),(6,95,6),(.03,.42,.56),"accent",False,em=.8)
# Elevator status display uses a tiny pixel 01 inside the previous dark badge.
digits=[["111","101","101","101","111"],["010","110","010","010","111"]]
for i,glyph in enumerate(digits):
    for row,line in enumerate(glyph):
        for j,ch in enumerate(line):
            if ch=="1":
                add(f"LiftDigit{i}_{row}_{j}",(-1167,-131+(i*4+j)*4.0,359-row*4.0),(2,3.6,3.6),(.10,.85,.66),"accent",False,em=1.2)
# Concentrated plaster loss and block debris near the wall. No prop is placed in the main path,
# elevator call area, shop area, or a spawn anchor.
clusters=[(1148,-245),(1148,245),(370,-1442),(-55,1442),(930,-1427),(-970,1426)]
for i,(cx,cy) in enumerate(clusters):
    for j in range(6):
        x=cx+rng.randint(-24,24); y=cy+rng.randint(-24,24)
        h=rng.randint(8,22)
        col=tuple(v*rng.uniform(.75,1.22) for v in stone)
        add(f"Rubble{i}_{j}",(x,y,h/2),(rng.randint(10,23),rng.randint(11,24),h),col,"stone",True,yaw=rng.randrange(0,90,15))
    for j in range(3):
        x=cx+rng.randint(-32,32); y=cy+rng.randint(-32,32)
        add(f"Dust{i}_{j}",(x,y,.35),(rng.randint(12,29),rng.randint(13,27),1),(.13,.12,.10),"stone",False,yaw=rng.randrange(0,90,30),em=.08)
# Enlarge the existing local ceiling damage by changing three slab tiles in place.
# Keep their batch keys stable so manifest order remains correct.
adjusted=0
for k,items in groups.items():
    c=group_actor(k)
    for index,e in enumerate(items):
        if e["label"] not in ("M5_Art_Cassette_7_3","M5_Art_Cassette_8_4","M5_Art_Cassette_9_2"): continue
        p=e["position"]
        x,y,z=p
        new_p=(x+44,y,515)
        assert grid(new_p,e["shadow"])==k
        t=u.Transform(location=V(*new_p),rotation=u.Rotator(),scale=V(.65,2.42,.12))
        assert c.update_instance_transform(index,t,True,True,True)
        e["position"]=list(new_p)
        e["rotation"]=[t.rotation.x,t.rotation.y,t.rotation.z,t.rotation.w]
        e["scale"]=[t.scale3d.x,t.scale3d.y,t.scale3d.z]
        adjusted+=1
        for j in range(2):
            add(f"DroppedTile_{e['label']}_{j}",(x-43+j*30,y-55+j*74,485-j*8),(48,77,10),(.13,.14,.13),"stone",True,yaw=8*j,pitch=-6*j)
# Exposed cable conduits and steel support profiles in the damaged ceiling bay.
for i,(p,d) in enumerate([((835,-875,537),(410,8,11)),((835,-911,535),(410,8,11)),((835,-946,534),(410,9,9)),((655,-875,515),(11,11,47)),((1040,-911,504),(10,10,59)),((790,-800,531),(340,13,13))]):
    add(f"CeilingCable{i}",p,d,redrust if i in (0,1,3,4) else steel,"metal",True,em=.06)
# Add all new placements to existing HISM components, then extend the editable manifest.
pending=defaultdict(list)
for k,tr,e,vals in new: pending[k].append((tr,e,vals))
for k,items in pending.items():
    comp=group_actor(k)
    old=comp.get_instance_count()
    ids=comp.add_instances([t for t,_,_ in items],True,True,False)
    assert len(ids)==len(items) and list(ids)==list(range(old,old+len(items)))
    for index,(t,e,vals) in zip(ids,items):
        color=e["color"]
        data=(*color[:3],*vals)
        assert len(data)==8
        for j,value in enumerate(data):
            assert comp.set_custom_data_value(index,j,float(value),index==ids[-1] and j==7)
        p=comp.get_instance_transform(index,True)
        assert p and (p.translation-t.translation).length()<.015
        manifest.append(e)
    assert comp.get_instance_count()==old+len(items)
manifest_path.write_text(json.dumps(manifest,ensure_ascii=False,indent=2),encoding="utf-8")
print({"new_instances":len(new),"modified_ceiling_tiles":adjusted,"used_groups":len(pending),"total_art_instances":len(manifest),"groups":len(groups),"actors":len(ea.get_all_level_actors())})

