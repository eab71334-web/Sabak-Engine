// Sabak Core - real cloth for the jacket: position-based dynamics on the garment mesh.
// Upper body / sleeves are pinned to the skinned pose, the hem is free: gravity, edge + bend constraints, soft attachment (keeps the cut),
// capsule collision against hips and legs. The result is written back as per-vertex bind-space offsets (mesh buffer is updated every frame).
#include "model.h"
#include <algorithm>
#include <cmath>
#include <set>
#include <map>
#include <cstdio>
#include <cstdlib>
namespace sk {
struct JacketSim{
  bool init=false;int prim=-1;size_t n=0;
  std::vector<Vec3> x,px,T,skinM,simM,restP;std::vector<float> pin,att;std::vector<std::array<float,9>> B;std::vector<std::array<float,9>> Bi;
  struct E{int a,b;float L;float k;};std::vector<E> ed;
  float lastS=1.f;std::vector<SkinVertex> out;
  int nd[7]={-1,-1,-1,-1,-1,-1,-1};
};
static Vec3 mulP(const Mat4& a,Vec3 p){return {a.m[0]*p.x+a.m[4]*p.y+a.m[8]*p.z+a.m[12],a.m[1]*p.x+a.m[5]*p.y+a.m[9]*p.z+a.m[13],a.m[2]*p.x+a.m[6]*p.y+a.m[10]*p.z+a.m[14]};}
static bool inv3(const std::array<float,9>& m,std::array<float,9>& o){ // column-major 3x3
  float a=m[0],b=m[3],c=m[6],d=m[1],e=m[4],f=m[7],g=m[2],h=m[5],i=m[8];
  float A=e*i-f*h,Bv=-(d*i-f*g),C=d*h-e*g,det=a*A+b*Bv+c*C;if(std::fabs(det)<1e-8f)return false;float id=1.f/det;
  float r[9]={A*id,-(b*i-c*h)*id,(b*f-c*e)*id,Bv*id,(a*i-c*g)*id,-(a*f-c*d)*id,C*id,-(a*h-b*g)*id,(a*e-b*d)*id}; // row-major r[row*3+col]
  o={r[0],r[3],r[6],r[1],r[4],r[7],r[2],r[5],r[8]};return true;}
static Vec3 mv3(const std::array<float,9>& m,Vec3 v){return {m[0]*v.x+m[3]*v.y+m[6]*v.z,m[1]*v.x+m[4]*v.y+m[7]*v.z,m[2]*v.x+m[5]*v.y+m[8]*v.z};}
static Vec3 mtv3(const std::array<float,9>& m,Vec3 v){return {m[0]*v.x+m[1]*v.y+m[2]*v.z,m[3]*v.x+m[4]*v.y+m[5]*v.z,m[6]*v.x+m[7]*v.y+m[8]*v.z};}
static float sst(float t){t=std::min(1.f,std::max(0.f,t));return t*t*(3.f-2.f*t);}

bool ModelInst::jacketStep(Renderer& r,const Mat4& w,float dt){
  if(!m||m->jacketPrim<0||m->jacketPrim>=(int)m->prims.size()||joints.empty()||world.empty())return false;
  const Model& M=*m;const ModelPrim& P=M.prims[M.jacketPrim];if(P.cv.empty()||P.ci.empty()||P.mesh<0)return false;
  if(!jk)jk=std::make_shared<JacketSim>();JacketSim& J=*jk;dt=std::max(0.002f,std::min(0.033f,dt));
  Vec3 c0{w.m[0],w.m[1],w.m[2]};float S=std::sqrt(c0.x*c0.x+c0.y*c0.y+c0.z*c0.z);if(S<1e-5f)return false;
  if(!J.init){J.init=true;J.prim=M.jacketPrim;J.n=P.cv.size();size_t n=J.n;
    const char* rl[7]={"hips","uplegL","lolegL","footL","uplegR","lolegR","footR"};for(int i=0;i<7;i++)J.nd[i]=M.roleNodeIdx(rl[i]);
    J.restP.resize(n);for(size_t i=0;i<n;i++)J.restP[i]={P.cv[i].p[0],P.cv[i].p[1],P.cv[i].p[2]};
    // pin map: arms/shoulders fully pinned, the torso skirt below the chest is free
    std::vector<char> arm(n,0);float yHem=1e9f;
    for(size_t i=0;i<n;i++){int bk=0;for(int k=1;k<4;k++)if(P.cv[i].w[k]>P.cv[i].w[bk])bk=k;int jn=P.cv[i].j[bk];std::string rol=(jn<(int)M.joints.size())?M.boneRole(M.joints[jn]):"";
      bool a=rol.rfind("uparm",0)==0||rol.rfind("loarm",0)==0||rol.rfind("hand",0)==0||rol.rfind("clav",0)==0||rol=="neck"||rol=="head";arm[i]=a;if(!a)yHem=std::min(yHem,J.restP[i].y*M.fit);}
    J.pin.assign(n,1.f);J.att.assign(n,0.f);
    for(size_t i=0;i<n;i++){if(arm[i])continue;float yy=J.restP[i].y*M.fit-yHem;float p=sst((yy-0.03f)/0.20f);J.pin[i]=p;J.att[i]=0.025f+0.10f*p;}
    std::set<std::pair<int,int>> es;std::map<std::pair<int,int>,int> opp;
    for(size_t t=0;t+2<P.ci.size();t+=3){int a=P.ci[t],b=P.ci[t+1],c=P.ci[t+2];int tri[3]={a,b,c};for(int e=0;e<3;e++){int u=tri[e],v=tri[(e+1)%3],o=tri[(e+2)%3];auto key=std::make_pair(std::min(u,v),std::max(u,v));es.insert(key);
        auto it=opp.find(key);if(it==opp.end())opp[key]=o;else if(it->second>=0&&it->second!=o){int o2=it->second;it->second=-1;int pa=std::min(o,o2),pb=std::max(o,o2);if(pa!=pb&&!es.count({pa,pb})){Vec3 d{J.restP[pa].x-J.restP[pb].x,J.restP[pa].y-J.restP[pb].y,J.restP[pa].z-J.restP[pb].z};float L=std::sqrt(d.x*d.x+d.y*d.y+d.z*d.z)*M.fit;if(L>1e-5f)J.ed.push_back({pa,pb,L,0.18f});}}}}
    for(auto& e:es){Vec3 d{J.restP[e.first].x-J.restP[e.second].x,J.restP[e.first].y-J.restP[e.second].y,J.restP[e.first].z-J.restP[e.second].z};float L=std::sqrt(d.x*d.x+d.y*d.y+d.z*d.z)*M.fit;if(L>1e-6f)J.ed.push_back({e.first,e.second,L,1.f});}
    J.x.resize(n);J.px.resize(n);J.T.resize(n);J.skinM.resize(n);J.simM.resize(n);J.B.resize(n);J.Bi.resize(n);J.out=P.cv;J.lastS=S;
    // jacket mesh rest lengths are in raw units: constraints are kept in metres (world), so scale them once with the world scale
    for(auto& e:J.ed)e.L*=S/std::max(1e-6f,M.fit);
    J.init=true;J.x.assign(n,Vec3{0,0,0});J.px=J.x;J.px[0]={1e9f,0,0};}
  size_t n=J.n;static int once=0;if(std::getenv("SABAK_JKDBG")&&once++<2){int fr=0;for(size_t i=0;i<n;i++)if(J.pin[i]<0.999f)fr++;std::fprintf(stderr,"[jacket] verts=%zu free=%d edges=%zu tris=%zu fit=%.3f S=%.3f\n",n,fr,J.ed.size(),P.ci.size()/3,M.fit,S);}
  if(std::getenv("SABAK_JKDBG")&&once<3){for(int pi=0;pi<(int)M.prims.size();pi++){const ModelPrim& Q=M.prims[pi];float zmax=-1e9f,ymx=-1e9f,ymn=1e9f;int cnt=0;for(const SkinVertex& v:Q.cv){if(std::fabs(v.p[0])<0.08f&&v.p[1]>1.2f&&v.p[1]<1.5f){zmax=std::max(zmax,v.p[2]);cnt++;}ymx=std::max(ymx,v.p[1]);ymn=std::min(ymn,v.p[1]);}std::fprintf(stderr,"[prim %d] mat=%d verts=%zu frontZmax=%.4f(cnt %d) y=[%.2f,%.2f] kind=%d col=%.2f,%.2f,%.2f\n",pi,Q.mat,Q.cv.size(),zmax,cnt,ymn,ymx,M.mats[Q.mat].kind,M.mats[Q.mat].col[0],M.mats[Q.mat].col[1],M.mats[Q.mat].col[2]);}once=3;}
  // 1) CPU skin: skinned position + linear part per vertex
  for(size_t i=0;i<n;i++){const SkinVertex& v=P.cv[i];Vec3 p=J.restP[i];Vec3 acc{0,0,0};std::array<float,9> b{0,0,0,0,0,0,0,0,0};
    for(int k=0;k<4;k++){float wk=v.w[k];if(wk<=0.f)continue;int jn=v.j[k];if((jn+1)*16>(int)joints.size())continue;const float* jm=&joints[jn*16];
      acc.x+=wk*(jm[0]*p.x+jm[4]*p.y+jm[8]*p.z+jm[12]);acc.y+=wk*(jm[1]*p.x+jm[5]*p.y+jm[9]*p.z+jm[13]);acc.z+=wk*(jm[2]*p.x+jm[6]*p.y+jm[10]*p.z+jm[14]);
      b[0]+=wk*jm[0];b[1]+=wk*jm[1];b[2]+=wk*jm[2];b[3]+=wk*jm[4];b[4]+=wk*jm[5];b[5]+=wk*jm[6];b[6]+=wk*jm[8];b[7]+=wk*jm[9];b[8]+=wk*jm[10];}
    J.skinM[i]=acc;J.B[i]=b;if(!inv3(b,J.Bi[i]))J.Bi[i]={1,0,0,0,1,0,0,0,1};J.T[i]=mulP(w,acc);}
  if(J.px[0].x>1e8f||std::fabs(S-J.lastS)>1e-4f&&false){J.x=J.T;J.px=J.T;}
  { // teleport guard
    float md=0;for(size_t i=0;i<n;i+=7){Vec3 d=J.x[i]-J.T[i];md=std::max(md,std::sqrt(d.x*d.x+d.y*d.y+d.z*d.z));}if(md>0.8f){J.x=J.T;J.px=J.T;}}
  // 2) verlet
  const Vec3 g{0,-9.8f,0};float dmp=std::pow(0.985f,dt*60.f);
  for(size_t i=0;i<n;i++){if(J.pin[i]>=0.999f){J.px[i]=J.x[i];J.x[i]=J.T[i];continue;}Vec3 v=(J.x[i]-J.px[i])*dmp;J.px[i]=J.x[i];J.x[i]=J.x[i]+v+g*(dt*dt);}
  // 3) collision capsules (world metres)
  struct Cap{Vec3 a,b;float r;};std::vector<Cap> caps;auto NP=[&](int k){return J.nd[k]>=0&&J.nd[k]<(int)world.size()?mulP(w,Vec3{world[J.nd[k]].m[12],world[J.nd[k]].m[13],world[J.nd[k]].m[14]}):Vec3{0,0,0};};
  if(J.nd[0]>=0){Vec3 h=NP(0);caps.push_back({h+Vec3{-0.07f,0.f,0.f},h+Vec3{0.07f,0.f,0.f},0.135f});}
  for(int s=0;s<2;s++){int a=1+s*3,b=2+s*3,c=3+s*3;if(J.nd[a]>=0&&J.nd[b]>=0)caps.push_back({NP(a),NP(b),0.098f});if(J.nd[b]>=0&&J.nd[c]>=0)caps.push_back({NP(b),NP(c),0.066f});}
  const float margin=0.012f;
  for(int it=0;it<5;it++){
    for(auto& e:J.ed){Vec3 d=J.x[e.a]-J.x[e.b];float l=std::sqrt(d.x*d.x+d.y*d.y+d.z*d.z);if(l<1e-7f)continue;float wa=1.f-J.pin[e.a],wb=1.f-J.pin[e.b];float ws=wa+wb;if(ws<1e-4f)continue;
      float c=(l-e.L)/l*e.k;if(e.k>0.9f){float st=(l>e.L)?1.f:0.6f;c*=st;}Vec3 cr=d*c;J.x[e.a]=J.x[e.a]-cr*(wa/ws);J.x[e.b]=J.x[e.b]+cr*(wb/ws);}
    for(size_t i=0;i<n;i++){float f=1.f-J.pin[i];if(f<1e-3f)continue;Vec3 p=J.x[i];
      for(const Cap& c:caps){Vec3 ab=c.b-c.a;float L2=ab.x*ab.x+ab.y*ab.y+ab.z*ab.z;float t=L2>1e-9f?((p.x-c.a.x)*ab.x+(p.y-c.a.y)*ab.y+(p.z-c.a.z)*ab.z)/L2:0.f;t=std::min(1.f,std::max(0.f,t));Vec3 q=c.a+ab*t;Vec3 d=p-q;float l=std::sqrt(d.x*d.x+d.y*d.y+d.z*d.z);float R=c.r+margin;if(l<R&&l>1e-6f)p=q+d*(R/l);}
      p=p+(J.T[i]-p)*(J.att[i]*(1.f/5.f)*4.f*std::min(1.f,dt*60.f));J.x[i]=p;}
  }
  for(size_t i=0;i<n;i++)if(J.pin[i]>0.f&&J.pin[i]<0.999f)J.x[i]=J.x[i]+(J.T[i]-J.x[i])*(J.pin[i]*0.5f);
  // 4) back to bind-space offsets
  Vec3 e0{w.m[0],w.m[1],w.m[2]},e1{w.m[4],w.m[5],w.m[6]},e2{w.m[8],w.m[9],w.m[10]};float s0=std::max(1e-6f,e0.x*e0.x+e0.y*e0.y+e0.z*e0.z),s1=std::max(1e-6f,e1.x*e1.x+e1.y*e1.y+e1.z*e1.z),s2=std::max(1e-6f,e2.x*e2.x+e2.y*e2.z*0+e2.y*e2.y+e2.z*e2.z);
  Vec3 tr{w.m[12],w.m[13],w.m[14]};
  for(size_t i=0;i<n;i++){Vec3 d=J.x[i]-tr;J.simM[i]={(d.x*e0.x+d.y*e0.y+d.z*e0.z)/s0,(d.x*e1.x+d.y*e1.y+d.z*e1.z)/s1,(d.x*e2.x+d.y*e2.y+d.z*e2.z)/s2};}
  std::vector<Vec3> nrm(n,Vec3{0,0,0});
  for(size_t t=0;t+2<P.ci.size();t+=3){int a=P.ci[t],b=P.ci[t+1],c=P.ci[t+2];Vec3 u=J.simM[b]-J.simM[a],v=J.simM[c]-J.simM[a];Vec3 fn{u.y*v.z-u.z*v.y,u.z*v.x-u.x*v.z,u.x*v.y-u.y*v.x};nrm[a]=nrm[a]+fn;nrm[b]=nrm[b]+fn;nrm[c]=nrm[c]+fn;}
  for(size_t i=0;i<n;i++){SkinVertex& o=J.out[i];const SkinVertex& r0=P.cv[i];if(J.pin[i]>=0.999f){for(int c=0;c<3;c++){o.p[c]=r0.p[c];o.n[c]=r0.n[c];}continue;}
    Vec3 dm=J.simM[i]-J.skinM[i];Vec3 d=mv3(J.Bi[i],dm);float dl=std::sqrt(d.x*d.x+d.y*d.y+d.z*d.z);float mx=0.5f/std::max(M.fit,1e-4f);if(dl>mx)d=d*(mx/dl);
    o.p[0]=r0.p[0]+d.x;o.p[1]=r0.p[1]+d.y;o.p[2]=r0.p[2]+d.z;
    Vec3 nb=mtv3(J.B[i],nrm[i]);float nl=std::sqrt(nb.x*nb.x+nb.y*nb.y+nb.z*nb.z);if(nl>1e-9f){nb=nb*(1.f/nl);float bl=J.pin[i];o.n[0]=nb.x*(1-bl)+r0.n[0]*bl;o.n[1]=nb.y*(1-bl)+r0.n[1]*bl;o.n[2]=nb.z*(1-bl)+r0.n[2]*bl;}}
  if(std::getenv("SABAK_JKDBG")){static int fc=0;if((fc++%60)==0){int bad=0;float mxd=0;for(size_t i=0;i<n;i++){for(int c=0;c<3;c++){float v=J.out[i].p[c];if(!(v==v)||std::fabs(v)>50.f)bad++;mxd=std::max(mxd,std::fabs(J.out[i].p[c]-P.cv[i].p[c]));}}std::fprintf(stderr,"[jk] frame %d bad=%d maxOff=%.3f dt=%.4f\n",fc,bad,mxd,dt);}}
  r.updateSkin(P.mesh,J.out);return true;}
}
