"""Rebuild the M7 art pass one verified floor at a time inside the editor."""
from collections import defaultdict
from math import floor
from random import Random
import unreal as u

actors = u.get_editor_subsystem(u.EditorActorSubsystem)
world = u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
name = world.get_name()
assert world.get_path_name().split(".")[0] == "/Game/Greybox/Maps/" + name
floor_key = {
    "L_M6_Shopping_2F": "shopping",
    "L_M6_Dining_3F": "dining",
    "L_M6_Control_4F": "control",
    "L_M6_Energy_B1": "energy",
    "L_M6_Rooftop": "roof",
}[name]
original = actors.get_all_level_actors()
prefix = "M7_Rework_"
assert not any(a.get_actor_label().startswith(prefix) for a in original), "Rework already present"
cube = u.load_asset("/Engine/BasicShapes/Cube.Cube")
material = u.load_asset("/Game/Environment/Lobby/Materials/M_LobbyBatch")
assert cube and material
V = u.Vector
R = u.Rotator
rng = Random(221)
groups = defaultdict(list)
updates = defaultdict(dict)
removals = defaultdict(list)
retired = [a for a in original if a.get_actor_label() in
           {"M7_Expansion_True", "M7_Expansion_False", "M7_RoofFinish"}]

# Per-instance appearance: RGB, roughness, emissive, detail amount, metalness, texture channel.
colors = {
    "graphite": (.045,.065,.075,.54,.025,.43,.20,2),
    "steel": (.29,.33,.34,.47,.045,.47,.34,2),
    "aluminum": (.42,.48,.49,.54,.04,.42,.20,2),
    "wall": (.18,.24,.25,.76,.045,.45,0,0),
    "stone": (.30,.32,.31,.77,.04,.52,0,0),
    "teal": (.03,.26,.28,.52,.10,.28,.13,2),
    "amber": (.66,.34,.078,.57,.10,.27,.08,2),
    "wood": (.32,.175,.078,.67,.045,.66,0,1),
    "maple": (.52,.32,.14,.62,.045,.60,0,1),
    "cream": (.58,.51,.39,.70,.045,.25,0,0),
    "burgundy": (.29,.061,.08,.68,.05,.36,0,1),
    "plum": (.30,.095,.19,.62,.06,.37,0,0),
    "green": (.17,.26,.11,.60,.06,.34,0,1),
    "red": (.55,.12,.045,.63,.13,.28,0,1),
    "blue": (.065,.22,.38,.58,.1,.26,.10,2),
    "glass": (.025,.13,.17,.26,.12,.32,.26,2),
    "screen": (.025,.37,.42,.42,.48,.27,.04,2),
    "lens": (.69,.79,.73,.46,.52,.19,0,0),
    "warm_lens": (.81,.57,.30,.46,.62,.18,0,0),
    "rubber": (.042,.054,.061,.85,.03,.38,0,0),
}

def part(area, surface, transform, variation=0):
    values = colors[surface] if isinstance(surface, str) else surface
    mult = 1 + rng.uniform(-variation, variation) if variation else 1
    colors_and_properties = tuple(v * mult for v in values[:3]) + values[3:]
    groups[area].append((transform, colors_and_properties))

def box(area, surface, x, y, z, sx, sy, sz, *, rotation=None, variation=0):
    assert min(sx,sy,sz) > 0
    part(area, surface, u.Transform(location=V(x,y,z), rotation=rotation or R(),
                                     scale=V(sx/100,sy/100,sz/100)), variation)

def face(area, surface, axis, start, side, along, z, width, height, depth):
    center = start + side * depth/2
    if axis == "x":
        box(area,surface,center,along,z,depth,width,height)
    else:
        box(area,surface,along,center,z,width,depth,height)

