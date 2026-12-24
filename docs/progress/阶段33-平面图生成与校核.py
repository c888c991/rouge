import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.patches import Rectangle, FancyArrowPatch, Circle
from matplotlib import font_manager
import numpy as np
from collections import deque
from pathlib import Path

font_manager.fontManager.addfont("C:/Windows/Fonts/msyh.ttc")
plt.rcParams["font.family"] = font_manager.FontProperties(fname="C:/Windows/Fonts/msyh.ttc").get_name()
plt.rcParams["axes.unicode_minus"] = False

OUTPUT = Path("docs/progress/阶段33-二楼最终平面图.png")
W,H = 24,20
colors = {
    "floor":"#f8f7f3", "wall":"#34434a", "solid":"#6a7b80", "high":"#997854",
    "low":"#cfad76", "retail":"#efe4ca", "supply":"#cde6eb", "spawn":"#f1ded8",
    "spawn_edge":"#b64f43", "route":"#208180", "lift":"#dceadf"
}
# x1,y1,x2,y2: the exact outlines shown in the plan.
walls, high, low, solid = [], [], [], []
def put(lst,x1,y1,x2,y2):
    lst.append((x1,y1,x2,y2))
def horizontal(y1,y2,x1,x2):
    put(walls,x1,y1,x2,y2)
def vertical(x1,x2,y1,y2):
    put(walls,x1,y1,x2,y2)

# Exterior walls with the original centred elevator doorway.
vertical(0,.20,0,20); vertical(23.8,24,0,20)
horizontal(19.8,20,0,24)
horizontal(0,.2,0,10.5); horizontal(0,.2,13.5,24)

# Four retail shells. Two 2.4 m openings on each front.
for xa,xb,face in [(0.2,4.5,"E"),(19.5,23.8,"W")]:
    for ya,yb in [(0.2,6.8),(13.2,19.8)]:
        if ya < 1:
            doors=[(.65,3.05),(3.75,6.15)]
            horizontal(6.60,6.80,xa,xb)
        else:
            doors=[(13.85,16.25),(16.95,19.35)]
            horizontal(13.20,13.40,xa,xb)
        cursor=ya
        for a,b in doors:
            if face=="E": vertical(xb-.2,xb,cursor,a)
            else: vertical(xa,xa+.2,cursor,a)
            cursor=b
        if face=="E": vertical(xb-.2,xb,cursor,yb)
        else: vertical(xa,xa+.2,cursor,yb)

# South enclosed staff/service island and a low counter facing the elevator.
put(solid,8.25,4.0,14.25,8.0)
put(low,9.5,3.2,13.0,4.0)

# North walk-through retail island. Two side openings, solid N/S walls.
horizontal(12.0,12.2,9.75,15.75); horizontal(15.8,16.0,9.75,15.75)
for xa,xb in [(9.75,9.95),(15.55,15.75)]:
    vertical(xa,xb,12.2,12.5); vertical(xa,xb,15.3,15.8)
put(high,10.25,15.05,15.25,15.75)

# Store furniture: western long shelving; eastern staggered short counters.
put(high,.5,1.15,1.35,5.70)
put(high,.5,14.3,1.35,18.9)
put(low,1.35,16.0,1.90,17.0)
put(high,22.7,1.2,23.75,5.7)
put(high,22.2,14.0,23.75,15.0)
put(high,22.2,18.0,23.75,19.0)
put(low,19.7,16.3,20.75,16.9)

# Offset fixtures along the circulation sides; do not cover storefront openings.
put(high,4.5,3.10,5.25,3.70)
put(high,7.5,5.5,8.25,6.6)
put(high,14.25,5.3,15.65,6.4)
put(low,18.0,3.10,19.5,3.70)
put(low,4.5,16.30,6.0,16.90)
put(high,8.25,15.35,9.75,15.90)
put(high,15.75,15.35,16.5,15.90)
put(high,18.75,16.30,19.5,16.90)

# Cross-aisle advertising panels yield two staggered 2.7 m clear segments.
put(high,9.0,8.0,10.2,9.3)
put(high,13.8,10.7,15.0,12.0)

