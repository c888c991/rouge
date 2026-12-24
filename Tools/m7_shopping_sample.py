"""Dress the 2F elevator-to-supply sample using the lobby's shared material."""
from collections import defaultdict
from random import Random

import unreal as u

V = u.Vector
actors = u.get_editor_subsystem(u.EditorActorSubsystem)
world = u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
assert world.get_path_name().split('.')[0] == '/Game/Greybox/Maps/L_M6_Shopping_2F'
prefix = 'M7_Sample_'
assert not any(a.get_actor_label().startswith(prefix) for a in actors.get_all_level_actors())
cube = u.load_asset('/Engine/BasicShapes/Cube.Cube')
material = u.load_asset('/Game/Environment/Lobby/Materials/M_LobbyBatch')
assert cube and material

# RGB, roughness, emissive, texture strength, metallic, texture channel.
surfaces = {
    'stone': (.28,.30,.31,.72,.04,.70,0,0),
    'lightstone': (.40,.42,.43,.72,.04,.66,0,0),
    'graphite': (.065,.083,.093,.49,.025,.70,.36,2),
    'steel': (.22,.27,.29,.48,.035,.62,.38,2),
    'blue': (.035,.21,.23,.47,.07,.57,.24,2),
    'wood': (.36,.22,.115,.63,.055,.71,0,1),
    'amber': (.72,.36,.085,.51,.23,.32,.10,2),
    'white': (.62,.67,.66,.61,.12,.35,0,0),
    'lens': (.63,.80,.76,.38,1.28,.16,0,0),
    'warm': (.80,.58,.26,.44,.83,.15,0,0),
}
groups = defaultdict(list)
rng = Random(562)

def box(area, surface, x,y,z, sx,sy,sz, *, shadow=False, variation=0):
    color = surfaces[surface]
    factor = 1 + rng.uniform(-variation, variation)
    color = tuple(c*factor for c in color[:3]) + color[3:]
    transform = u.Transform(location=V(x,y,z), scale=V(sx/100,sy/100,sz/100))
    groups[(area,shadow)].append((transform,color))

def floor(area, x,y, cols,rows, step, surface):
    for i in range(cols):
        for j in range(rows):
            box(area,surface,x+i*step,y+j*step,2.5,step-1.6,step-1.6,1,variation=.14)

# Walkable finish only. The existing floor, trigger and cover retain their collision.
floor('Aisle', 5370, -170, 4, 15, 80, 'stone')
for y in range(-85, 703, 46):
    for x in (5397,5504):
        box('Aisle','amber',x,y,3.4,3,43,.6)
floor('Shop', 5400, 790, 6, 4, 79, 'lightstone')
for x in range(5380, 5870, 26):
    box('Shop','graphite',x,762,4,24,7,1)
    box('Shop','amber',x,762,4.7,13,4,.5)

# Wall along the turn and its visible edges.
for y in range(205, 711, 96):
    box('Aisle','stone',5325,y,155,9,91,237,variation=.11)
    box('Aisle','graphite',5332,y,43,12,92,53,shadow=True)
    box('Aisle','steel',5337,y,74,8,92,6)
    box('Aisle','graphite',5330,y,295,12,94,38)
    box('Aisle','steel',5338,y,325,9,92,11)
    for z in (106,256):
        box('Aisle','steel',5332,y,z,2.5,85,3)
for y in (185,469,708):
    box('Aisle','graphite',5338,y,190,27,33,380,shadow=True)
    box('Aisle','steel',5352,y,19,20,38,36)
    box('Aisle','amber',5353,y,269,6,35,6)
    for z in (115,215,315):
        box('Aisle','steel',5352,y,z,6,29,4)

# The large partition in the player's first view has a finished face on the
# elevator side and wraps round the corner towards the storefront.
for y in (-317,-215,-113,-11,91,193):
    box('Aisle','stone',5693,y,160,6,97,227,variation=.12)
    box('Aisle','graphite',5688,y,48,8,98,78)
    box('Aisle','steel',5683,y,89,7,98,6)
    box('Aisle','graphite',5689,y,281,9,99,28)
    box('Aisle','steel',5683,y,274,6,98,4)
