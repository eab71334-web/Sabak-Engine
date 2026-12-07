#include "renderer.h"
#include "gl.h"
#include <cstdio>
#include <string>
namespace sk {
static bool g_bad=false;
static unsigned compile(unsigned type,const char* src){unsigned s=glCreateShader(type);glShaderSource(s,1,&src,nullptr);glCompileShader(s);int ok=0;glGetShaderiv(s,GL_COMPILE_STATUS,&ok);
  if(!ok){g_bad=true;char b[2048];glGetShaderInfoLog(s,2048,nullptr,b);std::fprintf(stderr,"shader error: %s\n",b);}return s;}
static unsigned link(const char* vs,const char* fs){unsigned p=glCreateProgram();glAttachShader(p,compile(GL_VERTEX_SHADER,vs));glAttachShader(p,compile(GL_FRAGMENT_SHADER,fs));glLinkProgram(p);int lk=0;glGetProgramiv(p,GL_LINK_STATUS,&lk);if(!lk)g_bad=true;return p;}

static const char* VS=R"(#version 300 es
layout(location=0) in vec3 aPos; layout(location=1) in vec3 aNrm;
#ifdef SKIN
layout(location=2) in vec2 aUV; layout(location=3) in uvec4 aJ; layout(location=4) in vec4 aW; uniform mat4 uJ[128]; layout(location=5) in vec4 aVC;
#else
layout(location=2) in vec3 aCol;
#endif
uniform mat4 uModel,uVP,uLightVP; uniform vec3 uTint; uniform vec4 uSway; uniform vec4 uHC[6]; uniform float uHT; uniform vec4 uCl; uniform vec4 uCS[3];
out vec3 vW; out vec3 vN; out vec3 vC; out vec4 vL; out vec2 vUV; out vec3 vVC;
#ifdef SKIN
vec4 qm(vec4 a,vec4 b){return vec4(a.w*b.xyz+b.w*a.xyz+cross(a.xyz,b.xyz),a.w*b.w-dot(a.xyz,b.xyz));}
vec4 m2q(mat4 M){float tr=M[0][0]+M[1][1]+M[2][2];vec4 q;
 if(tr>0.0){float s=sqrt(tr+1.0)*2.0;q=vec4((M[1][2]-M[2][1])/s,(M[2][0]-M[0][2])/s,(M[0][1]-M[1][0])/s,0.25*s);}
 else if(M[0][0]>M[1][1]&&M[0][0]>M[2][2]){float s=sqrt(1.0+M[0][0]-M[1][1]-M[2][2])*2.0;q=vec4(0.25*s,(M[1][0]+M[0][1])/s,(M[2][0]+M[0][2])/s,(M[1][2]-M[2][1])/s);}
 else if(M[1][1]>M[2][2]){float s=sqrt(1.0+M[1][1]-M[0][0]-M[2][2])*2.0;q=vec4((M[1][0]+M[0][1])/s,0.25*s,(M[2][1]+M[1][2])/s,(M[2][0]-M[0][2])/s);}
 else{float s=sqrt(1.0+M[2][2]-M[0][0]-M[1][1])*2.0;q=vec4((M[2][0]+M[0][2])/s,(M[2][1]+M[1][2])/s,0.25*s,(M[0][1]-M[1][0])/s);}
 return q;}
// dual-quaternion skinning (no candy-wrapper twisting); falls back to linear blend when a joint has scale
bool dqs(vec3 p,vec3 n,out vec3 op,out vec3 on){
 uint J[4]=uint[4](aJ.x,aJ.y,aJ.z,aJ.w);float Wt[4]=float[4](aW.x,aW.y,aW.z,aW.w);vec4 R=vec4(0.0),D=vec4(0.0),r0=vec4(0.0);
 for(int i=0;i<4;i++){if(Wt[i]<=0.0)continue;mat4 M=uJ[J[i]];if(abs(length(M[0].xyz)-1.0)>0.04||abs(length(M[1].xyz)-1.0)>0.04)return false;
  vec4 q=normalize(m2q(M));vec4 d=0.5*qm(vec4(M[3].xyz,0.0),q);if(i==0||dot(q,r0)>=0.0){if(r0==vec4(0.0))r0=q;}else{q=-q;d=-d;}
  R+=Wt[i]*q;D+=Wt[i]*d;}
 float l=length(R);if(l<1e-5)return false;R/=l;D/=l;vec3 t=2.0*(D.w*(-R.xyz)+R.w*D.xyz+cross(D.xyz,-R.xyz));
 op=p+2.0*cross(R.xyz,cross(R.xyz,p)+R.w*p)+t;on=n+2.0*cross(R.xyz,cross(R.xyz,n)+R.w*n);return true;}
#endif
vec3 clothOff(vec3 rp,vec3 nrm){ float m; vec3 sw; if(uCl.x<1.5){ m=clamp((uCl.y+0.12-rp.y)/0.24,0.0,1.0); m=max(m,clamp((abs(rp.x)-uCl.z)/0.22,0.0,1.0)*0.55); sw=uCS[0].xyz; } else { m=clamp((uCl.y-rp.y)/max(uCl.y-uCl.z,0.1),0.0,1.0); m=pow(m,1.3); sw=(rp.x>0.0?uCS[1].xyz:uCS[2].xyz)+uCS[0].xyz*0.35; }
  m*=uCl.w; float tt=uCS[0].w; vec3 d=sw*m*1.6; d.y-=0.35*dot(sw.xz,sw.xz)*m; float f=sin(tt*2.3+rp.y*11.0+rp.x*8.0)+0.6*sin(tt*3.7+rp.y*17.0-rp.z*9.0); d+=nrm*0.0035*m*f; float dn=dot(d,nrm); if(dn<0.0) d-=nrm*dn*0.85; return d; }
void main(){
#ifdef SKIN
  mat4 sm=uJ[aJ.x]*aW.x+uJ[aJ.y]*aW.y+uJ[aJ.z]*aW.z+uJ[aJ.w]*aW.w; vec4 lp=sm*vec4(aPos,1.0); vec3 ln=mat3(sm)*aNrm; {vec3 dp,dn; if(dqs(aPos,aNrm,dp,dn)){lp.xyz=mix(lp.xyz,dp,0.85); ln=normalize(mix(ln,dn,0.85));}} if(uCl.w>0.0){ lp.xyz+=clothOff(aPos,aNrm); } if(uSway.w>0.5){ float hf=aUV.y; float lenK=aVC.b; float hph=fract(aVC.r*255.0*1.618); float lag=pow(hf,1.5)*lenK*(0.85+0.3*hph); vec3 sw=uSway.xyz; lp.xyz+=sw*lag; lp.y-=0.5*dot(sw.xz,sw.xz)/max(lenK*0.25,0.03)*pow(hf,3.0)*lenK; lp.xyz+=0.0015*lenK*pow(hf,2.0)*vec3(sin(uHT*3.1+hph*6.28+hf*4.0),0.3*sin(uHT*2.1+hph*9.0),cos(uHT*2.7+hph*6.28)); for(int ci=0;ci<6;ci++){ vec3 dd=lp.xyz-uHC[ci].xyz; float ll=length(dd); float rr=uHC[ci].w; if(rr>0.0&&ll<rr&&ll>1e-4) lp.xyz=uHC[ci].xyz+dd/ll*rr; } } vC=uTint; vVC=aVC.rgb; vUV=aUV;
#else
  vec4 lp=vec4(aPos,1.0); vec3 ln=aNrm; vC=pow(aCol*uTint,vec3(2.2)); vUV=vec2(0.0); vVC=vec3(1.0);
#endif
  vec4 w=uModel*lp; vW=w.xyz; vN=mat3(uModel)*ln; vL=uLightVP*w; gl_Position=uVP*w; })";
