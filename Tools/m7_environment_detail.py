"""M7 environment details. Run in the editor with one supported map open.
Adds non-colliding HISM groups only. Save is performed separately.
"""
import math
from collections import defaultdict
import unreal as u

V = u.Vector
ea = u.get_editor_subsystem(u.EditorActorSubsystem)
world = u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
path = world.get_path_name().split(".")[0]
maps = {
    "/Game/Greybox/Maps/L_M6_Shopping_2F": "Shopping",
    "/Game/Greybox/Maps/L_M6_Dining_3F": "Dining",
    "/Game/Greybox/Maps/L_M6_Control_4F": "Control",
    "/Game/Greybox/Maps/L_M6_Energy_B1": "Energy",
    "/Game/Greybox/Maps/L_M6_Rooftop": "Roof",
}
assert path in maps, path
name = maps[path]
prefix = "M7_" + name + "_"
assert not any(a.get_actor_label().startswith(prefix) for a in ea.get_all_level_actors()), prefix
folder = "/Game/Environment/"
palettes = {
    "Shopping": ["Shopping/Materials/MI_Shopping_Goods_" + str(i) for i in range(6)],
    "Dining": ["Shopping/Materials/MI_Shopping_00", "Shopping/Materials/MI_Shopping_01",
               "Shopping/Materials/MI_Shopping_02", "Shopping/Materials/MI_Shopping_Goods_3",
               "Shopping/Materials/MI_Shopping_Goods_1", "Shopping/Materials/MI_Shopping_Goods_0"],
    "Control": ["Security/Materials/MI_Control_" + s for s in
                ["Dark", "Steel", "Slate", "Teal", "Amber", "Ivory"]],
    "Energy": ["Energy/Materials/MI_Energy_" + s for s in
               ["Dark", "Steel", "Slate", "Teal", "Amber", "Pale"]],
    "Roof": ["Security/Materials/MI_Control_" + s for s in
             ["Dark", "Steel", "Slate", "Teal", "Amber", "Ivory"]],
}
mats = [u.load_asset(folder + p) for p in palettes[name]]
assert all(mats), palettes[name]
cube = u.load_asset("/Engine/BasicShapes/Cube.Cube")
assert cube
groups = defaultdict(list)
def box(x, y, z, sx, sy, sz, material, yaw=0, pitch=0):
    assert min(sx, sy, sz) > 0
    groups[material].append(u.Transform(
        location=V(x,y,z), rotation=u.Rotator(pitch=pitch,yaw=yaw),
        scale=V(sx/100,sy/100,sz/100)))

# Shared supply back wall. The center is behind the existing counter.
def supply(cx, cy):
    # cy is the counter center. The case faces the aisle on the negative Y side.
    by = cy + 165
    box(cx,by+15,116,220,5,232,0)
    for dx in (-106,106):
        box(cx+dx,by,116,8,34,232,1)
    for z in (12,65,120,175,228):
        box(cx,by,z,216,34,7,1)
        box(cx,by-18,z,207,4,5,3)
    for row,z in enumerate((69,124,179)):
        for col in range(5):
            dx=(col-2)*38
            box(cx+dx,by-1,z+17,29,24,30,5 if (col+row)%2 else 2)
            box(cx+dx,by-14,z+17,26,3,9,3 if row!=1 else 4)
            box(cx+dx,by-16,z+17,6,2,16,5)
    # An illuminated-looking cross made from separate blocks, above the case.
    box(cx,by+5,249,62,10,34,0)
    box(cx,by-2,249,30,5,10,3)
    box(cx,by-3,249,10,5,28,3)

if name == "Shopping":
    supply(5640,930)
    # Frame the existing signs and put a distinct marker at each end.
    for cx,cy,back in [(5640,-750,-1),(6960,-750,-1),
                        (6960,750,1),(5640,750,1)]:
        front=cy-back*15
        for dx in (-277,277):
            box(cx+dx,front,345,32,5,49,0)
            box(cx+dx,front-back*4,345,14,4,30,4)
        for dx in (-205,-165,165,205):
            box(cx+dx,front,370,25,4,6,5)
    # Counter end fittings remain within the existing solid counters.
    for cx,cy,back in [(5500,-970,-1),(6830,-970,-1),(6780,930,1),(5640,930,1)]:
        for dx in (-64,64):
            box(cx+dx,cy-back*34,54,5,4,96,1)
            box(cx+dx,cy,111,8,62,5,4)
