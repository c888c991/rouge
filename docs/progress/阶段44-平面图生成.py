from PIL import Image,ImageDraw,ImageFont
from pathlib import Path
import math
out=Path(__file__).resolve().parent
im=Image.new("RGB",(1600,1390),"#101b28")
d=ImageDraw.Draw(im)
fp="C:/Windows/Fonts/msyh.ttc"
def label(x,y,s,n=22,c="#e8eff5",anchor="mm"):
    d.text((x,y),s,font=ImageFont.truetype(fp,n),fill=c,anchor=anchor)
def xy(x,y):return 610+29*x,665-29*y
def rect(x1,y1,x2,y2,c,edge=None,w=1):
    d.rectangle((*xy(x1,y2),*xy(x2,y1)),fill=c,outline=edge,width=w)
def line(ps,c,w=3):
    d.line([xy(*p) for p in ps],fill=c,width=w,joint="curve")
def dash(ps,c,w=4):
    pts=[xy(*p) for p in ps]
    for (x,y),(a,b) in zip(pts,pts[1:]):
        dx,dy=a-x,b-y;l=math.hypot(dx,dy);t=0
        while t<l:
            e=min(l,t+13)
            d.line((x+dx*t/l,y+dy*t/l,x+dx*e/l,y+dy*e/l),fill=c,width=w)
            t+=21
label(70,48,"ROUGE  /  M6.4",25,"#77d7ce","lm")
label(70,98,"B1 · 地下能源设施",43,"#f1f4f7","lm")
label(1530,65,"阶段 44   /   平面确认稿",22,"#9fb4c8","rm")
rect(-18,-16,18,16,"#26394b","#8095a8",4)
for x in range(-17,18):line([(x,-15.9),(x,15.9)],"#34495a",1)
for y in range(-15,16):line([(-17.9,y),(17.9,y)],"#34495a",1)
rect(-9,-8,9,8,"#345761","#5c8a91",2)
label(*xy(0,-2),"中央开阔活动区",27,"#c6e9e5")
label(*xy(0,-3.4),"18 × 16 米（初值）",19,"#a9cace")
dash([(-10.5,-8.5),(-10.5,8.5),(10.5,8.5),(10.5,-8.5),(-10.5,-8.5)],"#62d6c5",5)
dash([(0,-16),(0,-8.5)],"#62d6c5",5)
dash([(10.5,-8),(15.5,-8),(15.5,-11.5)],"#e3ad62",4)
rect(-8,11,8,15,"#50697e","#a6bac9",2)
label(*xy(0,13),"北侧能源设施",23)
for x in (-1,1):
    rect(x*16-1,-5,x*16+1,5,"#50697e","#a6bac9",2)
    px,py=xy(x*16,0)
    label(px,py,"西" if x<0 else "东",19)
    label(px,py+25,"设备",17)
for x in (-12.25,12.25):
    for y in (-10.25,10.25):
        rect(x-1,y-1,x+1,y+1,"#788a9b","#b4c1cb",2)
        label(*xy(x,y),"柱",18)
rect(13.5,-15.5,17.5,-11.5,"#6b5030","#e2b96f",3)
label(*xy(15.5,-13.5),"备用梯",18,"#ffe0a8")
rect(-2,-20,2,-16,"#236271","#71d8d0",3)
label(*xy(0,-18),"主梯",21,"#e6ffff")
line([(-1.8,-16),(1.8,-16)],"#71d8d0",5)
px,py=xy(0,5)
d.ellipse((px-18,py-18,px+18,py+18),fill="#b34d60",outline="#ffb3bd",width=2)
label(px,py,"B",18,"#ffffff")
label(px+28,py,"Boss 候选起点",19,"#ffd3d8","lm")
d.line((88,175,1132,175),fill="#9fb4c8",width=2)
for x in (88,1132):d.line((x,168,x,182),fill="#9fb4c8",width=2)
label(610,168,"36 米",19,"#bdd0df","mb")
d.line((62,201,62,1129),fill="#9fb4c8",width=2)
for y in (201,1129):d.line((55,y,70,y),fill="#9fb4c8",width=2)
label(43,665,"32",18,"#bdd0df")
d.rounded_rectangle((1170,195,1555,1235),radius=18,fill="#1a2938",outline="#354b5d",width=2)
label(1200,230,"平面图例",29,"#f1f4f7","lm")
def legend(y,c,title,lines):
    d.rounded_rectangle((1200,y-10,1224,y+12),radius=4,fill=c)
    label(1238,y,title,22,"#e8eff5","lm")
    for i,s in enumerate(lines):label(1200,y+37+i*29,s,19,"#a9bdce","lm")
legend(285,"#345761","中央活动区",["保持地面连续、开阔。","尺寸待 Boss 体积验证。"])
legend(408,"#62d6c5","主通路",["连接主梯与活动区，","沿外围形成回路。"])
legend(531,"#e3ad62","备用梯通路",["连接东南备用梯。","胜利后可用。"])
legend(654,"#50697e","大型设施",["北侧能源设施与东西设备。","外观细节后续制作。"])
legend(777,"#788a9b","承重柱",["四处错开布置，","净距待导航验证。"])
legend(900,"#b34d60","候选起点",["Boss 起点仅示意，","待模型尺寸与行为确认。"])
label(1200,1045,"方向",22,"#e8eff5","lm")
label(1200,1083,"上北、下南、左西、右东",19,"#a9bdce","lm")
label(1200,1143,"尺寸均为设计初值",19,"#e3ad62","lm")
label(1200,1176,"电梯不计入场地尺寸",19,"#a9bdce","lm")
label(70,1300,"主梯由四楼故障下坠抵达；备用梯通往后续楼顶。路线为示意。",22,"#a9bdce","lm")
label(70,1342,"方案 A  /  开阔机房",19,"#77d7ce","lm")
im.save(out/"阶段44-B1合并平面图.png")