static const char* FS=R"(#version 300 es
precision highp float; precision highp sampler2DShadow;
in vec3 vW; in vec3 vN; in vec3 vC; in vec4 vL; in vec2 vUV; in vec3 vVC; out vec4 o;
uniform vec3 uSun,uCam,uFog; uniform sampler2DShadow uShadow;
#ifdef SKIN
uniform sampler2D uTex; uniform vec4 uBase; uniform float uMask; uniform int uKind; uniform vec4 uSk; uniform vec4 uSk2; uniform vec4 uWR,uWR2,uWL0,uWL1; uniform mat4 uHM;
float h21(vec2 p){ p=fract(p*vec2(123.34,456.21)); p+=dot(p,p+45.32); return fract(p.x*p.y); }
float spots(vec2 p,float sc,float prob,float rad){ vec2 c=floor(p*sc), f=fract(p*sc); float h=h21(c); if(h>prob) return 0.0; vec2 ctr=vec2(h21(c+1.7),h21(c+5.3))*0.6+0.2; return smoothstep(rad,rad*0.25,length(f-ctr)); }
float vn(vec2 p){ vec2 i=floor(p),f=fract(p); f=f*f*(3.0-2.0*f); return mix(mix(h21(i),h21(i+vec2(1,0)),f.x),mix(h21(i+vec2(0,1)),h21(i+vec2(1,1)),f.x),f.y); }
#endif
float shadow(){ vec3 p=vL.xyz/vL.w*0.5+0.5; if(p.z>1.0||p.x<0.0||p.x>1.0||p.y<0.0||p.y>1.0) return 1.0;
  float s=0.0; float t=1.0/2048.0; for(int x=-1;x<=1;x++)for(int y=-1;y<=1;y++) s+=texture(uShadow,vec3(p.xy+vec2(x,y)*t,p.z-0.0012)); return s/9.0; }
