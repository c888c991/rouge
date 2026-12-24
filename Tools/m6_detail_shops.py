import unreal as u
levels=u.get_editor_subsystem(u.LevelEditorSubsystem)
editor=u.get_editor_subsystem(u.UnrealEditorSubsystem)
actors=u.get_editor_subsystem(u.EditorActorSubsystem)
path="/Game/Greybox/Maps/L_M6_Shopping_2F"
levels.load_level(path)
world=editor.get_editor_world()
assert world.get_path_name().split(".")[0]==path
block=u.load_class(None,"/Script/Rouge.GreyboxBlock")
def pos(x,y,z): return u.Vector(5300+y*100,-1200+x*100,z)
def box(name,x,y,z,sx,sy,sz,c,collision=False):
    a=actors.spawn_actor_from_class(block,pos(x,y,z),u.Rotator())
    a.set_actor_label("M61_Detail_"+name)
    a.set_editor_property("block_size",u.Vector(sy*100,sx*100,sz))
    a.set_editor_property("block_color",u.LinearColor(*c,1))
    a.set_editor_property("block_collision",collision)
    a.refresh_block()
def sign(name,txt,x,y,z,yaw):
    a=actors.spawn_actor_from_class(u.TextRenderActor,pos(x,y,z),u.Rotator(yaw=yaw))
    a.set_actor_label("M61_Detail_"+name)
    t=a.get_component_by_class(u.TextRenderComponent)
    t.set_text(txt)
    t.set_world_size(33)
    t.set_horizontal_alignment(u.HorizTextAligment.EHTA_CENTER)
    t.set_text_render_color(u.Color(240,225,175,255))
ink=(.06,.09,.11)
gold=(.85,.50,.15)
stores=[("MARKET",4.5,3.4,90,(.10,.46,.30),2.3,2.0),
        ("FASHION",4.5,16.6,90,(.50,.19,.35),2.3,15.3),
        ("TECH",19.5,16.6,-90,(.10,.35,.58),21.3,14.8),
        ("SUPPLY",19.5,3.4,-90,(.06,.46,.66),21.3,3.4)]
for name,x,y,yaw,c,cx,cy in stores:
    box(name+"Fascia",x,y,345,.24,6.1,65,c)
    sign(name,name,x+(.15 if yaw==90 else -.15),y,345,yaw)
    box(name+"Counter",cx,cy,52,.65,1.45,104,ink,True)
    box(name+"Top",cx,cy,108,.72,1.5,8,c)
    for j in range(3):
        box(name+"Item"+str(j),cx,cy+(j-1)*.40,126,.25,.26,28,gold if j==1 else c)
sign("Central","RETAIL",12,11.94,270,180)
sign("LiftGuide","LIFT",12,3.94,260,180)
assert u.EditorAssetLibrary.save_asset(path,only_if_is_dirty=False)
print("M61_DETAILS_SAVED")