for y in (-363,-161,42,218):
    box('Aisle','graphite',5685,y,150,12,17,297,shadow=True)
    box('Aisle','amber',5678,y,236,4,13,7)
for x in (5740,5840,5940,6040):
    box('Aisle','stone',x,232,150,93,8,219,variation=.12)
    box('Aisle','graphite',x,237,44,97,8,68)
    box('Aisle','steel',x,242,84,96,7,7)
    box('Aisle','graphite',x,237,274,98,12,21)
for y in (12,44,76,108,140,172):
    box('Aisle','graphite',5681,y,203,4,26,54)
    for z in (189,198,207,216):
        box('Aisle','steel',5678,y,z,3,23,3)

# Elevator cladding stays outside the door travel envelope.
for y in (-172,172):
    box('Lift','graphite',5307,y,152,23,29,302,shadow=True)
    box('Lift','steel',5320,y,150,7,13,248)
    box('Lift','amber',5325,y,222,3,8,50)
box('Lift','steel',5309,0,320,23,371,37,shadow=True)
box('Lift','graphite',5323,0,343,12,132,45)
for y in (-45,45):
    box('Lift','lens',5330,y,343,3,8,20)
box('Lift','lens',5323,0,300,5,262,5)
box('Lift','graphite',5327,205,152,14,32,51)
for z in (145,160):
    box('Lift','warm',5335,205,z,4,12,8)

# Each face is attached to the matching sliding door after its instances
# are created. The extra geometry moves with the original door.
for side,area in ((-1,'DoorLeft'),(1,'DoorRight')):
    y = side*75
    box(area,'graphite',5298,y,145,3,146,286)
    for z in (64,126,188,250):
        box(area,'steel',5300,y,z,3,124,49,variation=.11)
        box(area,'graphite',5302,y,z-23,2,118,3)
    box(area,'amber',5303,y,239,3,114,5)
    box(area,'blue',5303,side*33,155,3,7,112)
    for z in (89,217):
        box(area,'graphite',5302,y,z,3,130,6)

def cover(x,y,sx,sy):
    # Match the existing block envelope with inset-looking panels and a cap.
    box('Cover','graphite',x,y,48,sx+2,sy+2,97)
    box('Cover','steel',x,y,102,sx+3,sy+3,8,shadow=True)
    box('Cover','graphite',x,y,109,sx+5,sy+5,7)
    for side in (-1,1):
        for yy in range(int(y-sy/2+17),int(y+sy/2-12),31):
            box('Cover','steel',x+side*(sx/2+1.5),yy,51,2,26,66,variation=.12)
            box('Cover','graphite',x+side*(sx/2+3),yy,55,2,23,5)
            box('Cover','amber',x+side*(sx/2+3),yy,89,3,24,5)
        for xx in range(int(x-sx/2+14),int(x+sx/2-6),24):
            box('Cover','steel',xx,y+side*(sy/2+2),51,20,3,70)
            box('Cover','amber',xx,y+side*(sy/2+3),88,19,3,6)

cover(5660,-75,80,350)
cover(5640,675,60,150)

# A continuous ceiling tray and light fixtures show how the route is illuminated.
for x in (5365,5520):
    box('Ceiling','graphite',x,372,387,12,1045,25)
    box('Ceiling','steel',x,372,374,18,1045,5)
for y in (-65,170,390,620):
    box('Ceiling','graphite',5442,y,382,164,50,18)
    box('Ceiling','steel',5442,y,370,146,40,9)
    for dx in (-33,33):
        box('Ceiling','lens',5442+dx,y,364,58,18,4)
    for x in (5375,5510):
        box('Ceiling','amber',x,y,367,8,39,4)

# Supply storefront. Preserve its current nameplate and all original storefront openings.
for x in (5342,5640):
    width = 39 if x==5342 else 59
    box('Shop','graphite',x,744,128,width,10,240)
    box('Shop','steel',x,737,154,width-12,6,158)
    for z in (90,148,217):
        box('Shop','blue',x,732,z,width-16,4,7)
    box('Shop','graphite',x,730,38,width+6,14,66,shadow=True)
    box('Shop','amber',x,721,245,width-13,5,6)