# B/C service entrances: opaque short screen and 2.4 m access on each side.
put(solid,4.5,9.2,5.3,10.8)
put(solid,18.7,9.2,19.5,10.8)

# Static geometric accessibility check: grid-centre approximation and circular capsule radius.
obstacles=walls+high+low+solid
def reachable(radius=.4, step=.10):
    xs=np.arange(step/2,W,step); ys=np.arange(step/2,H,step)
    X,Y=np.meshgrid(xs,ys)
    blocked=np.zeros(X.shape,dtype=bool)
    for x1,y1,x2,y2 in obstacles:
        dx=np.maximum(np.maximum(x1-X,X-x2),0)
        dy=np.maximum(np.maximum(y1-Y,Y-y2),0)
        blocked |= dx*dx+dy*dy < radius**2-1e-10
    blocked |= (X<radius)|(X>W-radius)|(Y<radius)|(Y>H-radius)
    start=(int(.8/step),int(12/step))
    q=deque([start]); seen={start}
    while q:
        i,j=q.popleft()
        for ni,nj in ((i-1,j),(i+1,j),(i,j-1),(i,j+1)):
            p=(ni,nj)
            if 0<=ni<len(ys) and 0<=nj<len(xs) and not blocked[p] and p not in seen:
                seen.add(p); q.append(p)
    targets={
        "west_convenience":(3.0,2.0),"west_fashion":(3.0,15.1),
        "east_supply":(21.0,2.0),"east_electronics":(21.0,15.5),
        "north_island":(12.75,13.7),"spawn_A":(12.75,18.2),
        "spawn_B":(1.8,8.2),"spawn_C":(22.5,8.1),
        "west_loop":(6.5,15.0),"east_loop":(17.4,15.0),"north_cross":(12.75,17.0),
        "middle_cross":(12.0,10.0),"south_cross":(12.0,2.0)
    }
    checks={name: (int(y/step),int(x/step)) in seen for name,(x,y) in targets.items()}
    print("Static 2D clearance, radius",radius,":",checks)
    assert all(checks.values())
    print("Reachable grid area, approx:",round(len(seen)*step*step,1),"m2")
    return checks
reachable()

# Test direct central sight from the elevator threshold with 2-D high/solid obstacles only.
def segment_rect_hit(a,b,r):
    x1,y1,x2,y2=r
    t0,t1=0.,1.
    for p,d,lo,hi in [(a[0],b[0]-a[0],x1,x2),(a[1],b[1]-a[1],y1,y2)]:
        if abs(d)<1e-10:
            if p<lo or p>hi:return False
        else:
            u,v=(lo-p)/d,(hi-p)/d
            t0=max(t0,min(u,v)); t1=min(t1,max(u,v))
            if t0>t1:return False
    return True
eyes=(12.,.35)
for name,pt in {"A":(12.75,18.2),"B":(1.8,8.2),"C":(22.5,8.1)}.items():
    result=any(segment_rect_hit(eyes,pt,r) for r in walls+high+solid)
    print("Entrance central sight to",name,":", "blocked" if result else "open")
# Central island high wall at exactly y=4; primary head-on view blocked.

fig=plt.figure(figsize=(13.8,12.0),dpi=170,facecolor="#f0eee9")
ax=fig.add_axes([.075,.115,.70,.76])
ax.set_aspect("equal")
ax.set_xlim(-1.8,25.1); ax.set_ylim(-4.9,21.6); ax.axis("off")
def draw_rect(r,fc,ec=None,lw=0.8,ls="-",z=2,alpha=1):
    x1,y1,x2,y2=r
    ax.add_patch(Rectangle((x1,y1),x2-x1,y2-y1,fc=fc,ec=ec or fc,lw=lw,ls=ls,zorder=z,alpha=alpha))
def label(x,y,s,size=10,color="#23373a",weight="normal",z=12,**kw):
    ax.text(x,y,s,ha="center",va="center",fontsize=size,color=color,fontweight=weight,zorder=z,**kw)
