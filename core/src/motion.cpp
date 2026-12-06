// Sabak Core - motion extras: 1-D blend trees, additive layers, root motion, verlet ragdoll, default hit/flinch library.
#include "model.h"
#include <cmath>
#include <algorithm>
#include <functional>
#include <cstring>
namespace sk {

// ------------------------------------------------------------------ small quaternion / matrix helpers (x,y,z,w)
static void qm(const float* a,const float* b,float* o){o[0]=a[3]*b[0]+a[0]*b[3]+a[1]*b[2]-a[2]*b[1];o[1]=a[3]*b[1]-a[0]*b[2]+a[1]*b[3]+a[2]*b[0];o[2]=a[3]*b[2]+a[0]*b[1]-a[1]*b[0]+a[2]*b[3];o[3]=a[3]*b[3]-a[0]*b[0]-a[1]*b[1]-a[2]*b[2];}
static void qn(float* q){float l=std::sqrt(q[0]*q[0]+q[1]*q[1]+q[2]*q[2]+q[3]*q[3]);if(l<1e-8f){q[0]=q[1]=q[2]=0;q[3]=1;return;}for(int i=0;i<4;i++)q[i]/=l;}
static void qi(const float* q,float* o){o[0]=-q[0];o[1]=-q[1];o[2]=-q[2];o[3]=q[3];}
static void nl(const float* a,const float* b,float k,float* o){float d=a[0]*b[0]+a[1]*b[1]+a[2]*b[2]+a[3]*b[3];float s=d<0?-1.f:1.f;for(int i=0;i<4;i++)o[i]=a[i]*(1-k)+b[i]*s*k;qn(o);}
static Vec3 nrm(Vec3 a){float l=len(a);return l>1e-8f?a*(1.f/l):Vec3{0,1,0};}
static void arc(Vec3 u,Vec3 v,float* q){float lu=len(u),lv=len(v);if(lu<1e-8f||lv<1e-8f){q[0]=q[1]=q[2]=0;q[3]=1;return;}u=u*(1/lu);v=v*(1/lv);float d=dot(u,v);
  if(d<-0.99999f){Vec3 ax=std::fabs(u.x)<0.9f?Vec3{1,0,0}:Vec3{0,1,0};Vec3 c=nrm(cross(u,ax));q[0]=c.x;q[1]=c.y;q[2]=c.z;q[3]=0;return;}
  Vec3 c=cross(u,v);q[0]=c.x;q[1]=c.y;q[2]=c.z;q[3]=1+d;qn(q);}
static void basisToQ(Vec3 x,Vec3 y,Vec3 z,float* q){float m00=x.x,m10=x.y,m20=x.z,m01=y.x,m11=y.y,m21=y.z,m02=z.x,m12=z.y,m22=z.z;float tr=m00+m11+m22;
  if(tr>0){float s=std::sqrt(tr+1.f)*2;q[3]=0.25f*s;q[0]=(m21-m12)/s;q[1]=(m02-m20)/s;q[2]=(m10-m01)/s;}
  else if(m00>m11&&m00>m22){float s=std::sqrt(1.f+m00-m11-m22)*2;q[3]=(m21-m12)/s;q[0]=0.25f*s;q[1]=(m01+m10)/s;q[2]=(m02+m20)/s;}
  else if(m11>m22){float s=std::sqrt(1.f+m11-m00-m22)*2;q[3]=(m02-m20)/s;q[0]=(m01+m10)/s;q[1]=0.25f*s;q[2]=(m12+m21)/s;}
  else{float s=std::sqrt(1.f+m22-m00-m11)*2;q[3]=(m10-m01)/s;q[0]=(m02+m20)/s;q[1]=(m12+m21)/s;q[2]=0.25f*s;}qn(q);}
static void frameQ(Vec3 up,Vec3 side,float* q){Vec3 y=nrm(up);Vec3 z=cross(side,y);if(len(z)<1e-6f)z=Vec3{0,0,1};z=nrm(z);Vec3 x=cross(y,z);basisToQ(x,y,z,q);}
static Mat4 fromQ(const float* q){float x=q[0],y=q[1],z=q[2],w=q[3];Mat4 r=Mat4::identity();
  r.m[0]=1-2*(y*y+z*z);r.m[1]=2*(x*y+z*w);r.m[2]=2*(x*z-y*w);r.m[4]=2*(x*y-z*w);r.m[5]=1-2*(x*x+z*z);r.m[6]=2*(y*z+x*w);r.m[8]=2*(x*z+y*w);r.m[9]=2*(y*z-x*w);r.m[10]=1-2*(x*x+y*y);return r;}
static Mat4 toM(const TRS& k){Mat4 r=fromQ(k.r);for(int i=0;i<3;i++){r.m[i]*=k.s.x;r.m[4+i]*=k.s.y;r.m[8+i]*=k.s.z;}r.m[12]=k.t.x;r.m[13]=k.t.y;r.m[14]=k.t.z;return r;}
static Vec3 posM(const Mat4& m){return {m.m[12],m.m[13],m.m[14]};}
static Vec3 xformInv(const Mat4& a,Vec3 p){   // inverse of an affine matrix applied to a point
  const float* m=a.m;float A[3][3]={{m[0],m[4],m[8]},{m[1],m[5],m[9]},{m[2],m[6],m[10]}};
  float det=A[0][0]*(A[1][1]*A[2][2]-A[1][2]*A[2][1])-A[0][1]*(A[1][0]*A[2][2]-A[1][2]*A[2][0])+A[0][2]*(A[1][0]*A[2][1]-A[1][1]*A[2][0]);if(std::fabs(det)<1e-12f)return p;float id=1.f/det;float I[3][3];
  I[0][0]=(A[1][1]*A[2][2]-A[1][2]*A[2][1])*id;I[0][1]=(A[0][2]*A[2][1]-A[0][1]*A[2][2])*id;I[0][2]=(A[0][1]*A[1][2]-A[0][2]*A[1][1])*id;
  I[1][0]=(A[1][2]*A[2][0]-A[1][0]*A[2][2])*id;I[1][1]=(A[0][0]*A[2][2]-A[0][2]*A[2][0])*id;I[1][2]=(A[0][2]*A[1][0]-A[0][0]*A[1][2])*id;
  I[2][0]=(A[1][0]*A[2][1]-A[1][1]*A[2][0])*id;I[2][1]=(A[0][1]*A[2][0]-A[0][0]*A[2][1])*id;I[2][2]=(A[0][0]*A[1][1]-A[0][1]*A[1][0])*id;
  Vec3 d{p.x-m[12],p.y-m[13],p.z-m[14]};return {I[0][0]*d.x+I[0][1]*d.y+I[0][2]*d.z,I[1][0]*d.x+I[1][1]*d.y+I[1][2]*d.z,I[2][0]*d.x+I[2][1]*d.y+I[2][2]*d.z};}
static void worldPQ(const Model& M,const std::vector<TRS>& p,std::vector<Mat4>& W,std::vector<std::array<float,4>>& Q){
  size_t n=p.size();W.assign(n,Mat4::identity());Q.assign(n,{0,0,0,1});std::vector<char> dn(n,0);
  std::function<void(int)> go=[&](int i){if(dn[i])return;int pa=M.parent[i];Mat4 l=toM(p[i]);std::array<float,4> lq{p[i].r[0],p[i].r[1],p[i].r[2],p[i].r[3]};
    if(pa>=0){go(pa);W[i]=W[pa]*l;qm(Q[pa].data(),lq.data(),Q[i].data());qn(Q[i].data());}else{W[i]=l;Q[i]=lq;}dn[i]=1;};
  for(size_t i=0;i<n;i++)go((int)i);}

// ------------------------------------------------------------------ Model: blend trees
int Model::treeIndex(const std::string& n) const{for(size_t i=0;i<trees.size();i++)if(trees[i].name==n)return (int)i;return -1;}
int Model::addTree(const BlendTree& t0){BlendTree t=t0;std::sort(t.pts.begin(),t.pts.end(),[](const BlendPoint& a,const BlendPoint& b){return a.v<b.v;});int i=treeIndex(t.name);if(i>=0){trees[i]=t;return i;}trees.push_back(t);return (int)trees.size()-1;}
static void treeSeg(const Model& M,const BlendTree& T,float param,int& c0,int& c1,float& k){
  c0=c1=-1;k=0;const auto& P=T.pts;if(P.empty())return;size_t i1=0;while(i1<P.size()&&P[i1].v<param)i1++;
  size_t a0,a1;if(i1==0){a0=a1=0;}else if(i1>=P.size()){a0=a1=P.size()-1;}else{a0=i1-1;a1=i1;k=(param-P[a0].v)/std::max(1e-4f,P[a1].v-P[a0].v);}
  c0=M.animIndex(P[a0].clip);c1=M.animIndex(P[a1].clip);if(a0==a1)k=0;}
float Model::treeCycle(int ti,float param) const{if(ti<0||ti>=(int)trees.size())return 1.f;int c0,c1;float k;treeSeg(*this,trees[ti],param,c0,c1,k);
  float d0=c0>=0?anims[c0].dur:1.f,d1=c1>=0?anims[c1].dur:d0;return std::max(0.2f,d0+(d1-d0)*k);}
void Model::sampleTree(int ti,float param,float phase,std::vector<TRS>& out) const{out=rest;if(ti<0||ti>=(int)trees.size())return;int c0,c1;float k;treeSeg(*this,trees[ti],param,c0,c1,k);if(c0<0)return;
  phase-=std::floor(phase);sample(c0,phase*anims[c0].dur,out);if(c1>=0&&c1!=c0&&k>0.001f){std::vector<TRS> b;sample(c1,phase*anims[c1].dur,b);
    for(size_t i=0;i<out.size();i++){TRS& o=out[i];const TRS& s=b[i];o.t=o.t+(s.t-o.t)*k;o.s=o.s+(s.s-o.s)*k;float r[4];nl(o.r,s.r,k,r);for(int j=0;j<4;j++)o.r[j]=r[j];}}}
int Model::rootNode() const{if(rootIdx==-2){rootIdx=-1;for(size_t i=0;i<nodeName.size();i++)if(boneRole((int)i)=="hips"){rootIdx=(int)i;break;}}return rootIdx;}
int Model::roleNodeIdx(const std::string& role) const{for(size_t i=0;i<nodeName.size();i++)if(boneRole((int)i)==role)return (int)i;return -1;}

// ------------------------------------------------------------------ default library: "Move" tree + additive hit layers
struct KR{float t;const char* role;Vec3 r;};
static void mkAdd(Model& m,const char* name,float dur,const std::vector<KR>& ks){
  if(m.animIndex(name)>=0)return;int ci=m.addClip(name,"");ClipDef& d=m.clips[ci];d.dur=dur;d.loop=false;
  std::vector<std::string> roles;for(auto& k:ks){bool f=false;for(auto& r:roles)if(r==k.role)f=true;if(!f)roles.push_back(k.role);}
  for(auto& role:roles){int n=m.roleNodeIdx(role);if(n<0)continue;ClipKey z;z.t=0;z.ease=1;d.keys[n].push_back(z);
    for(auto& k:ks)if(role==k.role){ClipKey c;c.t=k.t;c.rot=k.r;c.ease=1;d.keys[n].push_back(c);}
    ClipKey e;e.t=dur;e.ease=1;d.keys[n].push_back(e);}
  m.bakeClip(ci);}
void Model::makeMotionLibrary(){
  if(animIndex("idle")>=0&&animIndex("walk")>=0&&animIndex("run")>=0){BlendTree t;t.name="Move";t.pts={{0.f,"idle"},{1.5f,"walk"},{4.5f,"run"}};addTree(t);}
  // rot in degrees, added on top of the base pose by an additive layer (x positive = bend forward, so a front hit uses negative x)
  mkAdd(*this,"add_hit_chest",0.8f,{{0.07f,"spine1",{-7,0,0}},{0.07f,"spine2",{-13,0,0}},{0.07f,"neck",{6,0,0}},{0.07f,"head",{10,0,0}},{0.07f,"uparmL",{0,0,6}},{0.07f,"uparmR",{0,0,-6}},
    {0.30f,"spine2",{-4,0,0}},{0.30f,"head",{3,0,0}}});
  mkAdd(*this,"add_hit_head",0.7f,{{0.06f,"head",{-24,0,0}},{0.06f,"neck",{-10,0,0}},{0.06f,"spine2",{-6,0,0}},{0.28f,"head",{-6,0,0}},{0.28f,"neck",{-2,0,0}}});
  mkAdd(*this,"add_hit_left",0.8f,{{0.07f,"spine1",{0,0,6}},{0.07f,"spine2",{0,8,10}},{0.07f,"neck",{0,-5,-4}},{0.07f,"head",{0,-8,-6}},{0.07f,"clavL",{0,0,8}},{0.30f,"spine2",{0,3,3}}});
  mkAdd(*this,"add_hit_right",0.8f,{{0.07f,"spine1",{0,0,-6}},{0.07f,"spine2",{0,-8,-10}},{0.07f,"neck",{0,5,4}},{0.07f,"head",{0,8,6}},{0.07f,"clavR",{0,0,-8}},{0.30f,"spine2",{0,-3,-3}}});
  mkAdd(*this,"add_shove",1.0f,{{0.10f,"hips",{0,0,0}},{0.10f,"spine1",{-9,0,0}},{0.10f,"spine2",{-16,0,0}},{0.10f,"head",{12,0,0}},{0.10f,"uparmL",{-25,0,0}},{0.10f,"uparmR",{-25,0,0}},
    {0.45f,"spine2",{-6,0,0}},{0.45f,"uparmL",{-8,0,0}},{0.45f,"uparmR",{-8,0,0}}});
}

// ------------------------------------------------------------------ ModelInst: transitions, layers, root motion
void ModelInst::playTree(const std::string& name){if(!m)return;int ti=m->treeIndex(name);if(ti<0||(treeI==ti&&cur==name))return;snap=lastPose;snapK=snap.empty()?1.f:0.f;treeI=ti;cur=name;prev=-1;blend=1;loco=false;treePh=0;}
void ModelInst::playAny(const std::string& name){if(!m)return;if(m->treeIndex(name)>=0)playTree(name);else play(name);}
void ModelInst::addLayer(const std::string& clip,float weight,const std::string& maskRole,float fadeIn,float fadeOut,bool loop){
  if(!m||m->animIndex(clip)<0)return;AddLayer L;L.clip=clip;L.weight=weight;L.fadeIn=std::max(0.01f,fadeIn);L.fadeOut=std::max(0.01f,fadeOut);L.loop=loop;
  if(!maskRole.empty()){std::string r=maskRole;if(r=="upper")r="spine1";else if(r=="armL")r="clavL";else if(r=="armR")r="clavR";else if(r=="head")r="neck";L.mask=m->roleNodeIdx(r);}
  for(auto& e:layers)if(e.clip==clip&&e.mask==L.mask){e=L;return;}   // retrigger restarts the same layer
  layers.push_back(L);}
void ModelInst::clearLayers(){layers.clear();}
Vec3 ModelInst::takeRootMotion(){Vec3 r=rmAcc*(m?m->fit:1.f);rmAcc=Vec3{0,0,0};return r;}

void ModelInst::update(float dt,float speed){
  if(!m)return;if(snapK<1)snapK=std::min(1.f,snapK+dt/0.2f);
  for(size_t i=0;i<layers.size();){AddLayer& L=layers[i];int ai=m->animIndex(L.clip);float d=ai>=0?m->anims[ai].dur:0;L.age+=dt;L.t+=dt*speed*L.speed;
    if(ai<0||(!L.loop&&L.t>=d)){layers.erase(layers.begin()+i);continue;}if(L.loop&&d>0)L.t=std::fmod(L.t,d);i++;}
  int mode=treeI>=0?2:(loco?1:0);int oa=a;float ox=mode==2?treePh:mode==1?phase:t;
  if(treeI>=0){lastDt=dt;needStep=true;float cyc=std::max(0.2f,m->treeCycle(treeI,param));treePh+=dt*speed/cyc;treePh-=std::floor(treePh);}else updateCore(dt,speed);
  if(rootMotion&&dt>0){int hn=m->rootNode();int nmode=treeI>=0?2:(loco?1:0);
    if(hn>=0&&nmode==mode&&(mode>0||(a==oa&&a>=0&&a<(int)m->anims.size()))){
      auto hp=[&](float x)->Vec3{std::vector<TRS> tmp;if(treeI>=0)m->sampleTree(treeI,param,x,tmp);else if(loco)m->sampleLoco(param,x,tmp);else m->sample(a,x,tmp);return tmp[hn].t;};
      float nx=mode==2?treePh:mode==1?phase:t;float endX=mode==0?m->anims[a].dur:1.f;Vec3 d;
      if(nx>=ox-1e-6f)d=hp(nx)-hp(ox);else d=(hp(endX)-hp(ox))+(hp(nx)-hp(0.f));
      rmAcc.x+=d.x;rmAcc.z+=d.z;}}}

// ------------------------------------------------------------------ ragdoll (verlet particles on the main joints, distance constraints, ground plane)
struct RagState{
  bool inited=false;Vec3 impulse;std::string hitRole;std::vector<TRS> base;std::vector<Vec3> x,o;std::vector<int> node;std::vector<float> rad;std::vector<int> childP;std::vector<std::string> role;
  struct Con{int a,b;float len;};std::vector<Con> cons;float groundY=0,blend=0,acc=0,g=9.8f,fitK=1.f;bool active=false,hold=false;float stiff=0,strength=0.3f,recover=0.9f,tAct=0;std::vector<Vec3> tgt;int pHips=-1,pSp1=-1,pSp2=-1,pNeck=-1,pClL=-1,pClR=-1,pUlL=-1,pUlR=-1;};
static const char* RR[]={"hips","spine1","spine2","neck","head","clavL","uparmL","loarmL","handL","clavR","uparmR","loarmR","handR","uplegL","lolegL","footL","uplegR","lolegR","footR"};
static const char* EDGE[][2]={{"hips","spine1"},{"spine1","spine2"},{"spine2","neck"},{"neck","head"},{"spine2","clavL"},{"clavL","uparmL"},{"uparmL","loarmL"},{"loarmL","handL"},{"spine2","clavR"},{"clavR","uparmR"},{"uparmR","loarmR"},{"loarmR","handR"},
  {"hips","uplegL"},{"uplegL","lolegL"},{"lolegL","footL"},{"hips","uplegR"},{"uplegR","lolegR"},{"lolegR","footR"}};
static const char* CROSS[][2]={{"uplegL","uplegR"},{"clavL","clavR"},{"spine2","uplegL"},{"spine2","uplegR"},{"hips","clavL"},{"hips","clavR"},{"neck","uplegL"},{"neck","uplegR"},{"head","spine2"},{"uparmL","uparmR"}};
static int pIdx(const RagState& R,const char* role){for(size_t i=0;i<R.role.size();i++)if(R.role[i]==role)return (int)i;return -1;}
void ModelInst::ragdollStart(Vec3 impulse,const std::string& hitRole){if(!m||rag)return;rag=std::make_shared<RagState>();rag->impulse=impulse;rag->hitRole=hitRole;}
// Active ragdoll ("physical animation"): the verlet body keeps being pulled toward the animated pose by muscle strength; a hit knocks it off balance and the muscles win it back.
void ModelInst::hitReact(Vec3 impulse,const std::string& role,float strength,float recover){if(!m||rag)return;rag=std::make_shared<RagState>();rag->impulse=impulse;rag->hitRole=role;rag->active=true;rag->strength=std::max(0.f,std::min(0.95f,strength));rag->recover=std::max(0.2f,recover);rag->stiff=rag->strength;}
void ModelInst::activeRagdoll(bool on,float stiffness){if(!m)return;if(!on){if(rag&&rag->active)ragdollStop();return;}if(!rag){rag=std::make_shared<RagState>();rag->active=true;}rag->active=true;rag->hold=true;rag->strength=rag->stiff=std::max(0.f,std::min(1.f,stiffness));}
void ModelInst::ragdollStop(){if(!rag)return;rag.reset();snap=lastPose;snapK=snap.empty()?1.f:0.f;}
bool ModelInst::ragdollOn() const{return rag!=nullptr;}
static void ragInit(const Model& M,RagState& R,const std::vector<TRS>& p){
  R.base=p;R.fitK=1.f/std::max(1e-4f,M.fit);R.g=9.8f*R.fitK;R.groundY=M.foot;std::vector<Mat4> W;std::vector<std::array<float,4>> Q;worldPQ(M,p,W,Q);
  for(const char* r:RR){int n=M.roleNodeIdx(r);if(n<0)continue;R.role.push_back(r);R.node.push_back(n);R.x.push_back(posM(W[n]));
    float rad=0.05f;std::string s=r;if(s=="hips"||s.rfind("spine",0)==0)rad=0.10f;else if(s=="head")rad=0.11f;else if(s.rfind("foot",0)==0||s.rfind("hand",0)==0)rad=0.04f;R.rad.push_back(rad*R.fitK);}
  R.o=R.x;R.childP.assign(R.role.size(),-1);
  for(auto& e:EDGE){int a=pIdx(R,e[0]),b=pIdx(R,e[1]);if(a<0||b<0)continue;R.cons.push_back({a,b,len(R.x[a]-R.x[b])});if(R.childP[a]<0)R.childP[a]=b;}
  for(auto& e:CROSS){int a=pIdx(R,e[0]),b=pIdx(R,e[1]);if(a<0||b<0)continue;R.cons.push_back({a,b,len(R.x[a]-R.x[b])});}
  R.pHips=pIdx(R,"hips");R.pSp1=pIdx(R,"spine1");R.pSp2=pIdx(R,"spine2");R.pNeck=pIdx(R,"neck");R.pClL=pIdx(R,"clavL");R.pClR=pIdx(R,"clavR");R.pUlL=pIdx(R,"uplegL");R.pUlR=pIdx(R,"uplegR");
  const float h=1.f/120.f;Vec3 imp=R.impulse*R.fitK*(R.active?3.f:1.f);int hp=pIdx(R,R.hitRole.c_str());if(hp<0)hp=R.pHips;
  for(size_t i=0;i<R.x.size();i++){float k=(int)i==hp?1.f:0.35f;R.o[i]=R.x[i]-imp*(h*k);}
  R.inited=true;}
static void ragStep(RagState& R,float dt){
  if(R.active&&R.tgt.size()!=R.x.size())R.tgt=R.x;
  const float h=1.f/120.f;R.acc+=std::min(dt,0.05f);int steps=0;
  while(R.acc>=h&&steps<6){R.acc-=h;steps++;
    for(size_t i=0;i<R.x.size();i++){float damp=R.active?0.992f-0.05f*R.stiff:0.996f;Vec3 v=(R.x[i]-R.o[i])*damp;R.o[i]=R.x[i];R.x[i]=R.x[i]+v+Vec3{0,-R.g*h*h,0};
      if(R.active){float k=R.stiff*0.07f;if(R.role[i].rfind("foot",0)==0||R.role[i]=="hips")k*=1.5f;k=std::min(0.5f,k);R.x[i]=R.x[i]+(R.tgt[i]-R.x[i])*k;}}
    for(int it=0;it<6;it++){
      for(auto& c:R.cons){Vec3 d=R.x[c.b]-R.x[c.a];float l=len(d);if(l<1e-7f)continue;float k=(l-c.len)/l*0.5f;R.x[c.a]=R.x[c.a]+d*k;R.x[c.b]=R.x[c.b]-d*k;}
      for(size_t i=0;i<R.x.size();i++){float gy=R.groundY+R.rad[i];if(R.x[i].y<gy){R.x[i].y=gy;float fx=R.x[i].x-R.o[i].x,fz=R.x[i].z-R.o[i].z;R.o[i].x=R.x[i].x-fx*0.55f;R.o[i].z=R.x[i].z-fz*0.55f;R.o[i].y=R.x[i].y;}}}}}
static void ragApply(const Model& M,RagState& R,std::vector<TRS>& p,float dt){
  R.blend=std::min(1.f,R.blend+dt/0.12f);const std::vector<TRS>& B=R.base;std::vector<Mat4> W0;std::vector<std::array<float,4>> Q0;worldPQ(M,B,W0,Q0);size_t n=B.size();
  std::vector<int> pOf(n,-1);for(size_t i=0;i<R.node.size();i++)pOf[R.node[i]]=(int)i;
  std::vector<std::array<float,4>> Qn(n);std::vector<char> dn(n,0);std::vector<std::array<float,4>> loc(n);std::vector<char> driven(n,0);
  std::function<void(int)> go=[&](int i){if(dn[i])return;int pa=M.parent[i];if(pa>=0)go(pa);std::array<float,4> pq=pa>=0?Qn[pa]:std::array<float,4>{0,0,0,1};
    int pi=pOf[i];bool have=false;std::array<float,4> q=Q0[i];
    if(pi>=0){
      if(pi==R.pHips&&R.pSp1>=0&&R.pUlL>=0&&R.pUlR>=0){int c=R.node[R.pSp1];float qa[4],qt[4],qd[4],qi2[4],r[4];Vec3 upA=posM(W0[c])-posM(W0[i]),sideA=posM(W0[R.node[R.pUlR]])-posM(W0[R.node[R.pUlL]]);
        Vec3 upT=R.x[R.pSp1]-R.x[pi],sideT=R.x[R.pUlR]-R.x[R.pUlL];frameQ(upA,sideA,qa);frameQ(upT,sideT,qt);qi(qa,qi2);qm(qt,qi2,qd);qm(qd,Q0[i].data(),r);qn(r);for(int k=0;k<4;k++)q[k]=r[k];have=true;}
      else if(pi==R.pSp2&&R.pNeck>=0&&R.pClL>=0&&R.pClR>=0){int c=R.node[R.pNeck];float qa[4],qt[4],qd[4],qi2[4],r[4];Vec3 upA=posM(W0[c])-posM(W0[i]),sideA=posM(W0[R.node[R.pClR]])-posM(W0[R.node[R.pClL]]);
        Vec3 upT=R.x[R.pNeck]-R.x[pi],sideT=R.x[R.pClR]-R.x[R.pClL];frameQ(upA,sideA,qa);frameQ(upT,sideT,qt);qi(qa,qi2);qm(qt,qi2,qd);qm(qd,Q0[i].data(),r);qn(r);for(int k=0;k<4;k++)q[k]=r[k];have=true;}
      else if(R.childP[pi]>=0){int c=R.node[R.childP[pi]];float qs[4],r[4];arc(posM(W0[c])-posM(W0[i]),R.x[R.childP[pi]]-R.x[pi],qs);qm(qs,Q0[i].data(),r);qn(r);for(int k=0;k<4;k++)q[k]=r[k];have=true;}}
    if(have){Qn[i]=q;float ip[4],l[4];qi(pq.data(),ip);qm(ip,q.data(),l);qn(l);for(int k=0;k<4;k++)loc[i][k]=l[k];driven[i]=1;}
    else{std::array<float,4> lq{B[i].r[0],B[i].r[1],B[i].r[2],B[i].r[3]};qm(pq.data(),lq.data(),Qn[i].data());qn(Qn[i].data());}
    dn[i]=1;};
  for(size_t i=0;i<n;i++)go((int)i);
  for(size_t i=0;i<n;i++)if(driven[i]){float o[4];nl(p[i].r,loc[i].data(),R.blend,o);for(int k=0;k<4;k++)p[i].r[k]=o[k];}
  if(R.pHips>=0){int hn=R.node[R.pHips];int pa=M.parent[hn];Vec3 tn=pa>=0?xformInv(W0[pa],R.x[R.pHips]):R.x[R.pHips];p[hn].t=p[hn].t+(tn-p[hn].t)*R.blend;}}

// ------------------------------------------------------------------ the pose stage between sampling and the old post() effects
float g_dbgWristTwist=0;float g_dbgUpperTwist=0;
void ModelInst::postBase(std::vector<TRS>& p){
  if(!m||p.empty())return;const Model& M=*m;
  if(snapK<1&&snap.size()==p.size()){float k=snapK*snapK*(3-2*snapK);for(size_t i=0;i<p.size();i++){TRS& o=p[i];const TRS& s=snap[i];o.t=s.t+(o.t-s.t)*k;o.s=s.s+(o.s-s.s)*k;float r[4];nl(s.r,o.r,k,r);for(int j=0;j<4;j++)o.r[j]=r[j];}}
  if(rootMotion){int hn=M.rootNode();if(hn>=0){std::vector<TRS> tmp;if(treeI>=0)M.sampleTree(treeI,param,0.f,tmp);else if(loco)M.sampleLoco(param,0.f,tmp);else M.sample(a,0.f,tmp);if(hn<(int)tmp.size()){p[hn].t.x=tmp[hn].t.x;p[hn].t.z=tmp[hn].t.z;}}}
  if(mm)mmPose(p);
  for(const AddLayer& L:layers){int ai=M.animIndex(L.clip);if(ai<0)continue;std::vector<TRS> c,r;M.sample(ai,L.t,c);M.sample(ai,0.f,r);float d=M.anims[ai].dur;
    float fin=std::min(1.f,L.age/L.fadeIn),fout=L.loop?1.f:std::min(1.f,std::max(0.f,(d-L.t))/L.fadeOut);float e=std::min(fin,fout);e=e*e*(3-2*e);float w=L.weight*e;if(w<=0.001f)continue;
    for(size_t i=0;i<p.size()&&i<c.size();i++){if(L.mask>=0){bool in=false;for(int k=(int)i;k>=0;k=M.parent[k])if(k==L.mask){in=true;break;}if(!in)continue;}
      float ri[4],dq[4],id[4]={0,0,0,1},sc[4],o[4];qi(r[i].r,ri);qm(ri,c[i].r,dq);qn(dq);nl(id,dq,w,sc);qm(p[i].r,sc,o);qn(o);for(int j=0;j<4;j++)p[i].r[j]=o[j];
      p[i].t=p[i].t+(c[i].t-r[i].t)*w;}}
  if(rag){RagState& R=*rag;bool wasInit=R.inited;if(!R.inited)ragInit(M,R,p);
    if(R.active&&wasInit&&p.size()==R.base.size()){R.base=p;std::vector<Mat4> Wt;std::vector<std::array<float,4>> Qt;worldPQ(M,p,Wt,Qt);R.tgt.resize(R.node.size());for(size_t i=0;i<R.node.size();i++)R.tgt[i]=posM(Wt[R.node[i]]);}
    else if(R.active)R.tgt=R.x;
    if(R.active&&!R.hold){R.tAct+=lastDt;float u=std::min(1.f,R.tAct/R.recover);R.stiff=R.strength+(1.f-R.strength)*u*u*(3-2*u);}
    if(R.base.size()==p.size()){ragStep(R,lastDt);ragApply(M,R,p,lastDt);}
    if(R.active&&!R.hold&&R.tAct>=R.recover*1.05f)ragdollStop();}
  // twist bones. dst-type (fore/calf): take a fraction of the child's roll about the limb axis; src-type (upper arm / thigh): cancel part of the parent's own roll so it eases in from the shoulder/hip
  if(!twInit){twInit=true;twIdx.clear();twF.clear();for(size_t i=0;i<M.nodeName.size();i++){const std::string& nm=M.nodeName[i];if(nm.rfind("twist_",0)!=0)continue;int pi=M.parent[i];if(pi<0)continue;std::string k=nm.substr(6,4);int ref=-1,ax=-1,type=0;float f=0.5f;
      if(k=="fore"||k=="calf"){for(size_t c=0;c<M.nodeName.size();c++){if(M.parent[c]!=pi||(int)c==(int)i)continue;std::string r=M.boneRole((int)c);if((k=="fore"&&r.rfind("hand",0)==0)||(k=="calf"&&r.rfind("foot",0)==0))ref=(int)c;}ax=ref;}
      else if(k=="upa1"||k=="upa2"||k=="thi1"||k=="thi2"){type=1;ref=pi;f=(k[3]=='1')?0.88f:0.45f;float best=0;for(size_t c=0;c<M.nodeName.size();c++){if(M.parent[c]!=pi||M.nodeName[c].rfind("twist_",0)==0)continue;const Vec3& t=M.rest[c].t;float l=std::sqrt(t.x*t.x+t.y*t.y+t.z*t.z);if(l>best){best=l;ax=(int)c;}}}
      if(ref>=0&&ax>=0){twIdx.push_back((int)i);twIdx.push_back(ref);twIdx.push_back(ax);twIdx.push_back(type);twF.push_back(f);}}}
  extern float g_dbgUpperTwist;
  for(size_t k=0,n=0;k+3<twIdx.size();k+=4,n++){int ti=twIdx[k],ref=twIdx[k+1],axn=twIdx[k+2],type=twIdx[k+3];if(ti>=(int)p.size()||ref>=(int)p.size()||axn>=(int)p.size())continue;
    const Vec3& rt=M.rest[axn].t;float ax[3]={rt.x,rt.y,rt.z};float l=std::sqrt(ax[0]*ax[0]+ax[1]*ax[1]+ax[2]*ax[2]);if(l<1e-6f)continue;for(float& x:ax)x/=l;
    float dbg=type?g_dbgUpperTwist:g_dbgWristTwist;if(dbg!=0){float h=dbg*0.5f,sn=std::sin(h);float tq[4]={ax[0]*sn,ax[1]*sn,ax[2]*sn,std::cos(h)},o[4];qm(p[ref].r,tq,o);qn(o);for(int j=0;j<4;j++)p[ref].r[j]=o[j];}
    float q[4]={p[ref].r[0],p[ref].r[1],p[ref].r[2],p[ref].r[3]};if(q[3]<0)for(float& x:q)x=-x;float pr=q[0]*ax[0]+q[1]*ax[1]+q[2]*ax[2];float th=2.f*std::atan2(pr,q[3]);float ang=(type?-1.f:1.f)*twF[n]*th;
    float sn=std::sin(ang*0.5f);p[ti].r[0]=ax[0]*sn;p[ti].r[1]=ax[1]*sn;p[ti].r[2]=ax[2]*sn;p[ti].r[3]=std::cos(ang*0.5f);}
  lastPose=p;}
}  // namespace sk