for x in range(5370,5911,90):
    box('Shop','graphite',x,743,384,87,27,12)
    box('Shop','steel',x,728,385,82,5,8)
    box('Shop','warm',x,750,310,57,6,3)
for x in (5510,5760):
    box('Shop','graphite',x,892,376,136,41,13)
    box('Shop','warm',x,892,367,121,17,4)
for x in range(5440,5850,80):
    box('Shop','graphite',x,1161,294,79,12,50)
    box('Shop','steel',x,1152,309,73,6,9)
    for z in (280,287,294):
        box('Shop','steel',x,1152,z,49,4,3)
for x in (5588,5620,5652,5684):
    box('Shop','wood',x,896,51,28,4,72,variation=.12)
    box('Shop','steel',x,892,65,14,3,4)
box('Shop','graphite',5698,909,118,25,18,12)
box('Shop','blue',5698,900,127,21,4,16)
box('Shop','lens',5698,897,127,14,2,9)

# Furniture hardware and labelled-looking stock add detail at player distance.
for x in (5488,5524,5572,5630,5684,5732,5780):
    for z in (36,91,146):
        box('Shop','graphite',x,1066,z,24,5,13,variation=.17)
        box('Shop','white',x-1,1062,z,15,2,5)
        box('Shop','amber',x+8,1062,z+1,3,2,7)
for x,y in [(5460,291),(5482,342),(5410,611),(5490,793)]:
    for i in range(5):
        box('Aisle','graphite',x+rng.uniform(-13,13),y+rng.uniform(-10,10),
            3.7,rng.uniform(2,6),rng.uniform(2,6),.4,variation=.25)

sub = u.get_engine_subsystem(u.SubobjectDataSubsystem)
library = u.SubobjectDataBlueprintFunctionLibrary
for (area,shadow), entries in sorted(groups.items()):
    actor = actors.spawn_actor_from_class(u.Actor,V(),u.Rotator())
    actor.set_actor_label(prefix + area + ('_Shadow' if shadow else '_Detail'))
    handle,error = sub.add_new_subobject(u.AddNewSubobjectParams(
        parent_handle=sub.k2_gather_subobject_data_for_instance(actor)[0],
        new_class=u.HierarchicalInstancedStaticMeshComponent))
    component = library.get_associated_object(library.get_data(handle))
    assert isinstance(component,u.HierarchicalInstancedStaticMeshComponent), str(error)
    component.set_static_mesh(cube)
    component.set_material(0, material)
    component.set_collision_profile_name('NoCollision')
    component.set_editor_property('cast_shadow',shadow)
    component.set_num_custom_data_floats(8)
    indices = component.add_instances([entry[0] for entry in entries],True,True,False)
    assert len(indices) == len(entries)
    for index,(_, values) in zip(indices,entries):
        for slot,value in enumerate(values):
            assert component.set_custom_data_value(index, slot, float(value),
                index==indices[-1] and slot==7)
    if area in ('DoorLeft','DoorRight'):
        tag = 'RougeLift_Left' if area=='DoorLeft' else 'RougeLift_Right'
        doors = [door for door in actors.get_all_level_actors() if door.actor_has_tag(tag)]
        assert len(doors)==1, tag
        keep = u.AttachmentRule.KEEP_WORLD
        actor.attach_to_actor(doors[0], '', keep, keep, keep, False)
        assert actor.get_attach_parent_actor() == doors[0]

def light(label,x,y,z,color,intensity,radius):
    actor = actors.spawn_actor_from_class(u.PointLight,V(x,y,z),u.Rotator())
    actor.set_actor_label(prefix+label)
    comp = actor.get_component_by_class(u.PointLightComponent)
    comp.set_mobility(u.ComponentMobility.MOVABLE)
    comp.set_editor_property('cast_shadows',False)
    comp.set_editor_property('attenuation_radius',radius)
    comp.set_light_color(u.LinearColor(*color,1))
    comp.set_intensity(intensity)

for y in (170,390,620):
    light('Route_lamp',5442,y,325,(.86,.94,1),42,280)
for x in (5510,5760):
    light('Supply_lamp',x,905,329,(1,.76,.48),72,267)
print('M7 sample', sum(map(len,groups.values())), 'instances', len(groups), 'groups')