vec3 aces(vec3 x){ return clamp((x*(2.51*x+0.03))/(x*(2.43*x+0.59)+0.14),0.0,1.0); }
void main(){ vec3 albedo=vC;
#ifdef SKIN
  vec4 tc=texture(uTex,vUV)*uBase; if(uMask>0.5&&tc.a<(uMask>1.5?0.01:0.5)) discard; if(uKind==13){ o=vec4(tc.rgb*1.15,0.85*tc.a); return; } albedo=pow(tc.rgb,vec3(2.2))*vC; if(uKind==10)albedo*=pow(vVC,vec3(2.2));
#endif
  vec3 N=normalize(vN); if(!gl_FrontFacing) N=-N; vec3 L=normalize(uSun); vec3 V=normalize(uCam-vW);
  float kk1=0.0,kk2=0.0,hairAO=1.0; float sssK=0.0, specK=0.15, specP=48.0, sheen=0.0, envK=0.0, envT=0.0; float dist=length(uCam-vW); float lod=clamp(1.3-dist*0.28,0.0,1.0);
#ifdef SKIN
  if(uKind>0){ vec3 T=normalize(cross(N,vec3(0.0,1.0,0.001))); vec3 B=cross(N,T);
    if(uKind==1){ float a=(vn(vUV*1100.0)-0.5), b=(vn(vUV*1100.0+7.3)-0.5), c=vn(vUV*2600.0)-0.5; N=normalize(N+(T*(a+c*0.6)+B*(b+c*0.6))*0.16*lod);
      albedo*=0.92+0.16*vn(vUV*70.0); albedo=mix(albedo,albedo*vec3(1.10,0.84,0.80),vn(vUV*14.0)*0.45); sssK=1.0; specK=0.10; specP=26.0;
      { float stub=vVC.r, sock=vVC.g, red=vVC.b;
        // eye sockets: cool, slightly purple-brown shading; redness: blood-rich ears / nose / lips / flush
        albedo*=mix(vec3(1.0),vec3(0.60,0.52,0.58),sock*0.85);
        albedo=mix(albedo,albedo*vec3(1.30,0.56,0.50),clamp(red,0.0,1.0)*0.75); sssK+=red*2.2;
        // stubble: fine dark follicles + a soft shadow under the skin
        float fol=smoothstep(0.52,0.78,vn(vUV*vec2(1500.0,1500.0))); float fol2=smoothstep(0.55,0.80,vn(vUV*1900.0+3.7));
        albedo=mix(albedo,albedo*vec3(0.30,0.27,0.26),uSk.z*stub*(0.22+0.55*max(fol,fol2))); specK*=1.0-0.5*stub*uSk.z;
        // skin paint: freckles (warm brown spots on flushed zones), wrinkles (fine lines around the eye sockets), oil (specular)
        { float fz=smoothstep(0.05,0.5,red)*(1.0-stub*0.6); float fk=smoothstep(0.72,0.86,vn(vUV*vec2(420.0,420.0)))*smoothstep(0.3,0.6,vn(vUV*60.0+2.0));
          albedo=mix(albedo,albedo*vec3(0.62,0.42,0.30),uSk.x*fk*(0.35+0.65*fz));
          float wz=smoothstep(0.1,0.6,sock); float wl=abs(sin((vUV.y*900.0+vn(vUV*80.0)*6.0)))*wz; float wr=smoothstep(0.82,1.0,1.0-wl*0.98);
          N=normalize(N+B*(wr-0.5)*uSk.y*0.55*wz*lod); albedo*=1.0-uSk.y*0.18*wz*(1.0-wr);
          specK*=0.5+uSk.w*1.0; specP=mix(specP,specP*1.5,uSk.w); }
        // skin detail: pores (dimples), acne (clustered red bumps), moles (few dark spots)
        { float pr=spots(vUV,300.0,0.55,0.30)*uSk2.z*lod; N=normalize(N-(T*(vn(vUV*900.0)-0.5)+B*(vn(vUV*900.0+4.1)-0.5))*pr*0.5); albedo*=1.0-0.07*pr;
          float cl=smoothstep(0.55,0.75,vn(vUV*11.0+9.0)); float ac=spots(vUV,150.0,0.5,0.34)*cl*uSk2.x; albedo=mix(albedo,albedo*vec3(1.35,0.45,0.40),ac*0.8); N=normalize(N+(T*(vn(vUV*400.0)-0.5)+B*0.6)*ac*0.25*lod); sssK+=ac*0.5;
          float ml=spots(vUV,38.0,0.05*uSk2.y*4.0,0.13)*step(0.01,uSk2.y); albedo=mix(albedo,albedo*vec3(0.30,0.20,0.15),ml*0.9); }
        // expression wrinkles: masks live in the un-animated head frame so folds follow the face; strengths come from the active expression morphs
        if(uWR2.w>0.5&&lod>0.05){ vec3 q=(uHM*vec4(vW,1.0)).xyz; float ax=abs(q.x); float fr=smoothstep(uWL1.w-0.10,uWL1.w-0.035,q.z); float nz=vn(q.xy*55.0); vec2 g=vec2(0.0); float occ=0.0;
          float fz=smoothstep(uWL0.z+0.010,uWL0.z+0.028,q.y)*(1.0-smoothstep(uWL0.z+0.065,uWL0.z+0.09,q.y))*(1.0-smoothstep(0.045,0.08,ax)); float ph=q.y*340.0+nz*2.6+ax*14.0; g.y+=uWR.x*fz*cos(ph)*0.65; occ+=uWR.x*fz*(0.5-0.5*cos(ph));
          float gz=(1.0-smoothstep(0.010,0.026,ax))*smoothstep(uWL0.z-0.018,uWL0.z+0.004,q.y)*(1.0-smoothstep(uWL0.z+0.014,uWL0.z+0.03,q.y)); ph=q.x*560.0+nz*2.0; g.x+=uWR.w*gz*cos(ph)*0.4; occ+=uWR.w*gz*(0.5-0.5*cos(ph));
          vec2 dd=vec2(ax-(uWL0.x+0.034),q.y-uWL0.y); float rr=length(dd); float cz=smoothstep(0.008,0.016,rr)*(1.0-smoothstep(0.05,0.075,rr))*step(-0.004,dd.x); ph=atan(dd.y,dd.x)*10.0+nz*1.4; vec2 tg=vec2(-dd.y,dd.x)/max(rr,0.01); g+=uWR.y*cz*cos(ph)*0.55*tg*vec2(sign(q.x+1e-5),1.0); occ+=uWR.y*cz*(0.5-0.5*cos(ph));
          vec2 A=vec2(0.022,uWL0.w-0.002), Bp=vec2(uWL1.y+0.012,uWL1.x+0.004); vec2 pa=vec2(ax,q.y)-A, ba=Bp-A; float hh=clamp(dot(pa,ba)/dot(ba,ba),0.0,1.0); vec2 dv=pa-ba*hh; float dl=length(dv); float fold=exp(-dl*dl/(0.0065*0.0065))*smoothstep(0.0,0.1,hh)*(1.0-smoothstep(0.85,1.0,hh)); g+=uWR.z*fold*normalize(dv+vec2(1e-5))*vec2(sign(q.x+1e-5),1.0)*1.3; occ+=uWR.z*fold*1.6;
          float bz=smoothstep(uWL0.w+0.012,uWL0.w+0.022,q.y)*(1.0-smoothstep(uWL0.w+0.045,uWL0.w+0.06,q.y))*(1.0-smoothstep(0.012,0.026,ax)); ph=q.y*620.0+nz*2.0; g.y+=uWR2.x*bz*cos(ph)*0.6; occ+=uWR2.x*bz*(0.5-0.5*cos(ph));
          g*=fr*lod; occ*=fr*lod; N=normalize(N+T*g.x+B*g.y); albedo*=1.0-0.16*clamp(occ,0.0,1.0); }
      }
      }
    else if(uKind==2){ float wv=sin(vUV.x*2800.0)*sin(vUV.y*2800.0)*0.5+0.5; float f1=vn(vUV*38.0)*vn(vUV*21.0+7.0); float f2=vn(vUV*38.0+0.7)*vn(vUV*21.0+3.0); N=normalize(N+(T*(f1-0.25)+B*(f2-0.25))*0.9);
      albedo*=0.86+0.14*mix(1.0,wv,lod); albedo*=0.78+0.40*vn(vUV*38.0); specK=0.04; specP=12.0; sheen=0.55; }
    else if(uKind==3){ float st=vn(vec2(vUV.x*900.0,vUV.y*40.0)); albedo*=mix(1.0,0.45+1.1*st,lod); specK=0.22; specP=40.0; sheen=0.15; }
    else if(uKind==4){ specK=1.2; specP=200.0;
      if(dot(albedo,vec3(0.3333))<0.55){   // iris (darker than the sclera on the same sphere UVs): radial fibres, limbal ring, pupil
        vec2 q=vec2((vUV.x-0.25)*6.2832,(vUV.y-0.5)*3.1416); { vec3 vt=V-N*dot(V,N); q-=vec2(dot(vt,T),-dot(vt,B))*0.10*(1.0-smoothstep(0.0,1.2,length(q))); }   /* cornea refraction: the iris sits behind the lens, so it shifts with the view angle */ float r=length(q); float an=atan(q.y,q.x);
        float fib=0.78+0.44*vn(vec2(an*7.0,r*4.0)); float fib2=0.85+0.30*vn(vec2(an*19.0+3.0,r*9.0));
        vec3 inner=albedo*vec3(1.45,1.28,0.75); vec3 ir=mix(inner,albedo*0.78,smoothstep(0.30,0.70,r))*fib*fib2;
        float limb=smoothstep(0.62,0.95,r); ir*=1.0-0.80*limb; float pup=smoothstep(0.20,0.27,r); albedo=ir*pup+vec3(0.004)*(1.0-pup); specK=1.6; specP=140.0; } else { albedo*=vec3(1.05,1.0,0.92); envK=0.0; sssK=0.6; } }
    else if(uKind==5){ specK=1.6; specP=140.0; envK=0.05; envT=0.0; albedo*=0.975+0.025*vn(vUV*300.0); }
    else if(uKind==15){ specK=1.6; specP=140.0; envK=0.05; envT=0.0; albedo*=0.975+0.025*vn(vUV*300.0);
      vec2 q=vec2((vUV.x-0.25)*6.2832,(vUV.y-0.5)*3.1416); { vec3 vt=V-N*dot(V,N); q-=vec2(dot(vt,T),-dot(vt,B))*0.10*(1.0-smoothstep(0.0,1.2,length(q))); }   /* cornea refraction: the iris sits behind the lens, so it shifts with the view angle */ float r=length(q); float an=atan(q.y,q.x);
      float fib=0.78+0.44*vn(vec2(an*7.0,r*4.0)); float fib2=0.85+0.30*vn(vec2(an*19.0+3.0,r*9.0));
      vec3 inner=albedo*vec3(1.45,1.28,0.75); vec3 ir=mix(inner,albedo*0.78,smoothstep(0.36,0.80,r))*fib*fib2;
      float limb=smoothstep(0.72,1.02,r); ir*=1.0-0.80*limb; float pup=smoothstep(0.26,0.33,r); albedo=ir*pup+vec3(0.004)*(1.0-pup); }
    else if(uKind==6){ albedo*=0.05; specK=2.2; specP=260.0; envK=0.07; envT=0.0; }
    else if(uKind==7){ specK=1.4; specP=90.0; envK=0.80; envT=1.0; }
    else if(uKind==8){ float fr=vn(vec2(vUV.x*700.0,vUV.y*700.0)); float fr2=vn(vUV*90.0); albedo*=0.80+0.28*fr+0.12*fr2; N=normalize(N+(T*(fr-0.5)+B*(vn(vUV*700.0+9.0)-0.5))*0.22*lod); specK=0.22; specP=22.0; sheen=0.9; }
    else if(uKind==11){ float pr=vn(vUV*520.0); albedo*=0.80+0.35*pr; N=normalize(N+(T*(pr-0.5)+B*(vn(vUV*520.0+5.0)-0.5))*0.25*lod); float row=abs(fract(vUV.y*11.0)-0.5); float stl=smoothstep(0.035,0.0,abs(row-0.455))*step(0.5,fract(vUV.x*70.0)); float seam=smoothstep(0.02,0.0,abs(row-0.5)); albedo=mix(albedo,vec3(0.72,0.66,0.55),stl*0.85); albedo*=1.0-0.45*seam; specK=0.38; specP=16.0; sheen=0.5; }
    else if(uKind==10){ specK=0.10; specP=26.0; sssK=0.35; }
    else if(uKind==9){ albedo*=0.7+0.5*vn(vUV*220.0); specK=0.05; specP=10.0; }
    else if(uKind==16||uKind==17){ vec3 px=dFdx(vW),py=dFdy(vW); vec2 ua=dFdx(vUV),ub=dFdy(vUV); float det=ua.x*ub.y-ua.y*ub.x; vec3 Tt=vec3(0.0,-1.0,0.0); if(abs(det)>1e-12) Tt=normalize((py*ua.x-px*ub.x)/det);
      vec3 Hh=normalize(normalize(uSun)+normalize(uCam-vW)); vec3 T1=normalize(Tt+N*0.10), T2=normalize(Tt-N*0.18);
      float s1=sqrt(max(1.0-pow(dot(T1,Hh),2.0),0.0)), s2=sqrt(max(1.0-pow(dot(T2,Hh),2.0),0.0));
      float sp=0.55+0.9*vn(vUV*vec2(260.0,22.0)); kk1=pow(s1,110.0)*sp*(0.75+0.5*vn(vUV*vec2(900.0,60.0))); kk2=pow(s2,38.0)*(0.6+0.8*vn(vUV*vec2(90.0,10.0)));
      N=normalize(N+normalize(cross(Tt,N))*(vUV.x-0.5)*1.1); specK=0.0; sheen=0.0; albedo*=0.88+0.24*vn(vUV*vec2(40.0,6.0)); if(uSk.w>=0.0){ float md=uSk.w>=2.0?1.0:0.0; float mxv=uSk.w-2.0*md; float tt=vVC.g; float k=md>0.5?1.0-smoothstep(mxv-0.35,mxv+0.15,tt):smoothstep(1.0-mxv-0.35,1.0-mxv+0.15,tt); float varK=clamp(dot(albedo,vec3(0.30,0.59,0.11))/max(dot(uBase.rgb,vec3(0.30,0.59,0.11)),0.03),0.4,1.6); albedo=mix(albedo,uSk.rgb*varK,k); } { float mx=max(albedo.r,max(albedo.g,albedo.b)),mn=min(albedo.r,min(albedo.g,albedo.b)); float lumH=dot(albedo,vec3(0.30,0.59,0.11)); float warm=max(clamp((mx-mn)*3.0,0.0,1.0),clamp(1.0-lumH*2.5,0.0,1.0)); albedo=pow(albedo,vec3(0.78))*mix(vec3(1.0),vec3(1.25,1.05,0.85),warm)*vVC.r; albedo=min(albedo,vec3(0.74)); albedo*=0.84+0.22*smoothstep(0.0,0.9,vVC.g); } hairAO=vVC.r; }
    else if(uKind==14||uKind==15){ float hgt=dot(tc.rgb,vec3(0.30,0.59,0.11)); vec3 dpx=dFdx(vW),dpy=dFdy(vW); vec2 dh=vec2(dFdx(hgt),dFdy(hgt))*(uKind==15?1.2:0.7); vec3 R1=cross(dpy,N),R2=cross(N,dpx); float det=dot(dpx,R1); if(abs(det)>1e-12){ vec3 gr=sign(det)*(dh.x*R1+dh.y*R2); N=normalize(abs(det)*N-gr); }
      if(uKind==14){ specK=0.42; specP=64.0; sheen=0.08; } else { specK=0.05; specP=10.0; sheen=0.65; albedo*=0.92+0.16*vn(vUV*60.0); } }
  }
#endif
  float ndl=max(dot(N,L),0.0); float sh=shadow();
  vec3 amb=mix(vec3(0.30,0.25,0.19),vec3(0.36,0.47,0.66),N.y*0.5+0.5);
  float ao=1.0; 
  vec3 H=normalize(L+V); float spec=pow(max(dot(N,H),0.0),specP)*specK*ndl*sh;
#ifdef SKIN
  if(uKind==1)spec+=pow(max(dot(N,H),0.0),95.0)*0.055*ndl*sh;
#endif
 
  float fres=pow(1.0-max(dot(N,V),0.0),3.0);
  float rim=fres*0.10; vec3 col=albedo*(amb*ao+vec3(1.45,1.22,0.96)*ndl*sh)+spec+vec3(0.55,0.68,0.9)*rim*(N.y*0.5+0.5);
  float wrapT=clamp((dot(N,L)+0.5)/1.5,0.0,1.0); col+=albedo*vec3(0.95,0.28,0.16)*sssK*max(wrapT-ndl,0.0)*0.9*sh+albedo*vec3(0.9,0.3,0.2)*sssK*fres*0.12;
  col+=vec3(0.5,0.55,0.6)*sheen*fres*0.5; col+=(mix(vec3(1.0,0.95,0.88),albedo*2.2,0.35)*kk1*0.85+albedo*2.6*kk2*0.60)*sh*hairAO*smoothstep(-0.05,0.45,dot(N,L));
#ifdef SKIN
  if(uKind>=16){ float lumS=dot(albedo,vec3(0.30,0.59,0.11)); vec3 trCol=mix(vec3(1.0,0.60,0.32),vec3(1.0,0.92,0.82),smoothstep(0.25,0.6,lumS)); float tr=pow(max(dot(-L,V),0.0),3.0); col+=albedo*trCol*tr*0.55*hairAO*(0.35+0.65*sh); col+=albedo*0.10*hairAO*(0.5+0.5*smoothstep(-0.4,0.6,dot(N,L))); }
#endif
#ifdef SKIN
  if(uKind==5){ vec2 cell=floor(vUV*420.0); float hh=h21(cell); vec3 fn=normalize(N+(vec3(h21(cell+3.1),h21(cell+7.7),h21(cell+11.3))-0.5)*1.1); col+=albedo*2.2*pow(max(dot(fn,H),0.0),36.0)*step(0.5,hh)*sh*0.14; col+=vec3(1.0)*pow(max(dot(N,H),0.0),420.0)*1.4*sh; }
  if(uKind==12)col=albedo*1.8;
  if(envK>0.0){ vec3 R=reflect(-V,N); vec3 sky=mix(vec3(0.62,0.72,0.86),vec3(0.20,0.38,0.72),clamp(R.y*1.4,0.0,1.0)); vec3 gnd=mix(vec3(0.30,0.28,0.24),vec3(0.10,0.10,0.09),clamp(-R.y*2.0,0.0,1.0));
    vec3 env=R.y>0.0?sky:gnd; if(uKind==6)env*=0.45; env+=vec3(1.6,1.4,1.1)*pow(max(dot(R,L),0.0),60.0)*sh; float fr=envK+(1.0-envK)*pow(1.0-max(dot(N,V),0.0),5.0); vec3 tintC=mix(vec3(1.0),albedo*1.6,envT);
    col=mix(col,env*tintC,clamp(fr,0.0,1.0)); }
#endif
  float d=length(uCam-vW); float fog=1.0-exp(-d*0.0030); col=mix(col,uFog,clamp(fog,0.0,1.0));
  col=aces(col*1.0); col=mix(vec3(dot(col,vec3(0.299,0.587,0.114))),col,1.08); float ga=1.0;
#ifdef SKIN
  if(uKind==6)ga=clamp(0.10+0.8*pow(1.0-max(dot(N,V),0.0),3.0),0.0,0.7);
  if(uKind>=16)ga=tc.a;
#endif
  o=vec4(pow(col,vec3(1.0/2.2)),ga); })";
