import unreal as u
import math, random
from pathlib import Path
V=u.Vector
levels=u.get_editor_subsystem(u.LevelEditorSubsystem)
ea=u.get_editor_subsystem(u.EditorActorSubsystem)
editor=u.get_editor_subsystem(u.UnrealEditorSubsystem)
path="/Game/Greybox/Maps/L_M6_Dining_3F"
assert not u.EditorAssetLibrary.does_asset_exist(path)
assert levels.new_level(path)
world=editor.get_editor_world()
assert world.get_path_name().split(".")[0]==path
block=u.load_class(None,"/Script/Rouge.GreyboxBlock")
def pos(x,y,z):return V(15100+y*100,x*100,z)
def box(name,x,y,z,sx,sy,sz,color,collision=True,tag=None):
    a=ea.spawn_actor_from_class(block,pos(x,y,z),u.Rotator())
    a.set_actor_label("M62_"+name)
    a.set_editor_property("block_size",V(sy*100,sx*100,sz))
    a.set_editor_property("block_color",u.LinearColor(*color,1))
    a.set_editor_property("block_collision",collision)
    if tag:a.set_editor_property("tags",[u.Name(tag)])
    a.refresh_block()
    return a
wall=(.19,.25,.29); dark=(.06,.09,.11); gold=(.72,.35,.065)
wood=(.38,.18,.075); teal=(.035,.56,.69); red=(.55,.13,.08)
box("Floor",0,0,-10,34,26,20,wall)
for x in (-16.9,16.9):box("SideWall",x,0,290,.2,26,580,wall)
box("NorthWall",0,12.9,290,34,.2,580,wall)
for x in (-9.25,9.25):box("SouthWall",x,-12.9,290,15.5,.2,580,wall)
box("Header",0,-12.9,435,3,.2,290,wall)
box("Stage",0,0,60,8,6,120,wood)
for side in (-1,1):
    for i in range(6):
        height=(i+1)*20
        box("Step",0,side*(5.1-(i+.5)*.35),height/2,3,.35,height,wood)
    # Rotated slab with a closed support beneath each ramp.
    a=ea.spawn_actor_from_class(block,pos(side*6.4,0,54),u.Rotator(pitch=math.degrees(math.atan2(1.2,4.8)),yaw=-90 if side>0 else 90))
    a.set_actor_label("M62_Ramp")
    a.set_editor_property("block_size",V(480,300,12))
    a.set_editor_property("block_color",u.LinearColor(*wall,1))
    a.refresh_block()
    for i in range(8):
        h=max(1,(i/8)*120-12)
        box("RampSupport",side*(8.8-(i+.5)*.6),0,h/2,.6,2.94,h,wall)
# Solid furniture footprints follow the approved plan.
for name,x,y,sx,sy,height,col in [
    ("WestBooth",-13,-2.5,2,7,110,wood),("FoodKiosk",-12.5,6.25,3,4.5,150,red),
    ("Buffet",13,-2,2,4,100,wood),("Lounge",12.75,6,2.5,5,110,teal),
    ("ShopCounter",13.4,-10.25,.7,2.7,105,teal)]:
    box(name,x,y,height/2,sx,sy,height,col)
# Stage tables remain inside the platform envelope.
for x in (-2.7,2.7):
    box("StageTable",x,0,165,1,1.8,90,wood)
def wb(name,loc,size,col,collision=True,tag=None):
    a=ea.spawn_actor_from_class(block,V(*loc),u.Rotator())
    a.set_actor_label("M62_"+name)
    a.set_editor_property("block_size",V(*size))
    a.set_editor_property("block_color",u.LinearColor(*col,1))
    a.set_editor_property("block_collision",collision)
    if tag:a.set_editor_property("tags",[u.Name(tag)])
    a.refresh_block()
    return a
# Match the previous cab relative transform.
wb("CabFloor",(13600,0,-10),(400,400,20),dark,True,"RougeLift_Cab")
wb("CabRear",(13390,0,160),(20,440,320),wall)
wb("Header",(13790,0,420),(20,300,260),dark)
for s in (-1,1):
    wb("CabSide",(13600,s*210,160),(400,20,320),wall)
    wb("Door",(13790,s*75,145),(12,150,290),wall,True,"RougeLift_Left" if s<0 else "RougeLift_Right")
wb("Call",(13925,0,1),(246,484,2),teal,False,"RougeLift_Call")
for key,x,y in [("A",0,11.2),("B",-15.5,5),("C",15.5,5)]:
    a=box("Spawn"+key,x,y,1,.7,.7,2,red,False,"RougeSpawn_"+key)
    a.set_actor_hidden_in_game(True)
    a.get_component_by_class(u.StaticMeshComponent).set_visibility(False)
a=box("ShopZone",12,-10.25,1,3.5,3,2,teal,False,"RougeZone_Shop")
a.set_actor_hidden_in_game(True)
a.get_component_by_class(u.StaticMeshComponent).set_visibility(False)
nav=ea.spawn_actor_from_class(u.NavMeshBoundsVolume,V(15100,0,280),u.Rotator())
nav.set_actor_scale3d(V(32,40,7))
sun=ea.spawn_actor_from_class(u.DirectionalLight,V(15100,0,900),u.Rotator(pitch=-64,yaw=35))
sun.get_component_by_class(u.DirectionalLightComponent).set_mobility(u.ComponentMobility.MOVABLE)
sun.get_component_by_class(u.DirectionalLightComponent).set_editor_property("intensity",5)
ea.spawn_actor_from_class(u.SkyAtmosphere,V(15100,0,0),u.Rotator())
sky=ea.spawn_actor_from_class(u.SkyLight,V(15100,0,350),u.Rotator())
sky.get_component_by_class(u.SkyLightComponent).set_editor_property("real_time_capture",True)
assert levels.save_current_level()
print("M62_MAP_SAVED",path)