elif name == "Dining":
    supply(14075,1340)
    # Serving canopy above the food kiosk, inside its existing footprint.
    cx,cy=15725,-1250
    for dx in (-190,190):
        for dy in (-120,120):
            box(cx+dx,cy+dy,210,9,9,120,1)
    box(cx,cy,272,430,285,12,0)
    for i in range(9):
        box(cx-192+i*48,cy,282,42,282,9,4 if i%2 else 5)
    box(cx,cy+140,252,425,8,35,2)
    # Narrow platform nosings leave stairs and ramps clear.
    for yy in (-290,290):
        for xx in range(14820,15381,40):
            box(xx,yy,122,28,7,3,4)
    # Lounge table backs and buffet tray dividers, within existing footprints.
    for cx,cy,top in [(14850,-1300,110),(15725,-1250,150),
                       (14900,1300,100),(15700,1275,110)]:
        for dx in (-60,60):
            box(cx+dx,cy,top+7,7,110,8,1)
elif name == "Control":
    supply(23875,1360)
    # Desk monitors and control keys sit on existing desks.
    for cx,cy,top in [(26000,0,125),(25225,-575,115),(24575,575,115)]:
        for dy in (-75,0,75):
            box(cx,cy+dy,top+5,42,48,8,1)
            box(cx+8,cy+dy,top+29,9,52,40,0)
            box(cx+2,cy+dy,top+30,4,43,29,3)
            for k in (-1,0,1):
                box(cx-16,cy+dy+k*12,top+11,9,8,4,4 if k==0 else 5)
    # Inset vents on the solid divider and checkpoint walls.
    for cx,cy,height in [(24900,0,260),(24750,-950,300),(25050,950,300)]:
        for side in (-1,1):
            for z in range(70,height-20,32):
                box(cx+side*105,cy,z,5,120,8,1)
                box(cx+side*109,cy,z+5,4,108,3,3)
elif name == "Energy":
    # Square turbine faces on the north equipment block.
    for cy in (-510,0,510):
        box(35990,cy,265,12,340,310,0)
        for yy in (-148,148):
            box(35980,cy+yy,265,10,15,286,1)
        for zz in (130,400):
            box(35980,cy,zz,10,310,15,1)
        box(35972,cy,265,10,200,200,2)
        for zz in range(185,351,27):
            box(35964,cy,zz,8,170,9,3)
        box(35958,cy,265,9,40,40,4)
    # Raised equipment stacks remain on the existing side machinery.
    for cy in (-1600,1600):
        for cx in (34550,34900,35250):
            box(cx,cy,390,130,115,20,0)
            box(cx,cy,440,100,90,90,1)
            for zz in (415,440,465):
                box(cx,cy,zz,108,98,7,3)
            box(cx,cy,493,64,62,18,4)
    # Column collars stay inside the existing column footprints.
    for cx in (33875,35925):
        for cy in (-1225,1225):
            for z in (75,740):
                box(cx,cy,z,218,218,12,1)
elif name == "Roof":
    # Door surround outside the sliding door and clear opening.
    for yy in (-218,218):
        box(40815,yy,165,13,22,330,1)
        box(40823,yy,235,8,15,95,4)
    box(40815,0,335,18,455,22,1)
    # Direction arrows along the straight approach, outside the landing mark.
    for cx in (41150,41400,41650,41900):
        box(cx,0,3,100,10,2,4)
        for dx,dy in [(12,-13),(24,-25),(36,-37),(12,13),(24,25),(36,37)]:
            box(cx+dx,dy,3,14,14,2,4)
    # Louvers on the existing ventilation housings.
    for cy in (-900,900):
        for xx in range(41210,41401,24):
            box(xx,cy,153,11,235,6,3)
        for xx in (41065,41535):
            box(xx,cy,75,8,275,105,1)
    # Small perimeter markers on the landing platform.
    for yy in (-690,690):
        for xx in range(42040,43361,110):
            box(xx,yy,8,52,14,3,4)

sub=u.get_engine_subsystem(u.SubobjectDataSubsystem)
sl=u.SubobjectDataBlueprintFunctionLibrary
total=0
for k, transforms in sorted(groups.items()):
    actor=ea.spawn_actor_from_class(u.Actor,V(),u.Rotator())
    actor.set_actor_label(prefix+str(k))
    h,err=sub.add_new_subobject(u.AddNewSubobjectParams(
        parent_handle=sub.k2_gather_subobject_data_for_instance(actor)[0],
        new_class=u.HierarchicalInstancedStaticMeshComponent))
    comp=sl.get_associated_object(sl.get_data(h))
    assert isinstance(comp,u.HierarchicalInstancedStaticMeshComponent),str(err)
    comp.set_static_mesh(cube)
    comp.set_material(0,mats[k])
    comp.set_collision_profile_name("NoCollision")
    comp.set_editor_property("cast_shadow",False)
    ids=comp.add_instances(transforms,True,True,False)
    assert len(ids)==len(transforms)
    total+=len(ids)
print("M7_DETAIL_CREATED",name,total)