def instances(prefix):
    for actor in original:
        if actor.get_actor_label().startswith(prefix):
            component = actor.get_component_by_class(u.InstancedStaticMeshComponent)
            if component:
                assert component.get_collision_enabled() == u.CollisionEnabled.NO_COLLISION
                for i in range(component.get_instance_count()):
                    yield actor, component, i, component.get_instance_transform(i, True)

def current(label):
    return [a for a in original if a.get_actor_label() == label]

def refine_tiles(source, nominal_z, area, material_for_tile):
    for actor, component, i, t in instances(source):
        p, s = t.translation, t.scale3d
        if abs(p.z-nominal_z) < .011 and .96 < s.x < 1 and .96 < s.y < 1 and s.z < .016:
            surface = material_for_tile(p.x,p.y)
            if surface is not None:
                part(area,surface,t,.065)
                removals[component].append(i)

def seal_ceiling(x,sy,z,sx):
    box("CeilingBacking","wall",x,0,z,sx,sy,8)

def supply(area, x, y, top, tint):
    # Cabinet front and drawer sections are secured to the original trade counter.
    left = y-35
    face(area,"graphite","y",left,-1,x,48,258,92,3)
    face(area,"steel","y",left-3,-1,x,top-12,255,9,5)
    for offset in (-95,-32,32,95):
        face(area,"wood","y",left-3,-1,x+offset,45,56,57,4)
        face(area,tint,"y",left-7,-1,x+offset,63,44,5,3)
        face(area,"graphite","y",left-7,-1,x+offset,49,22,4,5)
    # A shallow sign is mounted directly against the existing stock rack.
    rear = y+147
    box(area,"graphite",x,rear,245,219,17,32)
    for dx,width,height in ((-79,30,8), (0,91,7),(72,29,7)):
        face(area,tint,"y",rear-8.5,-1,x+dx,245,width,height,3)
    face(area,"lens","y",rear-8.5,-1,x-79,245,8,24,4)

