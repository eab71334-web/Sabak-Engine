#!/usr/bin/env python3
"""Writes a synthetic tracking file (a walking stick-figure person + a moving horse box) to test the engine side without a real video."""
import json, math, sys
W,H,FPS,N=1280,720,30,90
def person(i,x0,vx,yfeet,hpx,phase):
    out=[]; 
    for f in range(N):
        t=f/FPS; cx=x0+vx*t; s=hpx/1.75   # px per metre
        sw=math.sin(2*math.pi*1.8*t+phase)
        def P(dx,dy,c=0.95): return [cx+dx*s, yfeet-dy*s, c]
        hipy=0.95; shy=1.45
        kp=[None]*17
        kp[0]=P(0.0,1.65); kp[1]=P(-0.03,1.68); kp[2]=P(0.03,1.68); kp[3]=P(-0.08,1.66); kp[4]=P(0.08,1.66)
        kp[5]=P(0.18,shy); kp[6]=P(-0.18,shy)
        kp[7]=P(0.20,1.18); kp[8]=P(-0.20,1.18)
        kp[9]=P(0.20+0.0,0.92+0.0); kp[10]=P(-0.20,0.92)
        # arms swing opposite to legs (screen-plane projection: shorten when swinging)
        kp[9]=P(0.20+0.12*sw,0.95+0.05*abs(sw)); kp[10]=P(-0.20-0.12*sw,0.95+0.05*abs(sw))
        kp[11]=P(0.09,hipy); kp[12]=P(-0.09,hipy)
        kp[13]=P(0.09+0.20*sw,0.52+0.03*abs(sw)); kp[14]=P(-0.09-0.20*sw,0.52+0.03*abs(sw))
        kp[15]=P(0.09+0.30*sw,0.05+0.10*max(0,-sw)); kp[16]=P(-0.09-0.30*sw,0.05+0.10*max(0,sw))
        out.append(kp)
    boxes=[[min(k[0] for k in kp), min(k[1] for k in kp), max(k[0] for k in kp), max(k[1] for k in kp)] for kp in out]
    return {"id":i,"cls":"person","f0":0,"boxes":boxes,"kps":out}
tracks=[person(1,200,60,640,420,0.0), person(2,900,-40,560,300,1.5)]
hb=[]
for f in range(N):
    t=f/FPS; cx=300+120*t; hb.append([cx-170,380,cx+170,520])
tracks.append({"id":3,"cls":"horse","f0":0,"boxes":hb})
json.dump({"version":1,"fps":FPS,"width":W,"height":H,"tracks":tracks}, open(sys.argv[1] if len(sys.argv)>1 else "test.sabakscene.json","w"))
