"""Add non-colliding surface detail to the remaining M7 maps."""
from collections import defaultdict
from random import Random
import unreal as u

V = u.Vector
actors = u.get_editor_subsystem(u.EditorActorSubsystem)
world = u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
name = world.get_path_name().split('.')[0].rsplit('/',1)[-1]
centers = {'L_M6_Shopping_2F': (6500,-200), 'L_M6_Dining_3F': (15100,0),
           'L_M6_Control_4F': (24900,0), 'L_M6_Energy_B1': (34900,0),
           'L_M6_Rooftop': (42000,0)}
cx,cy = centers[name]
prefix = 'M7_Expansion_'
original = actors.get_all_level_actors()
assert not any(a.get_actor_label().startswith(prefix) for a in original)
mat = u.load_asset('/Game/Environment/Lobby/Materials/M_LobbyBatch')
cube = u.load_asset('/Engine/BasicShapes/Cube.Cube')
assert mat and cube
surfaces = {
    'stone': (.27,.30,.32,.74,.02,.72,0,0),
    'dark': (.055,.077,.09,.49,.02,.65,.35,2),
    'steel': (.22,.28,.31,.47,.02,.65,.35,2),
    'edge': (.70,.36,.09,.51,.18,.3,.1,2),
    'lamp': (.65,.81,.78,.38,1.12,.15,0,0),
}
theme = {
    'L_M6_Shopping_2F': (.04,.25,.23),
    'L_M6_Dining_3F': (.37,.20,.10),
    'L_M6_Control_4F': (.035,.22,.25),
    'L_M6_Energy_B1': (.06,.18,.22),
    'L_M6_Rooftop': (.10,.25,.27),
}
surfaces['accent'] = (*theme[name],.48,.05,.60,.22,2)
groups = defaultdict(list)
rng = Random(57)
def box(surface,x,y,z,sx,sy,sz,shadow=False):
    if min(sx,sy,sz)<=0: return
    values = surfaces[surface]
    factor = rng.uniform(.91,1.09) if surface=='stone' else 1
    values = tuple(v*factor for v in values[:3])+values[3:]
    groups[shadow].append((u.Transform(location=V(x,y,z),scale=V(sx/100,sy/100,sz/100)),values))

for actor in original:
    if not isinstance(actor,u.GreyboxBlock): continue
    label = actor.get_actor_label().lower()
    origin,extent = actor.get_actor_bounds(False)
    x,y,z = origin.x,origin.y,origin.z
    ex,ey,ez = extent.x,extent.y,extent.z
    if name=='L_M6_Shopping_2F' and x<6100: continue
    if 'floor' in label or 'roofdeck' in label:
        # Floor surface tiles stay below existing interaction markers.
        step = 100
        for xx in range(int(x-ex+52),int(x+ex-48),step):
            for yy in range(int(y-ey+52),int(y+ey-48),step):
        if name=='L_M6_Rooftop': continue  # roof finish handled separately
                if name=='L_M6_Shopping_2F' and xx<6100: continue
                box('stone',xx,yy,z+ez+1.2,98,98,1.5)
    if not any(word in label for word in ('wall','divider','northenergy','sideenergy','column','northdesk','supplycounter','parapet')):
        continue
    if min(ex,ey)>400 or ez<35: continue
    # Finish the long vertical faces with inset panels and skirting.
    along_x = ex>ey
    length = 2*(ex if along_x else ey)
    if length<120: continue
    count = max(1,int(length/100))
    step = length/count
    for sign in (-1,1):
        for index in range(count):
            t = -length/2+(index+.5)*step
            px,py = (x+t,y+sign*(ey+2)) if along_x else (x+sign*(ex+2),y+t)
            def face(surface,zz,w,depth,h,shadow=False):
                box(surface,px,py,zz,w if along_x else depth,
                    depth if along_x else w,h,shadow)
            face('stone',z,step-5,3,2*ez-12)
            face('dark',z-ez+20,step-3,7,36,True)
            face('steel',z-ez+40,step-3,9,5)
            face('accent',z+ez-20,step-3,7,12)
            if index%3==0:
                face('steel',z,8,10,2*ez-8,True)
            if index%4==1 and ez>100:
                face('dark',z+ez*.38,step*.70,10,34)
                for dz in (-9,0,9): face('steel',z+ez*.38+dz,step*.63,13,3)

sub = u.get_engine_subsystem(u.SubobjectDataSubsystem)
lib = u.SubobjectDataBlueprintFunctionLibrary
for shadow,entries in groups.items():
    actor = actors.spawn_actor_from_class(u.Actor,V(),u.Rotator())
    actor.set_actor_label(prefix+str(shadow))
    handle,error = sub.add_new_subobject(u.AddNewSubobjectParams(
        parent_handle=sub.k2_gather_subobject_data_for_instance(actor)[0],
        new_class=u.HierarchicalInstancedStaticMeshComponent))
    comp = lib.get_associated_object(lib.get_data(handle))
    assert isinstance(comp,u.HierarchicalInstancedStaticMeshComponent),str(error)
    comp.set_static_mesh(cube)
    comp.set_material(0,mat)
    comp.set_collision_profile_name('NoCollision')
    comp.set_editor_property('cast_shadow',shadow)
    comp.set_num_custom_data_floats(8)
    indices = comp.add_instances([entry[0] for entry in entries],True,True,False)
    for index,(_,values) in zip(indices,entries):
        for slot,value in enumerate(values):
            assert comp.set_custom_data_value(index,slot,float(value),index==indices[-1] and slot==7)
print('M7 expansion',name,sum(map(len,groups.values())))