if floor_key == "shopping":
    seal_ceiling(6300,2400,408,2000)
    stone = (.275,.30,.29,.73,.06,.39,0,0)
    aisle = (.205,.25,.26,.71,.045,.42,0,0)
    retail = (.325,.295,.25,.77,.055,.42,0,0)
    def shopping_tile(x,y):
        if x < 6095 and -245 < y < 1100:
            return None
        if abs(y) > 710:
            return retail
        return aisle if -210 < y < 410 else stone
    refine_tiles("M61_Surface_",.65,"Walkway",shopping_tile)

    # The two grids met at the Supply entrance. Clip the aisle pieces to the shop footprint.
    shop_min_x, shop_min_y, shop_max_y = 5361.3,751.3,1065.7
    for _,c,i,t in instances("M7_Sample_Aisle_Detail"):
        p,s = t.translation,t.scale3d
        if abs(p.z-2.5) > .001 or abs(s.x-.784) > .001 or abs(s.y-.784) > .001:
            continue
        if p.y+s.y*50 <= shop_min_y or p.y-s.y*50 >= shop_max_y or p.x+s.x*50 <= shop_min_x:
            continue
        left = p.x-s.x*50
        width = shop_min_x-left-0.6
        if width > 1:
            updates[c][i] = u.Transform(location=V(left+width/2,p.y,p.z), scale=V(width/100,s.y,s.z))
        else:
            removals[c].append(i)

    # Product labels originally ended on the same plane as the display block behind them.
    for _,c,i,t in instances("M61_Display_5"):
        p,s = t.translation,t.scale3d
        if abs(s.z-.04) < .001 and abs(p.z - round((p.z-46)/55)*55 - 46) < .01:
            if abs(s.x-.10) < .001:
                s = V(s.x+.018,s.y,s.z)
            elif abs(s.y-.10) < .001:
                s = V(s.x,s.y+.018,s.z)
            else:
                continue
            updates[c][i] = u.Transform(location=p,scale=s)

    for shop,x,y,sign_y,tint in (
        ("Market",5500,-970,-750,"green"),
        ("Fashion",6830,-970,-750,"plum"),
        ("Tech",6780,930,750,"blue"),
    ):
        front_sign = 1 if sign_y < 0 else -1
        for dx in (-67,67):
            face(shop,"graphite","y",y+front_sign*32.5,front_sign,x+dx,52,9,98,4)
        for dx in (-44,0,44):
            face(shop,"wood" if shop=="Market" else "steel","y",y+front_sign*32.5,front_sign,x+dx,55,42,64,3)
            face(shop,tint,"y",y+front_sign*35.5,front_sign,x+dx,66,31,8,3)
        front = sign_y+front_sign*12
        center = 5640 if shop=="Market" else 6960
        face(shop,"graphite","y",front,front_sign,center,375,589,9,8)
        for dx in (-257,257):
            face(shop,"graphite","y",front,front_sign,center+dx,346,42,46,5)
            face(shop,tint,"y",front+front_sign*5,front_sign,center+dx,346,28,30,3)
            face(shop,"lens","y",front+front_sign*8,front_sign,center+dx,346,17,5,4)
        if shop == "Market":
            for dx in (-43,0,43):
                box(shop,"wood",x+dx,y+20,144,35,22,13)
                box(shop,"green" if dx else "red",x+dx,y+20,155,23,15,10)
        elif shop == "Fashion":
            for dx in (-40,0,40):
                box(shop,"plum",x+dx,y+18,143,28,28,9)
                box(shop,"cream",x+dx,y+18,149,22,24,4)
        else:
            for dx in (-42,42):
                box(shop,"graphite",x+dx,y+16,150,32,25,6)
                face(shop,"screen","y",y+3.5,-1,x+dx,150,22,3,3)

    # Finish the near aisle end panels using the bounds of the actual low plinths.
    for x,y in ((6300,-710),(6300,710)):
        side = 1 if y < 0 else -1
        front = y + 40*side
        face("RetailPier","graphite","y",front,side,x,136,149,257,5)
        face("RetailPier","steel","y",front+5*side,side,x,146,129,197,6)
        face("RetailPier","teal","y",front+11*side,side,x,237,120,12,4)
        face("RetailPier","amber","y",front+11*side,side,x,66,110,6,4)

elif floor_key == "dining":
    seal_ceiling(15100,3400,588,2600)
    warm = (.31,.29,.245,.78,.05,.39,0,0)
    quiet = (.245,.272,.265,.79,.05,.41,0,0)
    refine_tiles("M62_Art_",.65,"Floor",lambda x,y: warm if abs(y)>900 else quiet)
    for _,c,i,t in instances("M62_Art_"):
        if abs(t.translation.z - 61) < .01 and abs(t.scale3d.x-4.8)<.01 and abs(t.scale3d.y-.05)<.01:
            removals[c].append(i)
    assert sum(len(ids) for c,ids in removals.items()) >= 4
    for ramp in current("M62_Ramp"):
        root = ramp.get_actor_location()
        forward, right, up = ramp.get_actor_forward_vector(),ramp.get_actor_right_vector(),ramp.get_actor_up_vector()
        for side in (-1,1):
            p = root + right*(side*141) + up*7
            box("RampTrim","maple",p.x,p.y,p.z,470,5,2,rotation=ramp.get_actor_rotation())
            # A fascia inside the ramp silhouette closes the stair-step support gaps.
            for along in range(-229,230,15):
                top = root + forward*along + right*(side*146) + up*2
                height = top.z + 1
                if height > 2:
                    box("RampFascia","wood",top.x,top.y,(height-2)/2,4,abs(forward.y)*15-.04,height)

    for area,x,y,sx,sy,top,tint in (
        ("Kiosk",15725,-1250,450,300,150,"burgundy"),
        ("Buffet",14900,1300,400,200,100,"green"),
        ("Lounge",15700,1275,500,250,110,"burgundy"),
        ("Booth",14850,-1300,700,200,110,"burgundy"),
    ):
        side = 1 if y < 0 else -1
        front = y + side*sy/2
        face(area,"wood","y",front+side*3,side,x,top*.51,sx-28,top*.72,8)
        face(area,"graphite","y",front+side*11,side,x,15,sx-32,12,4)
        face(area,"maple","y",front+side*11,side,x,top-15,sx-33,11,2)
        for i in range(int(sx/80)):
            offset = (i-(int(sx/80)-1)/2)*78
            face(area,tint,"y",front+side*11,side,x+offset,top*.52,65,top*.38,5)
            face(area,"cream","y",front+side*16,side,x+offset,top*.64,19,4,2)
        if area in ("Kiosk","Buffet"):
            box(area,"wood",x,y,264,sx-37,60,20)
            for dx in (-sx/4,0,sx/4):
                face(area,"cream","y",y+side*30,side,x+dx,264,52,8,3)

    # Reuse the same cabinet arrangement as the other real trade counter.
    supply("Supply",14075,1340,105,"amber")
    for y in (-345,345):
        box("Stage","wood",15100,y,121.8,360,16,2.5)
        for x in (14937,15017,15183,15263):
            box("Stage","maple",x,y,123.5,37,6,1)

    # Old cosmetic chair rims fight the actual chair sides. Move the rim's plane out 0.8 cm.
    for _,c,i,t in instances("M62_Detail_Art_2"):
        p,s = t.translation,t.scale3d
        if abs(p.z-125)<.001 and abs(s.x-.65)<.001 and abs(s.y-.65)<.001:
            updates[c][i]=u.Transform(location=p,scale=V(.666,.666,s.z))

