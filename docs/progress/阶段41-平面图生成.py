from PIL import Image, ImageDraw, ImageFont
from pathlib import Path
import math

out=Path(__file__).resolve().parent
im=Image.new("RGB",(1600,1280),"#101b28")
d=ImageDraw.Draw(im)
fontpath="C:/Windows/Fonts/msyh.ttc"
def font(n): return ImageFont.truetype(fontpath,n)
def label(x,y,s,n=22,c="#e8eff5",anchor="mm"):
    d.text((x,y),s,font=font(n),fill=c,anchor=anchor)
def xy(x,y): return (612+32*x,596-32*y)
def rect(x1,y1,x2,y2,fill,outline=None,width=1):
    a=xy(x1,y2); b=xy(x2,y1)
    d.rectangle((*a,*b),fill=fill,outline=outline,width=width)
def line(points,col,width=4):
    d.line([xy(*p) for p in points],fill=col,width=width,joint="curve")
def dash(points,col,width=4,on=12,off=8):
    pts=[xy(*p) for p in points]
    for (x,y),(xx,yy) in zip(pts,pts[1:]):
        dx,dy=xx-x,yy-y; length=math.hypot(dx,dy)
        if not length: continue
        t=0
        while t<length:
            end=min(length,t+on)
            d.line((x+dx*t/length,y+dy*t/length,x+dx*end/length,y+dy*end/length),fill=col,width=width)
            t+=on+off
label(70,49,"ROUGE  /  M6.3",25,"#77d7ce","lm")
label(70,98,"四楼 · 安保管制区",43,"#f1f4f7","lm")
label(1530,67,"阶段 41   /   平面确认稿",22,"#9fb4c8","rm")
rect(-16,-13,16,13,"#26394b","#8095a8",4)
rect(-11,-5,-3.5,5,"#304858")
rect(3.5,-5,11,5,"#304858")
rect(-15.8,-12.8,15.8,-7.2,"#293d50")
for x in range(-15,16):
    line([(x,-12.9),(x,12.9)],"#34495a",1)
for y in range(-12,13):
    line([(-15.9,y),(15.9,y)],"#34495a",1)
# Main perimeter and inner routes.
dash([(0,-12.8),(0,-7),(-13.5,-7),(-13.5,8),(13.5,8),(13.5,-7),(0,-7)],"#62d6c5",5)
dash([(-3.1,-6.5),(-3.1,6.5),(3.1,6.5),(3.1,-6.5),(-3.1,-6.5)],"#e3ad62",4,9,7)
dash([(0,8),(0,6.5)],"#e3ad62",4,9,7)
dash([(0,-7),(0,-6.5)],"#e3ad62",4,9,7)
# Rectangular solid fixtures.
blocks=[
    (-10.5,-4,-8.5,1,"W1"),(-7,2,-4.5,4.5,"W2"),
    (4.5,-4.5,7,-2,"E1"),(8.5,-1,10.5,4,"E2"),
    (-1,-3,1,3,"中隔")]
for x1,y1,x2,y2,t in blocks:
    rect(x1,y1,x2,y2,"#61768a","#a2b3c0",2)
    px,py=xy((x1+x2)/2,(y1+y2)/2)
    label(px,py,t,19,"#ffffff")
rect(-5,10,5,12,"#50697e","#9eb1c2",2)
label(*xy(0,11),"北侧联络区",20)
rect(10,-12,14,-8.5,"#6b5030","#e2b96f",3)
label(*xy(12,-10.25),"补给",24,"#ffe0a8")
rect(-2,-17,2,-13,"#236271","#71d8d0",3)
label(*xy(0,-15),"电梯",23,"#e6ffff")
line([(-1.8,-13),(1.8,-13)],"#71d8d0",5)
for x,y,t in [(-8,10.8,"A"),(-14,3,"B"),(14,3,"C")]:
    px,py=xy(x,y)
    d.ellipse((px-16,py-16,px+16,py+16),fill="#b34d60",outline="#ffb3bd",width=2)
    label(px,py,t,18,"#ffffff")
label(*xy(-6.4,-1.7),"西区",22,"#bcd7e8")
label(*xy(6.7,1),"东区",22,"#bcd7e8")
# Dimensions
d.line((100,155,1124,155),fill="#9fb4c8",width=2)
for x in (100,1124): d.line((x,148,x,164),fill="#9fb4c8",width=2)
label(612,147,"32 米",19,"#bdd0df","mb")
d.line((72,180,72,1012),fill="#9fb4c8",width=2)
for y in (180,1012):d.line((65,y,80,y),fill="#9fb4c8",width=2)
label(53,596,"26",18,"#bdd0df")
# Right side legend
d.rounded_rectangle((1170,176,1555,1138),radius=18,fill="#1a2938",outline="#354b5d",width=2)
label(1200,218,"平面图例",29,"#f1f4f7","lm")
def swatch(y,col,title,lines):
    d.rounded_rectangle((1200,y-10,1224,y+12),radius=4,fill=col)
    label(1238,y,title,22,"#e8eff5","lm")
    for i,s in enumerate(lines): label(1200,y+37+i*29,s,19,"#a9bdce","lm")
swatch(278,"#62d6c5","外围回路",["连接南侧电梯、东西外廊","和北侧联络区。"])
swatch(403,"#e3ad62","内部通路",["绕开中隔与两侧设施。","南北两端均可连接。"])
swatch(528,"#61768a","实体设施",["W1/W2、E1/E2 为错位","隔断与值班设施。"])
swatch(653,"#b34d60","A / B / C",["候选生成点，位置待寻路","与实际生成范围验证。"])
swatch(778,"#6b5030","补给店",["东南侧，面向通路。"])
label(1200,914,"方向",22,"#e8eff5","lm")
label(1200,951,"上北、下南、左西、右东",19,"#a9bdce","lm")
label(1200,1010,"尺寸均为设计初值",19,"#e3ad62","lm")
label(1200,1042,"电梯不计入 32 × 26 米",19,"#a9bdce","lm")
label(70,1190,"路线为示意，可双向通行。隔断高度、碰撞与导航在制作后实测。",22,"#a9bdce","lm")
label(70,1230,"方案 A  /  双区环廊",19,"#77d7ce","lm")
im.save(out/"阶段41-四楼合并平面图.png")
