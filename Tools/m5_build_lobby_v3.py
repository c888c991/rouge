"""Run in Rouge's UE editor. Only builds a new map, never replaces a saved one."""
import unreal as u

PATH = "/Game/Greybox/Maps/L_M5_Lobby_V3"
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

# A 30 x 24 m hall. The lift has separate hall-side and cab-side interactions.
box("Hall",(0,0,-10),(2400,3000,20),stone)
box("North",(1210,0,275),(20,3040,550),white)
for i in (-1,1):
    box(f"Side{i}",(0,i*1510,275),(2400,20,550),white)
    box(f"South{i}",(-1210,i*825,275),(20,1350,550),white)
    box(f"CabSide{i}",(-1410,i*210,160),(380,20,320),ink)
    box(f"LiftJamb{i}",(-1193,i*158,145),(14,16,290),mint)
    tag = "RougeLift_Left" if i < 0 else "RougeLift_Right"
    box(f"Door{i}",(-1210,i*75,145),(12,150,290),stone,True,tag)
    box(f"InnerJamb{i}",(-1223,i*158,145),(10,16,290),mint)
    box(f"Aisle{i}",(0,i*212,1),(2180,6,2),gold,False)
    box(f"Edge{i}",(0,i*1220,1),(1900,6,2),ink,False)
    for x in (-950,950):
        box(f"Lane{x}_{i}",(x,i*716,1),(6,1008,2),ink,False)
    for x in (-1080,-310,480,1080):
        box(f"Pier{x}_{i}",(x,i*1480,275),(76,40,550),ink)
        box(f"Band{x}_{i}",(x,i*1458,350),(76,4,20),gold,False)
    # Two waiting alcoves on the north wall and short benches on the south flanks.
    box(f"Bay{i}",(1040,i*980,1),(310,700,2),(.24,.28,.33),False)
    box(f"Screen{i}",(1030,i*635,119),(340,34,238),ink)
    box(f"ScreenCap{i}",(1030,i*635,243),(340,34,10),gold,False)
    for x in (-755,1010):
        y = 1060*i
        box(f"Seat{x}_{i}",(x,y,23),(90,295,46),wood)
        box(f"Back{x}_{i}",(x+(38 if x>0 else -38),y,69),(14,295,48),ink)
    for y in (470,1390):
        box(f"Column{y}_{i}",(1150,i*y,275),(100,100,550),ink)
        box(f"Stripe{y}_{i}",(1098,i*y,315),(4,100,22),gold,False)
box("CabFloor",(-1400,0,-10),(400,400,20),ink,True,"RougeLift_Cab")
box("CabRear",(-1610,0,160),(20,440,320),stone)
box("LiftHeader",(-1210,0,420),(20,300,260),ink)
box("LiftStrip",(-1195,0,295),(10,320,10),mint,False)
sign("LiftID","LIFT",(-1195,0,350),0,55)
box("CallPanel",(-1190,-192,128),(20,32,60),ink,False)
box("CallButton",(-1178,-192,128),(4,16,16),mint,False)
box("CallZone",(-1075,0,1),(246,484,2),mint,False,"RougeLift_Call")
box("CabLine",(-1315,0,1),(6,350,2),mint,False)
spawn("PlayerStart",u.PlayerStart,(-1400,0,100))

box("Shop",(-1040,550,1),(190,350,2),blue,False,"RougeZone_Shop")
box("Kiosk",(-1170,550,145),(60,350,290),ink)
box("Counter",(-1114,550,52),(52,350,104),blue)
box("Canopy",(-1142,550,286),(116,370,18),blue)
sign("ShopID","SHOP",(-1137,550,175),0,67)
for j in range(3):
    box(f"Supply{j}",(-1127,465+j*85,127),(25,55,46),white,False)

for key,x,y,yaw,color,px,py in [
    ("A",1195,0,180,red,1040,0),
    ("B",155,-1495,90,(1,.29,.03),155,-1340),
    ("C",155,1495,-90,(.62,.09,.86),155,1340)]:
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
box("Reception",(-120,-575,51),(108,490,102),wood)
box("Return",(75,-766,51),(285,108,102),wood)
box("ReceptionTop",(-120,-575,106),(112,492,8),ink)
box("Directory",(165,-766,175),(94,48,146),ink)
box("DirectoryStripe",(115,-766,221),(6,46,12),gold,False)
box("Screen",(-112,-590,132),(15,69,44),ink)
box("Planter",(0,580,47),(394,306,94),white)
box("Grass",(0,580,96),(380,292,6),(.14,.32,.08),False)
box("Trunk",(0,580,192),(64,64,196),wood)
for n,(x,y,z,s) in enumerate([(0,580,353,170),(79,637,307,113),(-80,562,315,130),(8,495,314,119)]):
    box(f"Leaves{n}",(x,y,z),(s,s,s),(.12+.055*n,.36+.04*n,.065),False)
nav = spawn("Navigation",u.NavMeshBoundsVolume,(-200,0,230))
nav.set_actor_scale3d(V(17,18,4))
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