elif floor_key == "control":
    base = (.155,.208,.24,.74,.04,.36,0,0)
    hall = (.22,.27,.29,.74,.045,.38,0,0)
    refine_tiles("M63_Art_Batch_",.7,"Floor",lambda x,y: hall if abs(y)<285 else base)
    # Existing display banks, service faces and card reader details share the security palette.
    retired += [a for a in original if a.get_actor_label().startswith(("M7_Finish_Control_","M7_Control_"))]
    # Some of the original divider fixtures share an exterior plane with their signage.
    for actor,c,i,t in instances("M63_Art_Batch_"):
        p,s=t.translation,t.scale3d
        if abs(s.x-.05)<.001 and abs(s.y-1.90)<.001 and abs(s.z-.55)<.001:
            updates[c][i] = u.Transform(location=V(p.x-1,p.y,p.z),scale=s)
    for y in (-950,0,950):
        x = {-950:24500,0:24600,950:24800}[y]
        for dy in (-67,67):
            face("Checkpoint","graphite","x",x-5,-1,y+dy,123,32,126,5)
            face("Checkpoint","steel","x",x-10,-1,y+dy,125,22,111,5)
            face("Checkpoint","screen","x",x-15,-1,y+dy,153,15,25,3)
            face("Checkpoint","amber","x",x-15,-1,y+dy,117,13,7,3)
    for x,y,top,width in ((25225,-575,115,250),(24575,575,115,250),(26000,0,125,1000)):
        front = x - (100 if top==125 else 125)
        face("Console","graphite","x",front-6,-1,y,54,width-20,88,5)
        face("Console","steel","x",front-11,-1,y,65,width-32,57,5)
        face("Console","teal","x",front-16,-1,y,87,width-42,7,3)
        for offset in ((-65,65) if width==250 else (-330,-165,0,165,330)):
            face("Console","graphite","x",front-16,-1,y+offset,60,54,27,4)
            for k in (-1,0,1):
                face("Console","amber" if k==0 else "screen","x",front-20,-1,y+offset+k*13,62,7,5,3)
            box("Console","rubber",x-25,y+offset,top+12,42,45,9)
            box("Console","graphite",x-13,y+offset,top+40,15,65,48)
            face("Console","glass","x",x-20.5,-1,y+offset,top+40,58,40,4)
            for row in (-9,0,9):
                face("Console","screen","x",x-24.5,-1,y+offset-5,top+40+row,35,3,2)
    supply("Supply",23875,1360,105,"screen")
    for y in (-176,176):
        box("Lift","graphite",23625,y,145,14,25,290)
        face("Lift","steel","x",23632,1,y,160,17,250,5)
        face("Lift","amber","x",23637,1,y,226,11,58,3)

