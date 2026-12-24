"""Generate a small RGB-packed pixel pattern texture for lobby materials."""
from pathlib import Path
import random
from PIL import Image

rng=random.Random(1723)
size=128
# R: stone mottles; G: wood grain; B: brushed metal.
coarse=[[rng.randint(-28,28) for _ in range(16)] for _ in range(16)]
fine=[[rng.randint(-15,15) for _ in range(64)] for _ in range(64)]
wood_lines=[rng.randint(-24,24) for _ in range(32)]
metal_lines=[rng.randint(-11,11) for _ in range(64)]
wood_cells=[[rng.randint(-12,12) for _ in range(8)] for _ in range(32)]
def clamp(x): return max(0,min(255,int(x)))
img=Image.new("RGB",(size,size))
for y in range(size):
    for x in range(size):
        stone=128+coarse[y//8][x//8]+fine[y//2][x//2]
        if (x//4+y//4)%11==0: stone-=9
        wood=128+wood_lines[y//4]+wood_cells[y//4][x//16]+fine[y//2][x//2]//3
        if y%16<2: wood-=17
        metal=128+metal_lines[y//2]+coarse[y//8][x//8]//4
        if y%12==0: metal+=15
        img.putpixel((x,y),(clamp(stone),clamp(wood),clamp(metal)))
out=Path(__file__).resolve().parents[1]/"Saved"/"T_LobbySurfacePatterns.png"
out.parent.mkdir(exist_ok=True)
img.save(out)
print(out)