static const char* SVS=R"(#version 300 es
layout(location=0) in vec3 aPos;
#ifdef SKIN
layout(location=2) in vec2 aUV; layout(location=3) in uvec4 aJ; layout(location=4) in vec4 aW; uniform mat4 uJ[128]; layout(location=5) in vec4 aVC; out vec2 vUV;
#endif
uniform mat4 uModel,uLightVP; uniform vec4 uSway; uniform vec4 uHC[6]; uniform float uHT; uniform vec4 uCl; uniform vec4 uCS[3];
#ifdef SKIN
vec4 qm(vec4 a,vec4 b){return vec4(a.w*b.xyz+b.w*a.xyz+cross(a.xyz,b.xyz),a.w*b.w-dot(a.xyz,b.xyz));}
vec4 m2q(mat4 M){float tr=M[0][0]+M[1][1]+M[2][2];vec4 q;
 if(tr>0.0){float s=sqrt(tr+1.0)*2.0;q=vec4((M[1][2]-M[2][1])/s,(M[2][0]-M[0][2])/s,(M[0][1]-M[1][0])/s,0.25*s);}
 else if(M[0][0]>M[1][1]&&M[0][0]>M[2][2]){float s=sqrt(1.0+M[0][0]-M[1][1]-M[2][2])*2.0;q=vec4(0.25*s,(M[1][0]+M[0][1])/s,(M[2][0]+M[0][2])/s,(M[1][2]-M[2][1])/s);}
 else if(M[1][1]>M[2][2]){float s=sqrt(1.0+M[1][1]-M[0][0]-M[2][2])*2.0;q=vec4((M[1][0]+M[0][1])/s,0.25*s,(M[2][1]+M[1][2])/s,(M[2][0]-M[0][2])/s);}
 else{float s=sqrt(1.0+M[2][2]-M[0][0]-M[1][1])*2.0;q=vec4((M[2][0]+M[0][2])/s,(M[2][1]+M[1][2])/s,0.25*s,(M[0][1]-M[1][0])/s);}
 return q;}