def route(a,b,width=1.6):
    ax.add_patch(FancyArrowPatch(a,b,arrowstyle="-|>",mutation_scale=13,linewidth=width,color=colors["route"],zorder=8))
def line(a,b,color="#697b82",lw=1,z=9,ls="-"):
    ax.plot([a[0],b[0]],[a[1],b[1]],color=color,lw=lw,zorder=z,ls=ls)
def point(x,y,t):
    ax.add_patch(Circle((x,y),.48,fc=colors["spawn_edge"],ec="#8a3b35",lw=1,zorder=10))
    label(x,y,t,10,"white","bold")

draw_rect((0,0,24,20),colors["floor"],"#36434a",2,z=1)
for x in range(1,24): line((x,0),(x,20),"#e6e2da",.35,1.5)
for y in range(1,20): line((0,y),(24,y),"#e6e2da",.35,1.5)
# interior area fills, don't treat as obstacles
for r,c in [((.2,.2,4.5,6.8),"retail"),((.2,13.2,4.5,19.8),"retail"),((19.5,.2,23.8,6.8),"supply"),((19.5,13.2,23.8,19.8),"retail"),((9.75,12,15.75,16),"retail")]:
    draw_rect(r,colors[c],z=2)
for r in [(0.2,6.8,4.5,13.2),(19.5,6.8,23.8,13.2),(10.65,16.35,14.85,19.7)]:
    draw_rect(r,colors["spawn"],colors["spawn_edge"],1.2,"--",z=2.3,alpha=.93)
# exact geometry
for group,c,ec in [(walls,"wall","#26343a"),(solid,"solid","#34434a"),(high,"high","#6d5239"),(low,"low","#8d7247")]:
    for r in group: draw_rect(r,colors[c],ec,.75,z=5)
# shop interact zone
draw_rect((19.8,.9,22.55,5.9),"#99c9d0","#4b919e",1.0,"--",z=3,alpha=.23)
# elevator (cab envelope)
draw_rect((10,-4,14,0),colors["lift"],"#507b67",1.7,z=2)
line((10.5,0),(13.5,0),"#dceadf",3.8,6)
label(12,-2,"主电梯\n4 × 4 m",10,"#315c49","bold")
# labels
label(2.8,3.45,"便利店",9.3,weight="bold")
label(2.9,16.55,"服装店",9.1,weight="bold")
label(21.1,3.4,"补给商店",8.8,"#245b69","bold")
label(21.2,17.45,"电子精品店",8.8,weight="bold")
label(11.25,6.0,"封闭服务间\n实体遮挡墙",11,"white","bold")
label(12.75,13.5,"中央开放商铺",9.5,weight="bold")
point(12.75,18.2,"A"); label(12.75,17.2,"北部卸货口",8.7,colors["spawn_edge"])
point(1.8,8.2,"B"); label(2.25,11.3,"西员工后场",8.7,colors["spawn_edge"])
point(22.5,8.1,"C"); label(21.75,11.3,"东员工后场",8.7,colors["spawn_edge"])
# two circuits plus middle connection; arrows represent moving in either direction
for a,b in [
    ((6.5,2.0),(6.5,7.8)),((6.5,11.5),(6.5,17.9)),
    ((17.2,17.9),(17.2,11.5)),((17.2,7.8),(17.2,2.0)),
    ((7.1,2.0),(16.6,2.0)),((16.6,10.0),(10.8,10.0)),((10.8,10.0),(7.1,10.0)),
    ((7.1,17.9),(10.1,17.9)),((15.4,17.9),(16.8,17.9))
]:route(a,b)
label(12,2.5,"南横通道",8.7,colors["route"],"bold")
label(12.4,10.0,"",8,colors["route"])
label(12.0,9.45,"中段换边",8.5,colors["route"],"bold")
label(12,0.82,"入场 / 回梯",8.5,"#315c49","bold")
# pointer showing sight interruption
line((12,.5),(12,3.18),"#ae633a",1.1,8,"--")
label(13.6,3.45,"↓",10,"#ae633a","bold")
# dimensions
line((0,20.7),(24,20.7))
for x in (0,24): line((x,20.47),(x,20.93))
label(12,21.02,"24 m",11,weight="bold")
line((-.65,0),(-.65,20))
for y in (0,20):line((-.9,y),(-.4,y))
ax.text(-1.0,10,"20 m",rotation=90,ha="center",va="center",fontsize=11,fontweight="bold",color="#34434a")
label(24.0,21.1,"北 ↑",10,"#34434a","bold")

