from PIL import Image, ImageDraw, ImageFont
from pathlib import Path
import math
out=Path(__file__).resolve().parent
im=Image.new("RGB",(1500,1040),"#101b28")
d=ImageDraw.Draw(im)
font="C:/Windows/Fonts/msyh.ttc"
def label(x,y,s,n=22,c="#e5edf4",a="mm"):
    d.text((x,y),s,font=ImageFont.truetype(font,n),fill=c,anchor=a)
def xy(x,y): return (530+x*26,532-y*26)
def rect(x1,y1,x2,y2,c,edge=None,w=1):
    d.rectangle((*xy(x1,y2),*xy(x2,y1)),fill=c,outline=edge,width=w)
def line(points,c,w=3):
    d.line([xy(*p) for p in points],fill=c,width=w,joint="curve")
def arrow(points,c,w=5):
    line(points,c,w)
    (a,b),(x,y)=[xy(*p) for p in points[-2:]]
    t=math.atan2(y-b,x-a)
    d.polygon([(x,y),(x-17*math.cos(t-.48),y-17*math.sin(t-.48)),
               (x-17*math.cos(t+.48),y-17*math.sin(t+.48))],fill=c)
def tag(x,y,s,n=20,c="#e5edf4"):label(*xy(x,y),s,n,c)
label(60,40,"ROUGE  /  M6.5",24,"#78d9ca","lm")
label(60,100,"楼顶 · 紧急撤离区",42,"#f3f6fa","lm")
label(1440,55,"阶段 47  /  平面确认稿",22,"#a6bdce","rm")
rect(-16,-12,16,12,"#293d50","#9bb1c0",4)
for x in range(-15,16):line([(x,-11.9),(x,11.9)],"#344a5a",1)
for y in range(-11,12):line([(-15.9,y),(15.9,y)],"#344a5a",1)
rect(-16,-2,-12,2,"#536579","#b6c4ce",3)
tag(-14,0,"备用梯",19)
rect(-11,-3,-3,3,"#33565c","#60938f",2)
tag(-7,1.5,"引导通道",22,"#a9e7db")
for y in (-1,1):line([(-11,y),(-3,y)],"#59857f",1)
for y in (-8,8):
    rect(-11,y-2.3,-4,y+2.3,"#455c70","#7791a5",2)
    for x in (-9.5,-7.5,-5.5):
        rect(x-.55,y-1.3,x+.55,y+1.3,"#718598","#91a6b3")
    tag(-7.5,y+1.8,"通风设备",17)
rect(0,-7,14,7,"#435363","#d9ae63",4)
rect(.7,-6.3,13.3,6.3,"#344657","#bd9556",2)
for x in (0.35,13.65):
    for y in (-6.65,6.65):
        px,py=xy(x,y)
        d.ellipse((px-5,py-5,px+5,py+5),fill="#ffb953")
# H mark
line([(5,-3),(5,3)],"#d6b274",11)
line([(9,-3),(9,3)],"#d6b274",11)
line([(5,0),(9,0)],"#d6b274",11)
tag(7,-4.8,"直升机停机坪",22,"#ffdb91")
arrow([(-12,0),(-9,0),(-3,0),(.2,0)],"#66d9c5",5)
arrow([(15.3,10.4),(12.2,8.6),(9.7,5.2)],"#ffb95b",5)
tag(11.8,11,"直升机进场",17,"#ffcb78")
label(530,876,"屋顶 32 × 24 米（设计初值）",22,"#b5c8d6")
d.rounded_rectangle((1010,198,1450,856),radius=15,fill="#1c2b3a",outline="#405669",width=2)
label(1040,238,"动线与演出",27,"#f1f4f7","lm")
for i,(title,desc,col) in enumerate([
 ("01  备用电梯","B1 清场后解锁，按 E 出发","#c5d5e3"),
 ("02  引导通道","出门直视停机坪，地面箭头引导","#78d9ca"),
 ("03  直升机进场","出梯后从东北方向飞入并降落","#ffcb78"),
 ("04  胜利结算","降落完成后自动显示胜利","#ffcb78")]):
    y=300+i*124
    label(1040,y,title,23,col,"lm")
    # manual wrapping
    descs=[desc] if len(desc)<19 else [desc[:15],desc[15:]]
    for j,t in enumerate(descs):label(1040,y+37+j*26,t,18,"#c6d4df","lm")
label(60,940,"青色箭头  玩家动线",21,"#78d9ca","lm")
label(390,940,"金色箭头  直升机进场",21,"#ffcb78","lm")
label(60,991,"俯视示意 · 屋顶边缘设护栏与边界碰撞 · 具体尺寸待试玩调整",20,"#a6bdce","lm")
im.save(out/"阶段47-楼顶平面图.png")