// dual-quaternion skinning (no candy-wrapper twisting); falls back to linear blend when a joint has scale
bool dqs(vec3 p,vec3 n,out vec3 op,out vec3 on){
 uint J[4]=uint[4](aJ.x,aJ.y,aJ.z,aJ.w);float Wt[4]=float[4](aW.x,aW.y,aW.z,aW.w);vec4 R=vec4(0.0),D=vec4(0.0),r0=vec4(0.0);
 for(int i=0;i<4;i++){if(Wt[i]<=0.0)continue;mat4 M=uJ[J[i]];if(abs(length(M[0].xyz)-1.0)>0.04||abs(length(M[1].xyz)-1.0)>0.04)return false;
  vec4 q=normalize(m2q(M));vec4 d=0.5*qm(vec4(M[3].xyz,0.0),q);if(i==0||dot(q,r0)>=0.0){if(r0==vec4(0.0))r0=q;}else{q=-q;d=-d;}
  R+=Wt[i]*q;D+=Wt[i]*d;}
 float l=length(R);if(l<1e-5)return false;R/=l;D/=l;vec3 t=2.0*(D.w*(-R.xyz)+R.w*D.xyz+cross(D.xyz,-R.xyz));
 op=p+2.0*cross(R.xyz,cross(R.xyz,p)+R.w*p)+t;on=n+2.0*cross(R.xyz,cross(R.xyz,n)+R.w*n);return true;}
#endif
vec3 clothOff(vec3 rp,vec3 nrm){ float m; vec3 sw; if(uCl.x<1.5){ m=clamp((uCl.y+0.12-rp.y)/0.24,0.0,1.0); m=max(m,clamp((abs(rp.x)-uCl.z)/0.22,0.0,1.0)*0.55); sw=uCS[0].xyz; } else { m=clamp((uCl.y-rp.y)/max(uCl.y-uCl.z,0.1),0.0,1.0); m=pow(m,1.3); sw=(rp.x>0.0?uCS[1].xyz:uCS[2].xyz)+uCS[0].xyz*0.35; }
  m*=uCl.w; float tt=uCS[0].w; vec3 d=sw*m*1.6; d.y-=0.35*dot(sw.xz,sw.xz)*m; float f=sin(tt*2.3+rp.y*11.0+rp.x*8.0)+0.6*sin(tt*3.7+rp.y*17.0-rp.z*9.0); d+=nrm*0.0035*m*f; float dn=dot(d,nrm); if(dn<0.0) d-=nrm*dn*0.85; return d; }
void main(){
#ifdef SKIN
  mat4 sm=uJ[aJ.x]*aW.x+uJ[aJ.y]*aW.y+uJ[aJ.z]*aW.z+uJ[aJ.w]*aW.w; vUV=aUV; vec4 sp=sm*vec4(aPos,1.0); {vec3 dp,dn; if(dqs(aPos,vec3(0.0,1.0,0.0),dp,dn))sp.xyz=mix(sp.xyz,dp,0.85);} if(uCl.w>0.0){ sp.xyz+=clothOff(aPos,vec3(0.0,0.0,0.0)); } if(uSway.w>0.5){ float hf=aUV.y; float lenK=aVC.b; float hph=fract(aVC.r*255.0*1.618); float lag=pow(hf,1.5)*lenK*(0.85+0.3*hph); vec3 sw=uSway.xyz; sp.xyz+=sw*lag; sp.y-=0.5*dot(sw.xz,sw.xz)/max(lenK*0.25,0.03)*pow(hf,3.0)*lenK; sp.xyz+=0.0015*lenK*pow(hf,2.0)*vec3(sin(uHT*3.1+hph*6.28+hf*4.0),0.3*sin(uHT*2.1+hph*9.0),cos(uHT*2.7+hph*6.28)); for(int ci=0;ci<6;ci++){ vec3 dd=sp.xyz-uHC[ci].xyz; float ll=length(dd); float rr=uHC[ci].w; if(rr>0.0&&ll<rr&&ll>1e-4) sp.xyz=uHC[ci].xyz+dd/ll*rr; } } gl_Position=uLightVP*uModel*sp;
#else
  gl_Position=uLightVP*uModel*vec4(aPos,1.0);
#endif
} )";
static const char* SFS=R"(#version 300 es
precision mediump float;
#ifdef SKIN
in vec2 vUV; uniform sampler2D uTex; uniform float uMask;
#endif
void main(){
#ifdef SKIN
  if(uMask>0.5&&texture(uTex,vUV).a<0.5) discard;
#endif
} )";
static std::string withSkin(const char* src){std::string s=src;size_t p=s.find('\n');return s.substr(0,p+1)+"#define SKIN 1\n"+s.substr(p+1);}
static const char* SKVS=R"(#version 300 es
out vec2 vN; void main(){ vec2 p=vec2((gl_VertexID<<1)&2,gl_VertexID&2); vN=p*2.0-1.0; gl_Position=vec4(vN,0.9999,1.0);} )";
static const char* SKFS=R"(#version 300 es
precision highp float; in vec2 vN; out vec4 o; uniform vec3 uF,uS,uU,uSun; uniform vec2 uT; uniform float uStudio;
void main(){ vec3 r=normalize(uF+uS*(vN.x*uT.x)+uU*(vN.y*uT.y)); float h=r.y;
  vec3 hor=vec3(0.74,0.78,0.84),mid=vec3(0.40,0.54,0.74),top=vec3(0.14,0.27,0.54);
  vec3 c=mix(hor,mid,smoothstep(0.0,0.22,h)); c=mix(c,top,smoothstep(0.18,0.85,h));
  float sd=max(dot(r,normalize(uSun)),0.0); c+=vec3(1.0,0.80,0.52)*(pow(sd,6.0)*0.16+pow(sd,60.0)*0.35+pow(sd,900.0)*2.0);
  c=mix(c,hor*0.85,smoothstep(0.0,-0.12,h));
  if(uStudio>0.5){ vec3 s0=vec3(0.020,0.022,0.028), s1=vec3(0.075,0.085,0.105); c=mix(s1,s0,smoothstep(-0.25,0.7,h)); c+=vec3(0.03,0.04,0.06)*pow(max(0.0,1.0-abs(h)*3.0),2.0); }
  o=vec4(pow(c,vec3(1.0/2.2)),1.0);} )";