namespace sk{
// soft tissue: chest / belly / glute spring bounce from the hips' vertical acceleration + bicep bulge from elbow flexion (drives the jig*/corr* morphs built in human.cpp)
struct SoftState{int ix[5]={-2,-2,-2,-2,-2};int el[2]={-1,-1};float x[3]={0,0,0},v[3]={0,0,0};float py=0,pv=0;bool init=false;float out[5]={9,9,9,9,9};float cb[2]={0,0};};
bool ModelInst::softUpdate(float dt,float fitS){
  if(!m||lastPose.empty()||dt<=0)return false;const Model& M=*m;if(!soft){soft=std::make_shared<SoftState>();SoftState& S=*soft;const char* nm[5]={"jigChest","jigBelly","jigGlute","corrBicepL","corrBicepR"};for(int i=0;i<5;i++)S.ix[i]=M.morphIndex(nm[i]);
    for(size_t i=0;i<M.nodeName.size();i++){if(M.nodeName[i]=="lowerarm01.L")S.el[0]=(int)i;if(M.nodeName[i]=="lowerarm01.R")S.el[1]=(int)i;}}
  SoftState& S=*soft;if(S.ix[0]<0)return false;dt=std::min(dt,0.05f);
  int hn=M.rootNode();float hy=0;if(hn>=0&&hn<(int)world.size())hy=world[hn].m[13]*fitS;
  if(!S.init){S.init=true;S.py=hy;S.pv=0;}float vy=(hy-S.py)/dt;float ay=std::max(-30.f,std::min(30.f,(vy-S.pv)/dt));S.py=hy;S.pv=vy;
  const float K[3]={260,200,320},C[3]={6,8,7},G[3]={0.40f,0.30f,0.45f};
  for(int i=0;i<3;i++){int sub=2;float h=dt/sub;for(int q=0;q<sub;q++){float a=K[i]*(-G[i]*ay-S.x[i])-C[i]*S.v[i];S.v[i]+=a*h;S.x[i]+=S.v[i]*h;}S.x[i]=std::max(-1.f,std::min(1.f,S.x[i]));}
  for(int sd=0;sd<2;sd++){float f=0;int e=S.el[sd];if(e>=0&&e<(int)lastPose.size()){float w=std::fabs(lastPose[e].r[3]);float ang=2.f*std::acos(std::min(1.f,w));f=std::max(0.f,std::min(1.f,ang/2.1f));}S.cb[sd]+=(f-S.cb[sd])*(1.f-std::exp(-dt*12.f));}
  float val[5]={S.x[0],S.x[1],S.x[2],S.cb[0],S.cb[1]};bool ch=false;
  for(int i=0;i<5;i++)if(S.ix[i]>=0&&std::fabs(val[i]-S.out[i])>0.012f){S.out[i]=val[i];m->morphW[S.ix[i]]=val[i];ch=true;}
  return ch;}
}

