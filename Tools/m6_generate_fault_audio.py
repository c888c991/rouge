"""Generate original procedural sound cues for the B1 lift failure."""
from pathlib import Path
import math, random, wave, array
out=Path(__file__).resolve().parents[1]/"SourceAssets"/"Audio"
out.mkdir(parents=True,exist_ok=True)
rate=44100
def write(name,duration,fn):
    rng=random.Random(8164)
    samples=array.array("h")
    low=0.
    for i in range(int(duration*rate)):
        t=i/rate
        low=.97*low+.03*rng.uniform(-1,1)
        v=fn(t,low)
        fade=min(1,t/.035,(duration-t)/.12)
        samples.append(int(max(-.92,min(.92,v*max(0,fade)))*32767))
    with wave.open(str(out/(name+".wav")),"wb") as f:
        f.setnchannels(1);f.setsampwidth(2);f.setframerate(rate);f.writeframes(samples.tobytes())
def fault(t,n):
    sweep=2*math.pi*(68*t+23*t*t)
    scrape=(math.sin(2*math.pi*(180*t+40*t*t))+.35*math.sin(2*math.pi*(350*t+71*t*t)))
    return (.14*math.sin(sweep)+.055*scrape*(.5+.5*math.sin(28*t))+.55*n)*min(1,t/.18)
def crash(t,n):
    return (.58*math.sin(2*math.pi*(54*t-12*t*t))*math.exp(-5*t)
            +.8*n*math.exp(-3.8*t)+.13*math.sin(2*math.pi*163*t)*math.exp(-12*t))
write("S_M6_Lift_Fault",3.6,fault)
write("S_M6_Lift_Crash",1.15,crash)
print("LIFT_AUDIO_WRITTEN",out)