bool Renderer::init(int w,int h){
  prog_=link(VS,FS);shProg_=link(SVS,SFS);{std::string a=withSkin(VS),b=withSkin(FS),c=withSkin(SVS),d=withSkin(SFS);skinProg_=link(a.c_str(),b.c_str());skinShProg_=link(c.c_str(),d.c_str());}skyProg_=link(SKVS,SKFS);glGenVertexArrays(1,&skyVao_);
  glGenTextures(1,&shTex_);glBindTexture(GL_TEXTURE_2D,shTex_);glTexStorage2D(GL_TEXTURE_2D,1,GL_DEPTH_COMPONENT24,shSize_,shSize_);
  glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_COMPARE_MODE,GL_COMPARE_REF_TO_TEXTURE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_COMPARE_FUNC,GL_LEQUAL);
  glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
  glGenFramebuffers(1,&shFbo_);glBindFramebuffer(GL_FRAMEBUFFER,shFbo_);glFramebufferTexture2D(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_TEXTURE_2D,shTex_,0);
  GLenum none=GL_NONE;glDrawBuffers(1,&none);glReadBuffer(GL_NONE);
  glGenFramebuffers(1,&fbo_);glGenRenderbuffers(1,&colorRb_);glGenRenderbuffers(1,&depthRb_);resize(w,h);
  shadersOk=!g_bad;glError=glGetError();return shadersOk&&glError==GL_NO_ERROR;}
bool Renderer::createTarget(Target& t,int w,int h,int samples){t.w=w;t.h=h;t.samples=samples;glGenTextures(1,&t.tex);glBindTexture(GL_TEXTURE_2D,t.tex);glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,w,h,0,GL_RGBA,GL_UNSIGNED_BYTE,nullptr);
  glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
  glGenRenderbuffers(1,&t.depth);glBindRenderbuffer(GL_RENDERBUFFER,t.depth);glRenderbufferStorage(GL_RENDERBUFFER,GL_DEPTH_COMPONENT24,w,h);
  glGenFramebuffers(1,&t.fbo);glBindFramebuffer(GL_FRAMEBUFFER,t.fbo);glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,t.tex,0);glFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_RENDERBUFFER,t.depth);
  bool ok=glCheckFramebufferStatus(GL_FRAMEBUFFER)==GL_FRAMEBUFFER_COMPLETE;
  if(ok&&samples>1){GLint mx=4;glGetIntegerv(GL_MAX_SAMPLES,&mx);int sm=std::min(samples,(int)mx);
    glGenRenderbuffers(1,&t.msCol);glBindRenderbuffer(GL_RENDERBUFFER,t.msCol);glRenderbufferStorageMultisample(GL_RENDERBUFFER,sm,GL_RGBA8,w,h);
    glGenRenderbuffers(1,&t.msDep);glBindRenderbuffer(GL_RENDERBUFFER,t.msDep);glRenderbufferStorageMultisample(GL_RENDERBUFFER,sm,GL_DEPTH_COMPONENT24,w,h);
    glGenFramebuffers(1,&t.msFbo);glBindFramebuffer(GL_FRAMEBUFFER,t.msFbo);glFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_RENDERBUFFER,t.msCol);glFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_RENDERBUFFER,t.msDep);
    if(glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE){glDeleteFramebuffers(1,&t.msFbo);t.msFbo=0;}}
  glBindFramebuffer(GL_FRAMEBUFFER,useExt_?ext_:fbo_);return ok;}
void Renderer::pushTarget(const Target& t){curMs_=t.msFbo;curFbo_=t.fbo;curMsOn_=t.msFbo!=0;sExt_=ext_;sUse_=useExt_;sW_=w_;sH_=h_;ext_=t.msFbo?t.msFbo:t.fbo;useExt_=true;w_=t.w;h_=t.h;}
void Renderer::popTarget(){if(curMs_){glBindFramebuffer(GL_READ_FRAMEBUFFER,curMs_);glBindFramebuffer(GL_DRAW_FRAMEBUFFER,curFbo_);glBlitFramebuffer(0,0,w_,h_,0,0,w_,h_,GL_COLOR_BUFFER_BIT,GL_NEAREST);glBindFramebuffer(GL_FRAMEBUFFER,0);curMs_=0;curMsOn_=false;}ext_=sExt_;useExt_=sUse_;w_=sW_;h_=sH_;}
void Renderer::resize(int w,int h){w_=w;h_=h;glBindRenderbuffer(GL_RENDERBUFFER,colorRb_);glRenderbufferStorage(GL_RENDERBUFFER,GL_RGBA8,w,h);
  glBindRenderbuffer(GL_RENDERBUFFER,depthRb_);glRenderbufferStorage(GL_RENDERBUFFER,GL_DEPTH_COMPONENT24,w,h);
  glBindFramebuffer(GL_FRAMEBUFFER,fbo_);glFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_RENDERBUFFER,colorRb_);
  glFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_RENDERBUFFER,depthRb_);}
int Renderer::upload(const MeshData& m){GpuMesh g;g.count=m.i.size();glGenVertexArrays(1,&g.vao);glBindVertexArray(g.vao);
  glGenBuffers(1,&g.vbo);glBindBuffer(GL_ARRAY_BUFFER,g.vbo);glBufferData(GL_ARRAY_BUFFER,m.v.size()*sizeof(Vertex),m.v.data(),GL_STATIC_DRAW);
  glGenBuffers(1,&g.ibo);glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,g.ibo);glBufferData(GL_ELEMENT_ARRAY_BUFFER,m.i.size()*4,m.i.data(),GL_STATIC_DRAW);
  for(int a=0;a<3;a++){glEnableVertexAttribArray(a);glVertexAttribPointer(a,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),(void*)(a*12));}
  meshes_.push_back(g);return meshes_.size()-1;}
