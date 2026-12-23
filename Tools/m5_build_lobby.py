"""Run in Rouge's UE editor. Only builds a new map, never replaces a saved one."""
import unreal as u

PATH = "/Game/Greybox/Maps/L_M5_Lobby"
V = u.Vector
actors = u.get_editor_subsystem(u.EditorActorSubsystem)
levels = u.get_editor_subsystem(u.LevelEditorSubsystem)
editor = u.get_editor_subsystem(u.UnrealEditorSubsystem)
block_type = u.load_class(None, "/Script/Rouge.GreyboxBlock")
mode = u.load_class(None, "/Script/Rouge.RougeGameMode")
if not block_type or not mode or u.EditorAssetLibrary.does_asset_exist(PATH):
    raise RuntimeError("Missing Rouge classes or target already exists")
if u.EditorLoadingAndSavingUtils.get_dirty_map_packages():
    raise RuntimeError("Save pending map edits first")
if not levels.new_level(PATH):
    raise RuntimeError("Could not create lobby")
world = editor.get_editor_world()
if world.get_path_name().split(".")[0] != PATH:
    raise RuntimeError("Unexpected map")
world.get_world_settings().set_editor_property("default_game_mode", mode)

# +X points north, +Y east. Dimensions are in centimetres.
stone = (.35,.39,.43)
ink = (.055,.078,.105)
white = (.72,.74,.70)
gold = (1,.50,.07)
mint = (.03,.76,.52)
blue = (.025,.42,.92)
red = (.90,.065,.035)
wood = (.47,.21,.085)

def spawn(name, cls, pos, yaw=0, pitch=0):
    actor = actors.spawn_actor_from_class(cls, V(*pos), u.Rotator(yaw=yaw,pitch=pitch,roll=0))
    actor.set_actor_label("M5_" + name)
    return actor

def box(name, pos, size, color, solid=True, tag=None):
    a = spawn(name, block_type, pos)
    a.set_editor_property("block_size", V(*size))
    a.set_editor_property("block_color", u.LinearColor(*color,1))
    a.set_editor_property("block_collision", solid)
    if tag:
        a.set_editor_property("tags", [u.Name(tag)])
    a.refresh_block()
    return a

def sign(name, label, pos, yaw, height):
    t = spawn(name, u.TextRenderActor, pos, yaw).get_component_by_class(u.TextRenderComponent)
    t.set_text(label)
    t.set_world_size(height)
    t.set_horizontal_alignment(u.HorizTextAligment.EHTA_CENTER)

box("Hall",(0,0,-10),(1800,2400,20),stone)
box("North",(910,0,275),(20,2440,550),white)
for i in (-1,1):
    box(f"Side{i}",(0,i*1210,275),(1800,20,550),white)
    box(f"South{i}",(-910,i*675,275),(20,1050,550),white)
    box(f"CabSide{i}",(-1110,i*210,160),(380,20,320),ink)
    box(f"LiftJamb{i}",(-893,i*158,145),(14,16,290),mint)
    box(f"Aisle{i}",(0,i*194,1),(1700,6,2),gold,False)
    box(f"Edge{i}",(0,i*1010,1),(1460,6,2),ink,False)
    for x in (-735,735):
        box(f"Lane{x}_{i}",(x,i*602,1),(6,816,2),ink,False)
    for x in (-815,610):
        box(f"Pier{x}_{i}",(x,i*1180,275),(76,40,550),ink)
        box(f"Band{x}_{i}",(x,i*1158,350),(76,4,20),gold,False)
box("CabFloor",(-1100,0,-10),(400,400,20),ink)
box("CabRear",(-1310,0,160),(20,440,320),stone)
box("LiftHeader",(-910,0,420),(20,300,260),ink)
box("LiftStrip",(-895,0,295),(10,320,10),mint,False)
sign("LiftID","01   /   LIFT",(-895,0,380),0,52)
box("CallPanel",(-890,-192,128),(20,32,60),ink,False)
box("CallButton",(-878,-192,128),(4,16,16),mint,False)
spawn("PlayerStart",u.PlayerStart,(-1100,0,100))

# The shop tag defines the actual interaction rectangle in RougeGameMode.
box("Shop",(-740,550,1),(190,350,2),blue,False,"RougeZone_Shop")
box("Kiosk",(-870,550,145),(60,350,290),ink)
box("Counter",(-814,550,52),(52,350,104),blue)
box("Canopy",(-842,550,286),(116,370,18),blue)
sign("ShopID","SHOP",(-837,550,175),0,67)
for j in range(3):
    box(f"Supply{j}",(-827,465+j*85,127),(25,55,46),white,False)

for key,x,y,yaw,color,px,py in [
    ("A",895,0,180,red,760,0),
    ("B",155,-1195,90,(1,.29,.03),155,-1050),
    ("C",155,1195,-90,(.62,.09,.86),155,1050)]:
    dx,dy = {180:(-1,0),90:(0,1),-90:(0,-1)}[yaw]
    def panel(part,d,w,h,z,c,offset=0):
        size = (6,w,h) if dx else (w,6,h)
        box(key+part,(x+dx*d+dy*offset,y+dy*d+dx*offset,z),size,c,False)
    panel("Shutter",0,300,325,162.5,ink)
    panel("Beacon",8,308,16,318,color)
    for side in (-1,1):
        panel(str(side),8,12,310,155,color,side*145)
    sign("Gate"+key,key,(x+dx*13,y+dy*13,125),yaw,110)
    box("Spawn"+key,(px,py,1),(150,260,2) if dx else (260,150,2),color,False,"RougeSpawn_"+key)

# Avoid an enclosed pocket behind the desk. Both islands have open bypasses.
box("Reception",(-120,-505,51),(108,490,102),wood)
box("Return",(75,-696,51),(285,108,102),wood)
box("ReceptionTop",(-120,-505,106),(112,492,8),ink)
box("Directory",(165,-696,175),(94,48,146),ink)
box("DirectoryStripe",(115,-696,221),(6,46,12),gold,False)
box("Screen",(-112,-520,132),(15,69,44),ink)
box("Planter",(0,500,47),(394,306,94),white)
box("Grass",(0,500,96),(380,292,6),(.14,.32,.08),False)
box("Trunk",(0,500,192),(64,64,196),wood)
for n,(x,y,z,s) in enumerate([(0,500,353,170),(79,557,307,113),(-80,482,315,130),(8,415,314,119)]):
    box(f"Leaves{n}",(x,y,z),(s,s,s),(.12+.055*n,.36+.04*n,.065),False)
nav = spawn("Navigation",u.NavMeshBoundsVolume,(-200,0,230))
nav.set_actor_scale3d(V(13,14,4))
sun = spawn("Sun",u.DirectionalLight,(0,0,800),35,-64)
sun.get_component_by_class(u.DirectionalLightComponent).set_mobility(u.ComponentMobility.MOVABLE)
sun.get_component_by_class(u.DirectionalLightComponent).set_editor_property("intensity",5)
spawn("Atmosphere",u.SkyAtmosphere,(0,0,0))
sky = spawn("Sky",u.SkyLight,(0,0,350))
sky.get_component_by_class(u.SkyLightComponent).set_editor_property("real_time_capture",True)
actors.set_selected_level_actors([])
u.get_editor_subsystem(u.LevelEditorSubsystem).editor_invalidate_viewports()
if not levels.save_current_level():
    raise RuntimeError("Lobby save failed")
print("M5 lobby saved",world.get_path_name(),len(actors.get_all_level_actors()))
