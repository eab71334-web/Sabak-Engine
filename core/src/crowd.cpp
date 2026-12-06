// Sabak Core - crowd system: many walking people from a few shared character models, with distance LOD (animation rate, hair, physics, shadows) and local avoidance.
#include <cmath>
#include <cstdlib>
#include <algorithm>
#include "app.h"
namespace sk {
struct CrowdAgent{Vec3 pos,goal;float yaw=0,spd=0,vmax=1.2f,wait=0,scl=1,acc=0,tintK=1;int var=0;bool walk=false;ModelInst mi;bool started=false;};
struct CrowdState{std::vector<CrowdAgent> a;bool init=false;float last=-1;uint32_t rng=1234567u;Vec3 c;float half=8;float rnd(){rng=rng*1664525u+1013904223u;return (rng>>8)/16777216.f;}};
static float angDiff(float a,float b){float d=std::fmod(b-a+540.f,360.f)-180.f;return d;}
void App::crowdFrame(const Scene& sc,const Entity& e,Vec3 cam,std::vector<SkinDraw>& skin){
  auto& sp=crowds_[e.id];if(!sp)sp=std::make_shared<CrowdState>();CrowdState& C=*sp;
  int N=std::max(1,std::min(400,std::atoi(e.asset.c_str()+6)));
  if(!C.init||(int)C.a.size()!=N){C.init=true;C.a.clear();C.a.resize(N);C.c=e.pos;C.half=std::max(3.f,8.f*std::max(e.scale.x,1.f));C.rng=(uint32_t)(e.id*7919+N);
    for(int i=0;i<N;i++){CrowdAgent& g=C.a[i];g.var=i%6;g.pos=Vec3{C.c.x+(C.rnd()*2-1)*C.half,C.c.y,C.c.z+(C.rnd()*2-1)*C.half};g.goal=g.pos;g.yaw=C.rnd()*360.f;g.vmax=0.9f+C.rnd()*0.9f;g.scl=0.95f+C.rnd()*0.10f;g.tintK=0.85f+C.rnd()*0.3f;g.wait=C.rnd()*4.f;g.acc=C.rnd()*0.1f;}}
  float dt=C.last<0?0.016f:std::max(0.001f,std::min(0.1f,t_-C.last));C.last=t_;
  sc.prepareGround();
  // spatial hash for separation
  const float cell=1.2f;int GW=(int)(2*C.half/cell)+3;std::vector<std::vector<int>> grid((size_t)GW*GW);
  auto cellOf=[&](const Vec3& p,int& cx,int& cz){cx=(int)((p.x-C.c.x+C.half)/cell)+1;cz=(int)((p.z-C.c.z+C.half)/cell)+1;cx=std::max(0,std::min(GW-1,cx));cz=std::max(0,std::min(GW-1,cz));};
  for(int i=0;i<N;i++){int cx,cz;cellOf(C.a[i].pos,cx,cz);grid[(size_t)cz*GW+cx].push_back(i);}
  float lodS=std::max(0.45f,perfQ_);
  for(int i=0;i<N;i++){CrowdAgent& g=C.a[i];
    // ---- steering
    if(g.wait>0){g.wait-=dt;g.walk=false;}
    else{float dx=g.goal.x-g.pos.x,dz=g.goal.z-g.pos.z;float d=std::sqrt(dx*dx+dz*dz);
      if(d<0.5f){g.wait=1.f+C.rnd()*5.f;g.walk=false;g.goal=Vec3{C.c.x+(C.rnd()*2-1)*C.half,g.pos.y,C.c.z+(C.rnd()*2-1)*C.half};}else g.walk=true;}
    Vec3 want{0,0,0};if(g.walk){float dx=g.goal.x-g.pos.x,dz=g.goal.z-g.pos.z;float d=std::max(1e-3f,std::sqrt(dx*dx+dz*dz));want=Vec3{dx/d,0,dz/d};}
    int cx,cz;cellOf(g.pos,cx,cz);Vec3 sep{0,0,0};
    for(int oz=-1;oz<=1;oz++)for(int ox=-1;ox<=1;ox++){int x=cx+ox,z=cz+oz;if(x<0||z<0||x>=GW||z>=GW)continue;for(int j:grid[(size_t)z*GW+x]){if(j==i)continue;Vec3 dd=g.pos-C.a[j].pos;dd.y=0;float l=std::sqrt(dd.x*dd.x+dd.z*dd.z);if(l<0.85f&&l>1e-4f){float k=(0.85f-l)/0.85f;sep=sep+dd*(k*k/l);
          // keep to the right of oncoming people: nudge sideways
          if(g.walk)sep=sep+Vec3{-dd.z,0,dd.x}*(0.15f*k/l);}}}
    Vec3 dir=want+sep*1.8f;float dl=std::sqrt(dir.x*dir.x+dir.z*dir.z);float tgtSp=g.walk?g.vmax*std::min(1.f,dl):0.f;if(!g.walk&&dl>0.3f){dir=sep;dl=std::sqrt(dir.x*dir.x+dir.z*dir.z);tgtSp=std::min(0.8f,dl);}
    if(dl>1e-3f){float ty=std::atan2(dir.x,dir.z)*57.2957795f;float dy=angDiff(g.yaw,ty);float turn=std::min(std::fabs(dy),240.f*dt);g.yaw+=(dy<0?-turn:turn);}
    g.spd+=(tgtSp-g.spd)*std::min(1.f,dt*4.f);
    float ry=g.yaw*0.0174532925f;g.pos.x+=std::sin(ry)*g.spd*dt;g.pos.z+=std::cos(ry)*g.spd*dt;
    {float gy,gyy;Vec3 gn;float base=C.c.y;if(sc.groundAt(g.pos.x,g.pos.z,g.pos.y+0.5f,0.5f,gy,gn))gyy=gy;else gyy=base;g.pos.y+=(gyy-g.pos.y)*std::min(1.f,dt*10.f);}
  }
  // ---- LOD + draw
  Model* mods[6]={nullptr,nullptr,nullptr,nullptr,nullptr,nullptr};for(int v=0;v<6;v++)mods[v]=modelFor("gen:student:"+std::to_string(v));
  for(int i=0;i<N;i++){CrowdAgent& g=C.a[i];Model* m=mods[g.var];if(!m)continue;
    float dx=g.pos.x-cam.x,dz=g.pos.z-cam.z,dy=g.pos.y-cam.y;float d=std::sqrt(dx*dx+dz*dz+dy*dy*0.25f);float dn=d/lodS;
    if(dn>75.f)continue;
    ModelInst& mi=g.mi;if(mi.m!=m){mi=ModelInst();mi.m=m;}
    g.acc+=dt;float step=dn<14.f?0.f:dn<35.f?1.f/24.f:1.f/10.f;
    const char* an=g.walk||g.spd>0.3f?(g.spd>2.2f?"run":"walk"):"idle";
    bool tick=g.acc>=step||mi.joints.empty();
    if(tick){float adt=g.acc;g.acc=0;mi.playAny(an);mi.param=g.spd;float animSp=an[0]=='w'?std::max(0.5f,g.spd/1.3f):1.f;mi.update(adt,animSp);}
    Mat4 w=Mat4::translate(g.pos)*Mat4::rotY(g.yaw*0.0174532925f)*Mat4::scale({m->fit*g.scl,m->fit*g.scl,m->fit*g.scl})*Mat4::translate({0,-m->foot,0});
    if(tick){mi.evaluate();if(dn<14.f){mi.hairStep(w,mi.lastDt);mi.clothStep(w,mi.lastDt);}}
    float hf=dn<14.f?1.f:dn<35.f?0.35f:0.f;hf*=lodS;
    int lv=dn<9.f?0:dn<18.f?1:dn<32.f?2:dn<50.f?3:4;emitModel(skin,m,mi,w,Vec3{g.tintK,g.tintK,g.tintK},hf,dn>=22.f,lv);
  }
}
}