void Renderer::updateSkin(int id,const std::vector<SkinVertex>& v){if(id<0||id>=(int)skinMeshes_.size())return;glBindBuffer(GL_ARRAY_BUFFER,skinMeshes_[id].vbo);glBufferSubData(GL_ARRAY_BUFFER,0,v.size()*sizeof(SkinVertex),v.data());}
int Renderer::uploadSkin(const std::vector<SkinVertex>& v,const std::vector<uint32_t>& ix){GpuMesh g;g.count=(int)ix.size();glGenVertexArrays(1,&g.vao);glBindVertexArray(g.vao);
  glGenBuffers(1,&g.vbo);glBindBuffer(GL_ARRAY_BUFFER,g.vbo);glBufferData(GL_ARRAY_BUFFER,v.size()*sizeof(SkinVertex),v.data(),GL_STATIC_DRAW);
  glGenBuffers(1,&g.ibo);glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,g.ibo);glBufferData(GL_ELEMENT_ARRAY_BUFFER,ix.size()*4,ix.data(),GL_STATIC_DRAW);
  const int S=sizeof(SkinVertex);glEnableVertexAttribArray(0);glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,S,(void*)0);glEnableVertexAttribArray(1);glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,S,(void*)12);
  glEnableVertexAttribArray(2);glVertexAttribPointer(2,2,GL_FLOAT,GL_FALSE,S,(void*)24);glEnableVertexAttribArray(3);glVertexAttribIPointer(3,4,GL_UNSIGNED_BYTE,S,(void*)32);
  glEnableVertexAttribArray(4);glVertexAttribPointer(4,4,GL_FLOAT,GL_FALSE,S,(void*)36);glEnableVertexAttribArray(5);glVertexAttribPointer(5,4,GL_UNSIGNED_BYTE,GL_TRUE,S,(void*)52);skinMeshes_.push_back(g);return (int)skinMeshes_.size()-1;}
unsigned Renderer::createTexture(const unsigned char* px,int w,int h){unsigned t=0;glGenTextures(1,&t);glBindTexture(GL_TEXTURE_2D,t);glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,w,h,0,GL_RGBA,GL_UNSIGNED_BYTE,px);
  glGenerateMipmap(GL_TEXTURE_2D);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_REPEAT);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_REPEAT);return t;}
void Renderer::setCamera(Vec3 pos,Vec3 target,float fovy){camPos_=pos;camTarget_=target;fov_=fovy;view_=Mat4::lookAt(pos,target,{0,1,0});proj_=Mat4::perspective(fovy,(float)w_/h_,0.3f,500.0f);}
bool Renderer::project(Vec3 p,float& sx,float& sy) const{Mat4 vp=proj_*view_;float x=vp.m[0]*p.x+vp.m[4]*p.y+vp.m[8]*p.z+vp.m[12],y=vp.m[1]*p.x+vp.m[5]*p.y+vp.m[9]*p.z+vp.m[13],w=vp.m[3]*p.x+vp.m[7]*p.y+vp.m[11]*p.z+vp.m[15];
  if(w<=0.01f)return false;sx=(x/w*0.5f+0.5f)*w_;sy=(1-(y/w*0.5f+0.5f))*h_;return true;}
void Renderer::ray(float px,float py,Vec3& o,Vec3& d) const{float nx=px/w_*2-1,ny=1-py/h_*2;float th=std::tan(fov_/2);Vec3 f=norm(camTarget_-camPos_),s=norm(cross(f,{0,1,0})),u=cross(s,f);
  o=camPos_;d=norm(s*(nx*th*((float)w_/h_))+u*(ny*th)+f);}
void Renderer::setSun(Vec3 dir,Vec3 focus,float r){sunDir_=norm(dir);Vec3 eye=focus+sunDir_*(r*2.0f);
  // texel-snap the focus so shadows don't shimmer when the camera moves
  float tex=2*r/shSize_;(void)tex;lightVP_=Mat4::ortho(-r,r,-r,r,0.1f,r*4.0f)*Mat4::lookAt(eye,focus,{0,1,0});}