# Right editorial key and design details.
key=fig.add_axes([.785,.195,.185,.65]); key.axis("off")
key.text(.01,.99,"路线与建筑",fontsize=15,fontweight="bold",color="#263b3f",va="top",transform=key.transAxes)
entries=[
    ("#34434a","实体墙","完全阻断视线"),
    ("#997854","高货架 / 广告隔断","用于近角遭遇"),
    ("#cfad76","矮柜 / 展柜","低位掩体"),
    ("#cde6eb","清场补给店","避开回梯动线"),
    ("#f1ded8","刷怪缓冲区","虚线不是墙"),
    ("#208180","双回环 / 换边","通行方向不限")
]
for i,(c,t,s) in enumerate(entries):
    yy=.89-i*.095
    key.add_patch(Rectangle((.01,yy-.035),.09,.04,transform=key.transAxes,fc=c,ec="#526064",lw=.6))
    key.text(.13,yy,t,fontsize=10,fontweight="bold",color="#263b3f",va="top",transform=key.transAxes)
    key.text(.13,yy-.039,s,fontsize=8.7,color="#607174",va="top",transform=key.transAxes)
key.plot([.01,.95],[.315,.315],color="#c2c5bc",lw=1,transform=key.transAxes)
key.text(.01,.28,"战斗区 480 m²",fontsize=11.2,fontweight="bold",color="#263b3f",va="top",transform=key.transAxes)
key.text(.01,.224,"一楼面积的约 67%",fontsize=9.3,color="#607174",va="top",transform=key.transAxes)
key.text(.01,.16,"主通路 3.5–4 m 为目标\n局部绕行约 2.7–3 m\n店门净宽 2.4 m\n中央商铺侧门 2.8 m",fontsize=9.6,color="#263b3f",va="top",linespacing=1.7,transform=key.transAxes)

fig.text(.075,.955,"ROUGE    /    2F",ha="left",fontsize=14,fontweight="bold",color="#657a78")
fig.text(.075,.908,"综合购物商场  ·  平面定稿候选",ha="left",fontsize=25,fontweight="bold",color="#243b40")
fig.text(.075,.871,"A2   /   米制平面图   /   每格 1 米   /   供玩家确认后进入灰盒",ha="left",fontsize=11,color="#637475")
fig.text(.075,.071,"设计说明：主电梯出口正对实体服务间，左右通道各有商店。家具保留错位布局；北、南及中部均可换边。",ha="left",fontsize=10,color="#3e5357")
fig.text(.075,.044,"图为碰撞和路线规划。实际敌人拥堵、第一人称视野及战斗节奏仍需 UE 灰盒与真人试玩确认。",ha="left",fontsize=9.5,color="#617173")
fig.savefig(OUTPUT,facecolor=fig.get_facecolor(),dpi=170,bbox_inches="tight",pad_inches=.22)
print("Saved",OUTPUT)



# Sample three positions along the doorway against the spawn centre and eight scatter points.
from math import cos, sin, pi
for name, (x,y) in {"A":(12.75,18.2), "B":(1.8,8.2), "C":(22.5,8.1)}.items():
    samples = [(x,y)] + [(x+.7*cos(i*pi/4),y+.7*sin(i*pi/4)) for i in range(8)]
    count = sum(any(segment_rect_hit((eye,.35), pt, r) for r in walls+high+solid)
                for eye in (10.9,12,13.1) for pt in samples)
    print(name, "occluded sampled lines:", count, "/ 27")
    assert count == 27
