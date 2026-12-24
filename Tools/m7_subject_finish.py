"""M7 extra identifying details. Run per supported open map; no automatic save."""
import unreal as u
from collections import defaultdict

V = u.Vector
world = u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
path = world.get_path_name().split('.')[0]
names = {'L_M6_Shopping_2F': 'Shopping', 'L_M6_Dining_3F': 'Dining',
         'L_M6_Control_4F': 'Control', 'L_M6_Energy_B1': 'Energy'}
name = names[path.rsplit('/', 1)[-1]]
assert path.startswith('/Game/Greybox/Maps/')
actors = u.get_editor_subsystem(u.EditorActorSubsystem)
prefix = 'M7_Finish_' + name + '_'
assert not any(a.get_actor_label().startswith(prefix) for a in actors.get_all_level_actors())
base = '/Game/Environment/'
if name in ('Shopping', 'Dining'):
    paths = ['Shopping/Materials/MI_Shopping_Goods_' + str(i) for i in range(6)]
elif name == 'Control':
    paths = ['Security/Materials/MI_Control_' + x for x in ('Dark','Steel','Slate','Teal','Amber','Ivory')]
else:
    paths = ['Energy/Materials/MI_Energy_' + x for x in ('Dark','Steel','Slate','Teal','Amber','Pale')]
mats = [u.load_asset(base + p) for p in paths]
assert all(mats)
cube = u.load_asset('/Engine/BasicShapes/Cube.Cube')
groups = defaultdict(list)

def box(x, y, z, sx, sy, sz, k):
    groups[k].append(u.Transform(location=V(x,y,z), scale=V(sx/100,sy/100,sz/100)))

if name == 'Shopping':
    # Shallow wall displays face the aisle. Keep the original counters and triggers clear.
    for cx, side in ((5500,-1),(6830,-1),(6780,1)):
        y = side * 1180
        box(cx,y,180,235,10,210,0)
        for dx in (-112,112): box(cx+dx,y-side*7,180,7,8,210,4)
        for z in (78,282): box(cx,y-side*7,z,230,8,7,4)
        face = y-side*13
        if cx == 5500:  # produce crates
            for dx in (-72,0,72):
                box(cx+dx,face,145,58,16,53,1)
                for xx in (-15,15): box(cx+dx+xx,face-side*8,174,20,14,20,5)
                box(cx+dx,face-side*9,141,48,5,7,4)
        elif cx == 6830:  # hanging garments
            box(cx,face,255,195,8,7,1)
            for dx in (-65,0,65):
                box(cx+dx,face-side*6,193,32,10,78,5 if dx else 3)
                box(cx+dx,face-side*6,224,53,10,19,5 if dx else 3)
                box(cx+dx,face-side*6,243,5,8,17,1)
        else:  # electronic displays
            for dx in (-66,66):
                box(cx+dx,face,190,99,13,89,1)
                box(cx+dx,face-side*8,193,83,5,68,3)
                for z in (175,192,209): box(cx+dx-9,face-side*11,z,48,3,4,5)
elif name == 'Dining':
    # Seats beside the existing stage tables, within the stage footprint.
    for y in (-270,270):
        for x in (15005,15195):
            box(x,y,163,38,43,9,2)
            for dx in (-13,13):
                for dy in (-15,15): box(x+dx,y+dy,141,5,5,40,0)
            back = x + (-16 if x < 15100 else 16)
            box(back,y,188,6,43,43,1)
    # Food kiosk menu panel, mounted on its back structure.
    box(15725,-1440,222,230,9,80,0)
    for z in (201,222,243):
        box(15705,-1434,z,148,4,5,4)
        box(15808,-1434,z,24,4,6,5)
elif name == 'Control':
    # Lift surround sits outside the moving door opening.
    for y in (-172,172):
        box(23605,y,155,12,25,310,1)
        box(23613,y,225,6,13,105,4)
    box(23605,0,307,12,370,18,1)
    # Divider-mounted observation panels.
    for x in (24795,25005):
        for y in (-180,0,180):
            box(x,y,200,10,145,90,0)
            box(x+(-6 if x < 24900 else 6),y,200,5,125,68,3)
else:
    # Wall pipe runs and clamps, outside the central arena.
    for side in (-1,1):
        y = side*1780
        for z in (520,590):
            box(34900,y,z,2600,20,20,1)
            for x in range(33700,36101,300): box(x,y-side*12,z,22,12,36,4)
    # Backup lift surround, clear of the opening and trigger.
    for y in (1365,1735):
        box(33755,y,160,14,22,320,1)
        box(33764,y,240,7,12,88,4)
    box(33755,1550,319,14,392,22,1)

sub = u.get_engine_subsystem(u.SubobjectDataSubsystem)
lib = u.SubobjectDataBlueprintFunctionLibrary
for k, transforms in sorted(groups.items()):
    actor = actors.spawn_actor_from_class(u.Actor, V(), u.Rotator())
    actor.set_actor_label(prefix + str(k))
    handle, error = sub.add_new_subobject(u.AddNewSubobjectParams(
        parent_handle=sub.k2_gather_subobject_data_for_instance(actor)[0],
        new_class=u.HierarchicalInstancedStaticMeshComponent))
    comp = lib.get_associated_object(lib.get_data(handle))
    assert isinstance(comp, u.HierarchicalInstancedStaticMeshComponent), str(error)
    comp.set_static_mesh(cube)
    comp.set_material(0, mats[k])
    comp.set_collision_profile_name('NoCollision')
    comp.set_editor_property('cast_shadow', False)
    assert len(comp.add_instances(transforms, True, True, False)) == len(transforms)
print('M7_SUBJECT_FINISH', name, sum(map(len, groups.values())))