void Renderer::render(const std::vector<DrawItem>& items,const std::vector<SkinDraw>& skin){
  stats={};
  // 1) shadow pass
  glBindFramebuffer(GL_FRAMEBUFFER,shFbo_);glViewport(0,0,shSize_,shSize_);glClear(GL_DEPTH_BUFFER_BIT);glEnable(GL_DEPTH_TEST);glDepthMask(GL_TRUE);
  glEnable(GL_POLYGON_OFFSET_FILL);glPolygonOffset(2.0f,4.0f);glDisable(GL_CULL_FACE);glUseProgram(shProg_);
  glUniformMatrix4fv(glGetUniformLocation(shProg_,"uLightVP"),1,GL_FALSE,lightVP_.m);
  int uM=glGetUniformLocation(shProg_,"uModel");
  for(auto&it:items){if(!it.castShadow)continue;auto&g=meshes_[it.mesh];glBindVertexArray(g.vao);glUniformMatrix4fv(uM,1,GL_FALSE,it.model.m);glDrawElements(GL_TRIANGLES,g.count,GL_UNSIGNED_INT,0);}
  if(!skin.empty()){glUseProgram(skinShProg_);glUniformMatrix4fv(glGetUniformLocation(skinShProg_,"uLightVP"),1,GL_FALSE,lightVP_.m);int sM=glGetUniformLocation(skinShProg_,"uModel"),sJ=glGetUniformLocation(skinShProg_,"uJ"),sMk=glGetUniformLocation(skinShProg_,"uMask"),sSw=glGetUniformLocation(skinShProg_,"uSway"),sHC=glGetUniformLocation(skinShProg_,"uHC"),sHT=glGetUniformLocation(skinShProg_,"uHT"),sCl=glGetUniformLocation(skinShProg_,"uCl"),sCS=glGetUniformLocation(skinShProg_,"uCS");
    glActiveTexture(GL_TEXTURE1);glUniform1i(glGetUniformLocation(skinShProg_,"uTex"),1);
    for(auto&s:skin){if(s.kind==6||s.kind==13||s.noShadow)continue;auto&g=skinMeshes_[s.mesh];glBindVertexArray(g.vao);glUniformMatrix4fv(sM,1,GL_FALSE,s.model.m);glUniformMatrix4fv(sJ,s.nj,GL_FALSE,s.joints);glUniform1f(sMk,s.mask?1.f:0.f);glUniform4f(sSw,s.sway[0],s.sway[1],s.sway[2],s.kind==16?1.f:0.f);glUniform4fv(sHC,6,&s.hc[0][0]);glUniform1f(sHT,s.hairT);glUniform4fv(sCl,1,s.cl);glUniform4fv(sCS,3,&s.cs[0][0]);glBindTexture(GL_TEXTURE_2D,s.tex);{int cnt=g.count;if(s.frac<1.f)cnt=((int)(g.count*s.frac)/6)*6;if(cnt>0)glDrawElements(GL_TRIANGLES,cnt,GL_UNSIGNED_INT,0);}}
    glActiveTexture(GL_TEXTURE0);}
  glDisable(GL_POLYGON_OFFSET_FILL);
  // 2) main pass
  glBindFramebuffer(GL_FRAMEBUFFER,useExt_?ext_:fbo_);glViewport(0,0,w_,h_);glClearColor(0.6f,0.75f,0.9f,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
  glDisable(GL_DEPTH_TEST);glUseProgram(skyProg_);{Vec3 f=norm(camTarget_-camPos_),sx=norm(cross(f,{0,1,0})),su=cross(sx,f);float th=std::tan(fov_/2);
    glUniform3f(glGetUniformLocation(skyProg_,"uF"),f.x,f.y,f.z);glUniform3f(glGetUniformLocation(skyProg_,"uS"),sx.x,sx.y,sx.z);glUniform3f(glGetUniformLocation(skyProg_,"uU"),su.x,su.y,su.z);
    glUniform2f(glGetUniformLocation(skyProg_,"uT"),th*((float)w_/h_),th);glUniform3f(glGetUniformLocation(skyProg_,"uSun"),sunDir_.x,sunDir_.y,sunDir_.z);glUniform1f(glGetUniformLocation(skyProg_,"uStudio"),studio_?1.f:0.f);}glBindVertexArray(skyVao_);glDrawArrays(GL_TRIANGLES,0,3);glEnable(GL_DEPTH_TEST);
  glUseProgram(prog_);Mat4 vp=proj_*view_;
  glUniformMatrix4fv(glGetUniformLocation(prog_,"uVP"),1,GL_FALSE,vp.m);glUniformMatrix4fv(glGetUniformLocation(prog_,"uLightVP"),1,GL_FALSE,lightVP_.m);
  glUniform3f(glGetUniformLocation(prog_,"uFog"),studio_?0.035f:0.74f,studio_?0.040f:0.78f,studio_?0.050f:0.84f);glUniform3f(glGetUniformLocation(prog_,"uSun"),sunDir_.x,sunDir_.y,sunDir_.z);glUniform3f(glGetUniformLocation(prog_,"uCam"),camPos_.x,camPos_.y,camPos_.z);
  glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,shTex_);glUniform1i(glGetUniformLocation(prog_,"uShadow"),0);
  int uMM=glGetUniformLocation(prog_,"uModel"),uT=glGetUniformLocation(prog_,"uTint");
  for(auto&it:items){auto&g=meshes_[it.mesh];glBindVertexArray(g.vao);glUniformMatrix4fv(uMM,1,GL_FALSE,it.model.m);glUniform3f(uT,it.tint.x,it.tint.y,it.tint.z);
    glDrawElements(GL_TRIANGLES,g.count,GL_UNSIGNED_INT,0);stats.draws++;stats.tris+=g.count/3;}
  if(!skin.empty()){glUseProgram(skinProg_);glUniformMatrix4fv(glGetUniformLocation(skinProg_,"uVP"),1,GL_FALSE,vp.m);glUniformMatrix4fv(glGetUniformLocation(skinProg_,"uLightVP"),1,GL_FALSE,lightVP_.m);
    glUniform3f(glGetUniformLocation(skinProg_,"uFog"),studio_?0.035f:0.74f,studio_?0.040f:0.78f,studio_?0.050f:0.84f);glUniform3f(glGetUniformLocation(skinProg_,"uSun"),sunDir_.x,sunDir_.y,sunDir_.z);glUniform3f(glGetUniformLocation(skinProg_,"uCam"),camPos_.x,camPos_.y,camPos_.z);
    glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,shTex_);glUniform1i(glGetUniformLocation(skinProg_,"uShadow"),0);glUniform1i(glGetUniformLocation(skinProg_,"uTex"),1);
    int kM=glGetUniformLocation(skinProg_,"uModel"),kJ=glGetUniformLocation(skinProg_,"uJ"),kT=glGetUniformLocation(skinProg_,"uTint"),kB=glGetUniformLocation(skinProg_,"uBase"),kMk=glGetUniformLocation(skinProg_,"uMask"),kK=glGetUniformLocation(skinProg_,"uKind"),kSw=glGetUniformLocation(skinProg_,"uSway"),kHC=glGetUniformLocation(skinProg_,"uHC"),kHT=glGetUniformLocation(skinProg_,"uHT"),kSk=glGetUniformLocation(skinProg_,"uSk"),kSk2=glGetUniformLocation(skinProg_,"uSk2"),kWR=glGetUniformLocation(skinProg_,"uWR"),kWR2=glGetUniformLocation(skinProg_,"uWR2"),kWL0=glGetUniformLocation(skinProg_,"uWL0"),kWL1=glGetUniformLocation(skinProg_,"uWL1"),kHM=glGetUniformLocation(skinProg_,"uHM"),kCl=glGetUniformLocation(skinProg_,"uCl"),kCS=glGetUniformLocation(skinProg_,"uCS");
    for(int pass=0;pass<2;pass++){if(pass==1){glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);glDepthMask(GL_FALSE);}
    for(auto&s:skin){if((s.kind==6||s.kind==13)!=(pass==1))continue;auto&g=skinMeshes_[s.mesh];glBindVertexArray(g.vao);glUniformMatrix4fv(kM,1,GL_FALSE,s.model.m);glUniformMatrix4fv(kJ,s.nj,GL_FALSE,s.joints);glUniform3f(kT,s.tint.x,s.tint.y,s.tint.z);glUniform4fv(kB,1,s.col);bool a2c=s.mask&&curMsOn_&&s.kind>=16;glUniform1f(kMk,s.mask?(a2c?2.f:1.f):0.f);glUniform1i(kK,s.kind);glUniform4fv(kSk,1,s.skp);glUniform4fv(kSk2,1,s.skp2);glUniform4fv(kWR,1,s.wr);glUniform4fv(kWR2,1,s.wr2);glUniform4fv(kWL0,1,s.wl0);glUniform4fv(kWL1,1,s.wl1);glUniformMatrix4fv(kHM,1,GL_FALSE,s.hm);glUniform4f(kSw,s.sway[0],s.sway[1],s.sway[2],s.kind==16?1.f:0.f);glUniform4fv(kHC,6,&s.hc[0][0]);glUniform1f(kHT,s.hairT);glUniform4fv(kCl,1,s.cl);glUniform4fv(kCS,3,&s.cs[0][0]);
      glActiveTexture(GL_TEXTURE1);glBindTexture(GL_TEXTURE_2D,s.tex);if(a2c)glEnable(GL_SAMPLE_ALPHA_TO_COVERAGE);{int cnt=g.count;if(s.frac<1.f)cnt=((int)(g.count*s.frac)/6)*6;if(cnt>0)glDrawElements(GL_TRIANGLES,cnt,GL_UNSIGNED_INT,0);}if(a2c)glDisable(GL_SAMPLE_ALPHA_TO_COVERAGE);stats.draws++;stats.tris+=g.count/3;}
    }glDisable(GL_BLEND);glDepthMask(GL_TRUE);
    glActiveTexture(GL_TEXTURE0);}
}
void Renderer::present(unsigned t,int tw,int th){glBindFramebuffer(GL_READ_FRAMEBUFFER,fbo_);glBindFramebuffer(GL_DRAW_FRAMEBUFFER,t);
  glBlitFramebuffer(0,0,w_,h_,0,0,tw,th,GL_COLOR_BUFFER_BIT,GL_LINEAR);glBindFramebuffer(GL_FRAMEBUFFER,t);}
bool Renderer::readPixels(std::vector<unsigned char>& rgba) const{rgba.assign((size_t)w_*h_*4,0);glBindFramebuffer(GL_FRAMEBUFFER,fbo_);
  glReadPixels(0,0,w_,h_,GL_RGBA,GL_UNSIGNED_BYTE,rgba.data());
  for(int y=0;y<h_/2;y++)for(int x=0;x<w_*4;x++)std::swap(rgba[(size_t)y*w_*4+x],rgba[(size_t)(h_-1-y)*w_*4+x]);return true;}
}