elif floor_key == "energy":
    base = (.13,.172,.18,.80,.04,.39,0,0)
    lane = (.19,.217,.218,.80,.04,.34,0,0)
    refine_tiles("B1_Art_",.7,"Floor",lambda x,y: lane if 950 <= abs(y) <= 1250 else base)
    retired += [a for a in original if a.get_actor_label().startswith("M7_Energy_")]
    for y in (-510,0,510):
        for start, surface, width,height,depth in (
            (35999,"steel",346,325,11),(35988,"graphite",319,296,10),
            (35978,"steel",252,228,8),(35970,"glass",234,209,9),
        ):
            face("Turbine",surface,"x",start,-1,y,252,width,height,depth)
        for z in range(167,339,26):
            face("Turbine","teal","x",35961,-1,y,z,213,12,7)
        for dy in (-118,118):
            face("Turbine","steel","x",35960,-1,y+dy,252,14,222,10)
        face("Turbine","graphite","x",35953,-1,y,252,67,66,11)
        face("Turbine","amber","x",35942,-1,y,252,34,31,5)
        face("Turbine","lens","x",35937,-1,y,252,15,12,3)
        for dy in (-142,142):
            face("Turbine","amber","x",35978,-1,y+dy,366,11,12,4)
    for y in (-1600,1600):
        side = 1 if y<0 else -1
        front = y + side*109
        for x in (34550,34900,35250):
            face("PowerBank","graphite","y",front,side,x,220,201,182,11)
            face("PowerBank","steel","y",front+side*11,side,x,220,180,160,8)
            for dy in (-58,0,58):
                face("PowerBank","rubber","y",front+side*19,side,x+dy,227,44,129,6)
                for z in range(182,273,22):
                    face("PowerBank","teal","y",front+side*25,side,x+dy,z,31,8,3)
            face("PowerBank","amber","y",front+side*19,side,x,294,151,7,3)
        for x in (34565,35235):
            box("PowerBank","graphite",x,y,393,170,157,26)
            box("PowerBank","steel",x,y,449,139,125,90)
            for z in (423,449,476):
                box("PowerBank","teal",x,y,z,152,138,9)
            box("PowerBank","amber",x,y,501,79,74,14)
    for x in (33875,35925):
        for y in (-1225,1225):
            box("ColumnFoot","graphite",x,y,47,217,217,24)
            box("ColumnFoot","amber",x,y,64,214,214,7)