namespace sk{
struct HairPhys{bool init=false;Vec3 pp{0,0,0},pv{0,0,0},o{0,0,0},ov{0,0,0};int ih=-1,nk=-1,sp=-1,ua[2]={-1,-1};bool looked=false;};
struct ClothPhys{bool init=false;Vec3 pp[3],pv[3],o[3],ov[3];int nd[3]={-1,-1,-1};bool looked=false;};
void ModelInst::clothStep(const Mat4& w,float dt,Vec3 wind){
  if(!m||world.empty())return;const Model& M=*m;if(!clothP)clothP=std::make_shared<ClothPhys>();ClothPhys& C=*clothP;
  if(!C.looked){C.looked=true;for(size_t i=0;i<M.nodeName.size();i++){const std::string& n=M.nodeName[i];if(n=="root")C.nd[0]=(int)i;else if(n=="lowerleg01.L")C.nd[1]=(int)i;else if(n=="lowerleg01.R")C.nd[2]=(int)i;}}
  if(C.nd[0]<0||C.nd[0]>=(int)world.size())return;dt=std::max(0.001f,std::min(0.05f,dt));cT+=dt;
  auto toW=[&](const Mat4& a){Vec3 p{a.m[12],a.m[13],a.m[14]};return Vec3{w.m[0]*p.x+w.m[4]*p.y+w.m[8]*p.z+w.m[12],w.m[1]*p.x+w.m[5]*p.y+w.m[9]*p.z+w.m[13],w.m[2]*p.x+w.m[6]*p.y+w.m[10]*p.z+w.m[14]};};
  Vec3 c0{w.m[0],w.m[1],w.m[2]},c1{w.m[4],w.m[5],w.m[6]},c2{w.m[8],w.m[9],w.m[10]};float s0=std::max(1e-4f,dot(c0,c0)),s1=std::max(1e-4f,dot(c1,c1)),s2=std::max(1e-4f,dot(c2,c2));
  float t=cT;Vec3 wd=wind+Vec3{std::sin(t*0.8f)*0.5f+std::sin(t*2.1f)*0.2f,0.f,std::cos(t*0.6f)*0.35f+std::sin(t*1.9f)*0.15f}*0.30f;
  for(int k=0;k<3;k++){if(C.nd[k]<0||C.nd[k]>=(int)world.size())continue;Vec3 pw=toW(world[C.nd[k]]);if(!C.init){C.pp[k]=pw;C.pv[k]=Vec3{0,0,0};C.o[k]=Vec3{0,0,0};C.ov[k]=Vec3{0,0,0};}
    Vec3 vel=(pw-C.pp[k])*(1.f/dt);Vec3 acc=(vel-C.pv[k])*(1.f/dt);float al=len(acc);if(al>40.f)acc=acc*(40.f/al);C.pp[k]=pw;C.pv[k]=vel;
    const float K=75.f,Cd=5.2f;int sub=3;float hh=dt/sub;
    for(int q=0;q<sub;q++){Vec3 a=Vec3{-K*C.o[k].x-Cd*C.ov[k].x-acc.x*0.8f+wd.x*K*0.04f,-K*C.o[k].y-Cd*C.ov[k].y-acc.y*0.35f,-K*C.o[k].z-Cd*C.ov[k].z-acc.z*0.8f+wd.z*K*0.04f};C.ov[k]=C.ov[k]+a*hh;C.o[k]=C.o[k]+C.ov[k]*hh;}
    float ol=len(C.o[k]);if(ol>0.12f){C.o[k]=C.o[k]*(0.12f/ol);C.ov[k]=C.ov[k]*0.5f;}
    cS[k][0]=dot(c0,C.o[k])/s0;cS[k][1]=dot(c1,C.o[k])/s1;cS[k][2]=dot(c2,C.o[k])/s2;}
  C.init=true;}
void ModelInst::hairStep(const Mat4& w,float dt,Vec3 wind){
  if(std::getenv("SABAK_HAIRDBG"))std::fprintf(stderr,"[hs] m=%p world=%zu\n",(const void*)m,world.size());
  if(!m||world.empty())return;const Model& M=*m;if(!hairP)hairP=std::make_shared<HairPhys>();HairPhys& H=*hairP;
  if(!H.looked){H.looked=true;for(size_t i=0;i<M.nodeName.size();i++){const std::string& n=M.nodeName[i];if(n=="head")H.ih=(int)i;else if(n=="neck01")H.nk=(int)i;else if(n=="spine02")H.sp=(int)i;else if(n=="upperarm01.L")H.ua[0]=(int)i;else if(n=="upperarm01.R")H.ua[1]=(int)i;}}
  if(std::getenv("SABAK_HAIRDBG"))std::fprintf(stderr,"[hair] ih=%d world=%zu nodes=%zu\n",H.ih,world.size(),M.nodeName.size());
  if(H.ih<0||H.ih>=(int)world.size())return;
  dt=std::max(0.001f,std::min(0.05f,dt));hClock+=dt;
  auto P=[&](int i){const Mat4& a=world[i];return Vec3{a.m[12],a.m[13],a.m[14]};};
  auto toW=[&](Vec3 p){return Vec3{w.m[0]*p.x+w.m[4]*p.y+w.m[8]*p.z+w.m[12],w.m[1]*p.x+w.m[5]*p.y+w.m[9]*p.z+w.m[13],w.m[2]*p.x+w.m[6]*p.y+w.m[10]*p.z+w.m[14]};};
  Vec3 hw=toW(P(H.ih));
  if(!H.init){H.init=true;H.pp=hw;H.pv={0,0,0};H.o={0,0,0};H.ov={0,0,0};}
  Vec3 vel=(hw-H.pp)*(1.f/dt);Vec3 acc=(vel-H.pv)*(1.f/dt);float al=len(acc);if(al>45.f)acc=acc*(45.f/al);H.pp=hw;H.pv=vel;
  if(const char* ew=std::getenv("SABAK_HAIRWIND"))wind=Vec3{(float)std::atof(ew),0.f,0.f};
  float t=hClock;Vec3 wd=wind+Vec3{std::sin(t*0.9f)*0.55f+std::sin(t*2.3f)*0.25f,0.f,std::cos(t*0.7f)*0.4f+std::sin(t*1.7f)*0.2f}*0.35f;
  const float K=110.f,C=7.5f;int sub=3;float h=dt/sub;
  for(int q=0;q<sub;q++){Vec3 a=Vec3{-K*H.o.x-C*H.ov.x-acc.x*0.9f+wd.x*K*0.05f,-K*H.o.y-C*H.ov.y-acc.y*0.5f,-K*H.o.z-C*H.ov.z-acc.z*0.9f+wd.z*K*0.05f};H.ov=H.ov+a*h;H.o=H.o+H.ov*h;}
  float ol=len(H.o);if(ol>0.22f){H.o=H.o*(0.22f/ol);H.ov=H.ov*0.5f;}
  // world offset -> model space (undo entity rotation/scale)
  Vec3 c0{w.m[0],w.m[1],w.m[2]},c1{w.m[4],w.m[5],w.m[6]},c2{w.m[8],w.m[9],w.m[10]};float s0=std::max(1e-4f,dot(c0,c0)),s1=std::max(1e-4f,dot(c1,c1)),s2=std::max(1e-4f,dot(c2,c2));
  Vec3 om{dot(c0,H.o)/s0,dot(c1,H.o)/s1,dot(c2,H.o)/s2};hSway[0]=om.x;hSway[1]=om.y;hSway[2]=om.z;
  // collision spheres (model space): skull, neck, upper back, shoulders
  for(auto& r:hCol)for(float& v:r)v=0;
  Vec3 hp=P(H.ih);hCol[0][0]=hp.x;hCol[0][1]=hp.y+0.085f;hCol[0][2]=hp.z-0.005f;hCol[0][3]=0.108f;
  if(H.nk>=0){Vec3 p=P(H.nk);hCol[1][0]=p.x;hCol[1][1]=p.y+0.02f;hCol[1][2]=p.z;hCol[1][3]=0.062f;}
  if(H.sp>=0){Vec3 p=P(H.sp);hCol[2][0]=p.x;hCol[2][1]=p.y+0.02f;hCol[2][2]=p.z-0.02f;hCol[2][3]=0.165f;}
  for(int s=0;s<2;s++)if(H.ua[s]>=0){Vec3 p=P(H.ua[s]);hCol[3+s][0]=p.x;hCol[3+s][1]=p.y;hCol[3+s][2]=p.z-0.01f;hCol[3+s][3]=0.085f;}
}
}
