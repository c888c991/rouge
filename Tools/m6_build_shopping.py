import unreal as u
from pathlib import Path
root = Path(r"E:/workbudy/spaces/2026_12_20_20-36-00/rouge")
source = (root / "docs/progress/阶段33-平面图生成与校核.py").read_text(encoding="utf-8-sig")
geometry = source[source.index("W,H ="):source.index("# Static geometric accessibility")]
ns = {}
exec(geometry, ns)
V = u.Vector
levels = u.get_editor_subsystem(u.LevelEditorSubsystem)
actors = u.get_editor_subsystem(u.EditorActorSubsystem)
editor = u.get_editor_subsystem(u.UnrealEditorSubsystem)
path = "/Game/Greybox/Maps/L_M6_Shopping_2F"
block = u.load_class(None, "/Script/Rouge.GreyboxBlock")
if u.EditorAssetLibrary.does_asset_exist(path): raise RuntimeError("Target exists")
if not levels.new_level(path): raise RuntimeError("Cannot create map")
def spawn(cls, pos, name):
    a = actors.spawn_actor_from_class(cls, V(*pos), u.Rotator())
    a.set_actor_label("M61_" + name)
    return a
# Plan east -> UE +Y; plan north -> UE +X. Local door at world X=5300.
def box(name,x,y,z,sx,sy,sz,color,collision=True,tag=None):
    a=spawn(block,(5300+y*100, -1200+x*100,z),name)
    a.set_editor_property("block_size",V(sy*100,sx*100,sz))
    a.set_editor_property("block_color",u.LinearColor(*color,1))
    a.set_editor_property("block_collision",collision)
    if tag: a.set_editor_property("tags",[u.Name(tag)])
    a.refresh_block()
    return a
wall=(.19,.25,.29)
high=(.48,.29,.13)
low=(.72,.49,.22)
solid=(.24,.32,.35)
mint=(.03,.76,.52)
blue=(.025,.42,.92)
red=(.90,.065,.035)
box("Floor",12,10,-10,24,20,20,(.42,.44,.42))
for group,color in [("walls",wall),("solid",solid),("high",high),("low",low)]:
    for i,(x1,y1,x2,y2) in enumerate(ns[group]):
        height={"walls":400,"solid":300,"high":220,"low":105}[group]
        box(group+str(i),(x1+x2)/2,(y1+y2)/2,height/2,x2-x1,y2-y1,height,color)
# Cab matches the first floor transform, centered at X=5100 Y=0.
def worldbox(name,pos,size,color,collision=True,tag=None):
    a=spawn(block,pos,name)
    a.set_editor_property("block_size",V(*size))
    a.set_editor_property("block_color",u.LinearColor(*color,1))
    a.set_editor_property("block_collision",collision)
    if tag:a.set_editor_property("tags",[u.Name(tag)])
    a.refresh_block()
    return a
worldbox("CabFloor",(5100,0,-10),(400,400,20),wall,True,"RougeLift_Cab")
worldbox("CabRear",(4890,0,160),(20,440,320),wall)
worldbox("Header",(5290,0,420),(20,300,260),wall)
for side in (-1,1):
    worldbox("CabSide"+str(side),(5100,side*210,160),(400,20,320),wall)
    worldbox("Door"+str(side),(5290,side*75,145),(12,150,290),wall,True,"RougeLift_Left" if side<0 else "RougeLift_Right")
worldbox("Call",(5425,0,1),(246,484,2),mint,False,"RougeLift_Call")
for name,x,y in [("A",12.75,18.2),("B",1.8,8.2),("C",22.5,8.1)]:
    box("Spawn"+name,x,y,1,.7,.7,2,red,False,"RougeSpawn_"+name)
box("ShopZone",21.175,3.4,1,2.75,5,2,blue,False,"RougeZone_Shop")
nav=spawn(u.NavMeshBoundsVolume,(6300,0,200),"Navigation")
nav.set_actor_scale3d(V(24,28,5))
sun=spawn(u.DirectionalLight,(6000,0,800),"Light")
sun.get_component_by_class(u.DirectionalLightComponent).set_mobility(u.ComponentMobility.MOVABLE)
sun.get_component_by_class(u.DirectionalLightComponent).set_editor_property("intensity",5)
spawn(u.SkyAtmosphere,(6000,0,0),"Atmosphere")
sky=spawn(u.SkyLight,(6000,0,350),"Sky")
sky.get_component_by_class(u.SkyLightComponent).set_editor_property("real_time_capture",True)
if not levels.save_current_level(): raise RuntimeError("Save failed")
print("M61_MAP_SAVED",path)