else:
    # Retain collision and flight tags. These old deck patches and the solid yellow
    # rectangle are untagged, non-colliding scenic layers.
    retired += current("M65_DeckTile") + current("M65_HelipadBorder") + current("M65_PadMark")
    assert all(not a.tags and a.get_component_by_class(u.StaticMeshComponent)
               .get_collision_enabled() == u.CollisionEnabled.NO_COLLISION
               for a in retired if a.get_actor_label().startswith("M65_"))
    # Existing arrows and vents share faces. Replace that authored decoration as units.
    retired += [a for a in original if a.get_actor_label() in {"M7_Roof_1","M7_Roof_3","M7_Roof_4"}]
    for x,y,sx,sy in ((41528,0,946,2329),(42700,-940,1400,448),(42700,940,1400,448),
                     (43490,0,174,2329)):
        box("Deck","wall",x,y,.8,sx,sy,1.35)
    for x in (41140,41395,41650,41905):
        box("Approach","teal",x,0,1.93,228,212,.8,variation=.08)
        box("Approach","amber",x-9,0,2.9,100,8,.55)
        for sign in (-1,1):
            box("Approach","amber",x+29,sign*22,3.05,48,9,.55,rotation=R(yaw=-sign*44))
    box("Helipad","graphite",42700,0,4.7,1396,1396,1.25)
    for y in (-686,686):
        box("Helipad","amber",42700,y,5.65,1370,22,.55)
    for x in (42014,43386):
        box("Helipad","amber",x,0,5.75,22,1394,.55)
    for y in (-126,126):
        box("Helipad","cream",42700,y,5.6,367,31,.45)
    box("Helipad","cream",42700,0,5.7,33,246,.45)
    for y in (-1050,1050):
        for x in range(41000,43401,300):
            box("Deck","steel",x,y,1.95,237,12,.7)
    for y in (-1200,1200):
        box("ParapetCap","steel",42000,y,133,3128,38,7)
        for x in range(40810,43311,320):
            box("ParapetCap","graphite",x,y,143,38,32,19)
            box("ParapetCap","teal",x,y,153,25,21,5)
    for x in (40400,43600):
        box("ParapetCap","steel",x,0,134,38,2410,8)
    for y in (-900,900):
        for x in (41091,41120,41149,41178,41226,41255,41281,41323,41351,41379,41427,41457,41487,41515):
            box("Vent","steel",x,y,154.5,12,255,4)
        for sign in (-1,1):
            face("Vent","graphite","y",y+sign*150,sign,41300,76,426,103,6)
            face("Vent","teal","y",y+sign*156,sign,41300,100,386,9,3)
    for y in (-220,220):
        box("Lift","graphite",40812,y,153,19,25,304)
        face("Lift","amber","x",40821.5,1,y,238,12,86,4)
    box("Lift","steel",40812,0,316,22,463,23)
    face("Lift","lens","x",40823,1,0,316,209,7,7)

# Apply only after the full plan has been constructed and checked.
assert len(retired) >= 2
subsystem = u.get_engine_subsystem(u.SubobjectDataSubsystem)
library = u.SubobjectDataBlueprintFunctionLibrary
created = []
with u.ScopedEditorTransaction("M7 floor art rework"):
    for (area, entries) in sorted(groups.items()):
        anchor = entries[0][0].translation
        actor = actors.spawn_actor_from_class(u.Actor,anchor,R())
        actor.set_actor_label(prefix+area)
        actor.set_folder_path("M7/Rework")
        created.append(actor)
        handle,error = subsystem.add_new_subobject(u.AddNewSubobjectParams(
            parent_handle=subsystem.k2_gather_subobject_data_for_instance(actor)[0],
            new_class=u.HierarchicalInstancedStaticMeshComponent))
        component = library.get_associated_object(library.get_data(handle))
        assert isinstance(component,u.HierarchicalInstancedStaticMeshComponent),str(error)
        component.set_static_mesh(cube)
        component.set_material(0,material)
        component.set_collision_profile_name("NoCollision")
        component.set_editor_property("cast_shadow",False)
        component.set_num_custom_data_floats(8)
        indices = component.add_instances([t for t,_ in entries],True,True,False)
        assert len(indices)==len(entries)
        for (index,(_,values)) in zip(indices,entries):
            for slot,value in enumerate(values):
                assert component.set_custom_data_value(index,slot,float(value),index==indices[-1] and slot==7)
    for component, edits in updates.items():
        component.modify()
        for j,(index,transform) in enumerate(edits.items()):
            assert component.update_instance_transform(index,transform,True,j==len(edits)-1,True)
    for component, indices in removals.items():
        component.modify()
        assert component.remove_instances(sorted(set(indices),reverse=True))
    assert actors.destroy_actors(retired)
print("M7_REWORK",floor_key,"new groups",len(created),"new instances",sum(map(len,groups.values())),
      "retired actors",len(retired),"removed faces",sum(map(len,removals.values())),
      "adjusted faces",sum(map(len,updates.values())))

