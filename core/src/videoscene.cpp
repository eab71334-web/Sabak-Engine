// Video -> scene: takes the tracking file produced by tools/video2scene (people with 17 keypoints, objects with boxes),
// rebuilds every person as an engine character performing the same motion, and places horses/cars/props where they were.
#include "app.h"
#include "model.h"
#include <fstream>
#include <sstream>
#include <cmath>
#include <functional>
#include <map>
#include <array>
namespace sk {
// ---- tiny JSON reader (numbers, strings, arrays, objects) ----
struct JV{char t='n';double n=0;std::string s;std::vector<JV> a;std::vector<std::pair<std::string,JV>> o;
  const JV* get(const char* k)const{for(auto& kv:o)if(kv.first==k)return &kv.second;return nullptr;}
  double num(const char* k,double d=0)const{auto p=get(k);return p&&p->t=='d'?p->n:d;}
  std::string str(const char* k)const{auto p=get(k);return p&&p->t=='s'?p->s:"";}};
static void jws(const char*& p){while(*p==' '||*p=='\n'||*p=='\r'||*p=='\t')p++;}
static bool jparse(const char*& p,JV& v,int depth=0){jws(p);if(depth>12)return false;
  if(*p=='{'){v.t='o';p++;jws(p);if(*p=='}'){p++;return true;}for(;;){jws(p);if(*p!='"')return false;JV k;if(!jparse(p,k,depth+1))return false;jws(p);if(*p!=':')return false;p++;JV x;if(!jparse(p,x,depth+1))return false;v.o.emplace_back(k.s,std::move(x));jws(p);if(*p==','){p++;continue;}if(*p=='}'){p++;return true;}return false;}}
  if(*p=='['){v.t='a';p++;jws(p);if(*p==']'){p++;return true;}for(;;){JV x;if(!jparse(p,x,depth+1))return false;v.a.push_back(std::move(x));jws(p);if(*p==','){p++;continue;}if(*p==']'){p++;return true;}return false;}}
  if(*p=='"'){v.t='s';p++;while(*p&&*p!='"'){if(*p=='\\'&&p[1])p++;v.s+=*p++;}if(*p!='"')return false;p++;return true;}
  if(!std::strncmp(p,"true",4)){v.t='d';v.n=1;p+=4;return true;}if(!std::strncmp(p,"false",5)){v.t='d';v.n=0;p+=5;return true;}if(!std::strncmp(p,"null",4)){v.t='n';p+=4;return true;}
  char* e=nullptr;double d=std::strtod(p,&e);if(e==p)return false;v.t='d';v.n=d;p=e;return true;}

// ---- quaternion helpers (x,y,z,w) ----
typedef std::array<float,4> Q;
static Q qm(const Q& a,const Q& b){return {a[3]*b[0]+a[0]*b[3]+a[1]*b[2]-a[2]*b[1],a[3]*b[1]-a[0]*b[2]+a[1]*b[3]+a[2]*b[0],a[3]*b[2]+a[0]*b[1]-a[1]*b[0]+a[2]*b[3],a[3]*b[3]-a[0]*b[0]-a[1]*b[1]-a[2]*b[2]};}
static Q qc(const Q& a){return {-a[0],-a[1],-a[2],a[3]};}
static Q qn(Q a){float l=std::sqrt(a[0]*a[0]+a[1]*a[1]+a[2]*a[2]+a[3]*a[3]);if(l<1e-8f)return {0,0,0,1};for(float& x:a)x/=l;return a;}
struct V3{float x=0,y=0,z=0;};
static V3 vn(V3 v){float l=std::sqrt(v.x*v.x+v.y*v.y+v.z*v.z);if(l<1e-8f)return {0,1,0};return {v.x/l,v.y/l,v.z/l};}
static float vl(V3 v){return std::sqrt(v.x*v.x+v.y*v.y+v.z*v.z);}
static Q arc(V3 u,V3 v){u=vn(u);v=vn(v);float d=u.x*v.x+u.y*v.y+u.z*v.z;if(d<-0.99999f){V3 ax=std::fabs(u.x)<0.9f?V3{1,0,0}:V3{0,1,0};V3 c{u.y*ax.z-u.z*ax.y,u.z*ax.x-u.x*ax.z,u.x*ax.y-u.y*ax.x};c=vn(c);return {c.x,c.y,c.z,0};}
  return qn({u.y*v.z-u.z*v.y,u.z*v.x-u.x*v.z,u.x*v.y-u.y*v.x,1+d});}
static V3 qrot(const Q& q,V3 v){Q p{v.x,v.y,v.z,0};Q r=qm(qm(q,p),qc(q));return {r[0],r[1],r[2]};}
static Q qy(float a){return {0,std::sin(a*0.5f),0,std::cos(a*0.5f)};}

struct Seg{int a,b;const char* bone;const char* child;int prior;};   // prior: +1 limb prefers pointing forward, -1 backward (knee bends)
int Model::clipFromPose2D(const std::string& name,const std::vector<PoseFrame>& fr,const std::vector<float>& pxPerM,float fps,float imgW,std::vector<float>* yawOut){
  size_t nn=rest.size();if(fr.empty()||nn==0||roleNodeIdx("hips")<0||pxPerM.size()!=fr.size())return -1;
  // rest-pose world positions / rotations
  std::vector<Q> rw(nn);std::vector<V3> rp(nn);std::vector<char> dn(nn,0);std::function<void(int)> go=[&](int i){if(dn[i])return;int pa=parent[i];Q l{rest[i].r[0],rest[i].r[1],rest[i].r[2],rest[i].r[3]};
    if(pa>=0){go(pa);rw[i]=qm(rw[pa],l);V3 t=qrot(rw[pa],{rest[i].t.x*rest[pa].s.x,rest[i].t.y*rest[pa].s.y,rest[i].t.z*rest[pa].s.z});rp[i]={rp[pa].x+t.x,rp[pa].y+t.y,rp[pa].z+t.z};}else{rw[i]=l;rp[i]={rest[i].t.x,rest[i].t.y,rest[i].t.z};}dn[i]=1;};
  for(size_t i=0;i<nn;i++)go((int)i);
  auto R=[&](const char* r){return roleNodeIdx(r);};
  static const Seg segs[]={{5,7,"uparmL","loarmL",1},{7,9,"loarmL","handL",1},{6,8,"uparmR","loarmR",1},{8,10,"loarmR","handR",1},
                           {11,13,"uplegL","loleg"/*placeholder*/,1},{13,15,"loleg","footL",-1},{12,14,"uplegR","loleg",1},{14,16,"loleg","footR",-1}};
  struct Bn{int node,child,a,b,prior;float len;};std::vector<Bn> bones;
  auto add=[&](const char* nb,const char* nc,int a,int b,int pr){int n=R(nb),c=R(nc);if(n<0||c<0)return;V3 d{rp[c].x-rp[n].x,rp[c].y-rp[n].y,rp[c].z-rp[n].z};bones.push_back({n,c,a,b,pr,std::sqrt(d.x*d.x+d.y*d.y+d.z*d.z)});};
  (void)segs;
  add("uparmL","loarmL",5,7,1);add("loarmL","handL",7,9,1);add("uparmR","loarmR",6,8,1);add("loarmR","handR",8,10,1);
  add("uplegL","lolegL",11,13,1);add("lolegL","footL",13,15,-1);add("uplegR","lolegR",12,14,1);add("lolegR","footR",14,16,-1);
  int hips=R("hips"),neck=R("neck");if(hips<0||neck<0)return -1;
  float torsoLen=std::sqrt(std::pow(rp[neck].x-rp[hips].x,2)+std::pow(rp[neck].y-rp[hips].y,2)+std::pow(rp[neck].z-rp[hips].z,2));
  float shW=0;{int l=R("uparmL"),r=R("uparmR");if(l>=0&&r>=0)shW=std::sqrt(std::pow(rp[l].x-rp[r].x,2)+std::pow(rp[l].z-rp[r].z,2));if(shW<0.05f)shW=0.36f/std::max(1e-3f,fit);}
  int nf=(int)fr.size();Anim out;out.name=name;out.dur=std::max(0.1f,(nf-1)/fps);std::vector<AnimChannel> cr(nn),ct(nn);for(size_t i=0;i<nn;i++){cr[i].node=ct[i].node=(int)i;cr[i].path=1;ct[i].path=0;}
  std::vector<Q> prevQ(nn,Q{0,0,0,1});bool hasPrev=false;std::vector<V3> lastDir(bones.size(),V3{0,-1,0});float yawPrev=0,sgnPrev=1;
  std::vector<std::array<float,4>> p3S(17);bool p3Init=false;std::vector<std::array<float,3>> kp(17);std::vector<std::array<float,3>> kpS(17);bool kpInit=false;
  if(yawOut)yawOut->assign(nf,0.f);
  for(int f=0;f<nf;f++){
    for(int j=0;j<17;j++){kp[j]={fr[f].k[j][0],fr[f].k[j][1],fr[f].k[j][2]};}
    if(!kpInit){kpS=kp;kpInit=true;}else for(int j=0;j<17;j++){if(kp[j][2]<0.2f)continue;float a=kpS[j][2]<0.2f?1.f:0.62f;kpS[j][0]+=(kp[j][0]-kpS[j][0])*a;kpS[j][1]+=(kp[j][1]-kpS[j][1])*a;kpS[j][2]=kp[j][2];}
    bool h3=fr[f].has3;
    if(h3){if(!p3Init){for(int j=0;j<17;j++)for(int c=0;c<4;c++)p3S[j][c]=fr[f].p3[j][c];p3Init=true;}else for(int j=0;j<17;j++){if(fr[f].p3[j][3]<0.3f)continue;for(int c=0;c<3;c++)p3S[j][c]+=(fr[f].p3[j][c]-p3S[j][c])*0.6f;p3S[j][3]=fr[f].p3[j][3];}}
    float s=std::max(20.f,pxPerM[f]),sr=s*fit;   // px per metre / px per raw model unit
    auto X=[&](int j){return kpS[j][0];};auto Yp=[&](int j){return -kpS[j][1];};auto ok=[&](int j){return kpS[j][2]>0.25f;};
    // facing (yaw) from the shoulder line; front/back + left/right ambiguity resolved with the nose position and the previous frame
    float yaw=yawPrev;if(ok(5)&&ok(6)){float ax=(X(5)-X(6))/sr/shW;ax=std::max(-1.f,std::min(1.f,ax));float th=std::acos(ax);   // 0 = facing camera, pi = back to camera
      float sg=sgnPrev;if(ok(0)){float mid=(X(5)+X(6))*0.5f;float d=X(0)-mid;if(std::fabs(d)>0.03f*sr*shW)sg=d>0?1.f:-1.f;}
      yaw=sg*th;sgnPrev=sg;}
    if(h3&&p3S[5][3]>0.4f&&p3S[6][3]>0.4f){float sx3=p3S[5][0]-p3S[6][0],sz3=p3S[5][2]-p3S[6][2];if(std::fabs(sx3)+std::fabs(sz3)>0.05f)yaw=std::atan2(-sz3,sx3);}
    yawPrev=yaw;if(yawOut)(*yawOut)[f]=yaw*57.29578f;
    // joint directions in camera space (x right, y up, z toward camera), then into the character frame
    V3 fwd{std::sin(yaw),0,std::cos(yaw)};
    auto limb=[&](int a,int b,float L,int prior,V3& prev)->V3{
      if(h3&&p3S[a][3]>0.35f&&p3S[b][3]>0.35f){V3 d{p3S[b][0]-p3S[a][0],p3S[b][1]-p3S[a][1],p3S[b][2]-p3S[a][2]};if(vl(d)>1e-4f){d=vn(d);V3 loc=qrot(qy(-yaw),d);loc={prev.x*0.3f+loc.x*0.7f,prev.y*0.3f+loc.y*0.7f,prev.z*0.3f+loc.z*0.7f};loc=vn(loc);prev=loc;return loc;}}
      if(!ok(a)||!ok(b))return prev;float Lm=L*fit;V3 v{(X(b)-X(a))/s,(Yp(b)-Yp(a))/s,0};float l=std::sqrt(v.x*v.x+v.y*v.y);float dz=std::sqrt(std::max(0.f,Lm*Lm-l*l));
      V3 p1{v.x,v.y,dz},p2{v.x,v.y,-dz};float d1=(p1.x*fwd.x+p1.z*fwd.z)*prior,d2=(p2.x*fwd.x+p2.z*fwd.z)*prior;V3 d=d1>=d2?p1:p2;d=vn(d);
      V3 loc=qrot(qy(-yaw),d);   // character-local direction
      loc={prev.x*0.35f+loc.x*0.65f,prev.y*0.35f+loc.y*0.65f,prev.z*0.35f+loc.z*0.65f};loc=vn(loc);prev=loc;return loc;};
    std::vector<Q> dq(nn);std::vector<char> done(nn,0);std::vector<V3> dirOf(nn);std::vector<char> has(nn,0);
    for(size_t bi=0;bi<bones.size();bi++){const Bn& b=bones[bi];dirOf[b.node]=limb(b.a,b.b,b.len,b.prior,lastDir[bi]);has[b.node]=1;}
    // torso: hips -> neck direction
    V3 tdir{0,1,0};bool t3=false;
    if(h3&&p3S[11][3]>0.35f&&p3S[12][3]>0.35f&&p3S[5][3]>0.35f&&p3S[6][3]>0.35f){V3 d{(p3S[5][0]+p3S[6][0]-p3S[11][0]-p3S[12][0])*0.5f,(p3S[5][1]+p3S[6][1]-p3S[11][1]-p3S[12][1])*0.5f,(p3S[5][2]+p3S[6][2]-p3S[11][2]-p3S[12][2])*0.5f};if(vl(d)>1e-4f){tdir=vn(qrot(qy(-yaw),vn(d)));t3=true;}}
    if(!t3&&ok(11)&&ok(12)&&ok(5)&&ok(6)){float hx=(X(11)+X(12))*0.5f,hy=(Yp(11)+Yp(12))*0.5f,sx=(X(5)+X(6))*0.5f,sy=(Yp(5)+Yp(6))*0.5f;V3 v{(sx-hx)/s,(sy-hy)/s,0};float l=std::sqrt(v.x*v.x+v.y*v.y);float Lm=torsoLen*fit;float dz=std::sqrt(std::max(0.f,Lm*Lm-l*l));V3 d{v.x,v.y,dz*(v.y>0?0.6f:0.6f)};d=vn(d);d.z=std::fabs(d.z);d=vn(d);d=qrot(qy(-yaw),{d.x,d.y,(fwd.z>=0?1.f:1.f)*d.z*0.0f+d.z});tdir=vn(d);}
    dirOf[hips]=tdir;has[hips]=1;
    // bone with its child direction -> desired world(local-frame) rotation; others inherit the rest relation to their parent
    std::vector<TRS> o=rest;std::function<void(int)> solve=[&](int i){if(done[i])return;int pa=parent[i];Q pq{0,0,0,1};if(pa>=0){solve(pa);pq=dq[pa];}
      Q l{rest[i].r[0],rest[i].r[1],rest[i].r[2],rest[i].r[3]};
      if(has[i]){int ch=-1;if(i==hips)ch=neck;else for(auto& b:bones)if(b.node==i)ch=b.child;V3 rd{rp[ch].x-rp[i].x,rp[ch].y-rp[i].y,rp[ch].z-rp[i].z};dq[i]=qm(arc(rd,dirOf[i]),rw[i]);}
      else dq[i]=qm(pq,l);
      Q loc=qm(qc(pq),dq[i]);if(hasPrev){float d=loc[0]*prevQ[i][0]+loc[1]*prevQ[i][1]+loc[2]*prevQ[i][2]+loc[3]*prevQ[i][3];if(d<0)for(float& x:loc)x=-x;
        if(has[i]){for(int k=0;k<4;k++)loc[k]=prevQ[i][k]*0.25f+loc[k]*0.75f;loc=qn(loc);}}
      prevQ[i]=loc;for(int k=0;k<4;k++)o[i].r[k]=loc[k];done[i]=1;};
    for(size_t i=0;i<nn;i++)solve((int)i);hasPrev=true;
    // keep the lower foot on the ground
    float hy=rp[hips].y;{float best=-1e9f;for(const char* fn:{"footL","footR"}){int ft=R(fn);int ul=R(fn[4]=='L'?"uplegL":"uplegR"),ll=R(fn[4]=='L'?"lolegL":"lolegR");if(ft<0||ul<0||ll<0)continue;
        V3 off{rp[ul].x-rp[hips].x,rp[ul].y-rp[hips].y,rp[ul].z-rp[hips].z};Q rh=qm(dq[hips],qc(rw[hips]));V3 ro=qrot(rh,off);
        float L1=0,L2=0;for(auto& b:bones){if(b.node==ul)L1=b.len;if(b.node==ll)L2=b.len;}float relY=ro.y+L1*dirOf[ul].y+L2*dirOf[ll].y;float need=rp[ft].y-relY;best=std::max(best,need);}
      if(best>-1e8f)hy=best;}
    o[hips].t=Vec3{rest[hips].t.x,rest[hips].t.y+(hy-rp[hips].y),rest[hips].t.z};
    float t=f/fps;for(size_t i=0;i<nn;i++){cr[i].t.push_back(t);ct[i].t.push_back(t);cr[i].v.insert(cr[i].v.end(),{o[i].r[0],o[i].r[1],o[i].r[2],o[i].r[3]});ct[i].v.insert(ct[i].v.end(),{o[i].t.x,o[i].t.y,o[i].t.z});}
  }
  for(size_t i=0;i<nn;i++){out.ch.push_back(std::move(ct[i]));out.ch.push_back(std::move(cr[i]));}
  ClipDef d;d.name=uniqueClipName(name);d.dur=out.dur;d.raw=true;d.loop=true;clips.push_back(d);rawData.resize(clips.size());rawData.back()=out;bakeClip((int)clips.size()-1);return (int)clips.size()-1;}

// ---- scene builder ----
bool App::importVideoScene(const std::string& jsonPath){
  std::ifstream f(jsonPath);if(!f){toast("Scene file not found");return false;}std::stringstream ss;ss<<f.rdbuf();std::string txt=ss.str();const char* p=txt.c_str();JV root;if(!jparse(p,root)||root.t!='o'){toast("Bad scene file");return false;}
  float fps=(float)root.num("fps",30),W=(float)root.num("width",1280),H=(float)root.num("height",720);const JV* tr=root.get("tracks");if(!tr||tr->t!='a'||fps<1||W<16||H<16){toast("Scene has no tracks");return false;}
  float fov=1.0f;float fpx=(H*0.5f)/std::tan(fov*0.5f);float camH=vsCamH_;
  scene_=Scene();scene_.buildTemplate(2);vsCam_=true;vsFov_=fov;vsT_=0;float maxDur=0;int people=0,objs=0,faceHeroes=0;
  auto zOf=[&](float yFoot,float hpx)->float{float dy=yFoot-H*0.5f;if(dy>H*0.02f)return std::min(60.f,std::max(1.2f,fpx*camH/dy));return std::min(60.f,std::max(1.2f,fpx*1.7f/std::max(10.f,hpx)));};
  for(const JV& t:tr->a){std::string cls=t.str("cls");int id=(int)t.num("id");int f0=(int)t.num("f0");const JV* bx=t.get("boxes");const JV* kps=t.get("kps");const JV* k3=t.get("kp3");if(!bx||bx->a.size()<2)continue;int n=(int)bx->a.size();
    std::vector<float> Z(n),cx(n),xw(n);float zs=0;
    for(int k=0;k<n;k++){const JV& b=bx->a[k];float x1=(float)b.a[0].n,y1=(float)b.a[1].n,x2=(float)b.a[2].n,y2=(float)b.a[3].n;float z=zOf(y2,y2-y1);zs=k?zs+(z-zs)*0.2f:z;Z[k]=zs;cx[k]=(x1+x2)*0.5f;xw[k]=(cx[k]-W*0.5f)/fpx*zs;}
    int T=std::max((int)root.num("frames",0),f0+n);float dur=T/fps;maxDur=std::max(maxDur,dur);auto ix=[&](int k){return std::max(0,std::min(n-1,k-f0));};auto inR=[&](int k){return k>=f0&&k<f0+n;};
    if(cls=="person"&&kps&&(int)kps->a.size()==n){std::string an="gen:student:"+std::to_string(id%6);{const JV* fc0=t.get("face");if(fc0&&faceHeroes<1&&(int)fc0->a.size()==n){an="gen:hero";faceHeroes++;}}Model* m=modelFor(an);if(!m)continue;
      std::vector<Model::PoseFrame> fr(T);std::vector<float> sc(T);for(int k=0;k<T;k++){int q=ix(k);for(int j=0;j<17;j++)for(int c=0;c<3;c++)fr[k].k[j][c]=(float)kps->a[q].a[j].a[c].n;if(k3&&(int)k3->a.size()==n)for(int j=0;j<17;j++)for(int c=0;c<4;c++)fr[k].p3[j][c]=(float)k3->a[q].a[j].a[c].n,fr[k].has3=true;sc[k]=fpx/Z[q];}
      std::vector<float> yaw;int ci=m->clipFromPose2D("vid_"+std::to_string(id),fr,sc,fps,W,&yaw);if(ci<0)continue;
      auto& en=scene_.add(P_MODEL,"Person "+std::to_string(id));en.asset=an;en.anim=m->clips[ci].name;en.footIK=false;
      for(int k=0;k<T;k++){int q=ix(k);PathKey pk;pk.t=k/fps;pk.pos={xw[q],inR(k)?0.f:-500.f,-Z[q]};pk.yaw=yaw[k];en.path.push_back(pk);}en.pathDur=dur;en.pos=en.path[0].pos;en.rot.y=en.path[0].yaw;
      if(const JV* fc=t.get("face")){if((int)fc->a.size()==n){en.faceTrack.resize(T);for(int k=0;k<T;k++){for(auto& kvp:fc->a[ix(k)].o)en.faceTrack[k].push_back({kvp.first,(float)kvp.second.n});}}}
      people++;continue;}
    if(cls=="person")continue;
    // objects: animals -> horse model, vehicles -> car model, everything else -> a box of the same size
    std::string as;bool animal=cls=="horse"||cls=="cow"||cls=="sheep"||cls=="dog"||cls=="cat"||cls=="zebra"||cls=="giraffe"||cls=="elephant"||cls=="bear";bool veh=cls=="car"||cls=="truck"||cls=="bus";
    if(animal)as="gen:horse";else if(veh)as="gen:car";
    auto& en=scene_.add(as.empty()?P_BOX:P_MODEL,cls+" "+std::to_string(id));float hM=0,wM=0;
    {const JV& b=bx->a[n/2];float x1=(float)b.a[0].n,y1=(float)b.a[1].n,x2=(float)b.a[2].n,y2=(float)b.a[3].n;hM=(y2-y1)/(fpx/Z[n/2]);wM=(x2-x1)/(fpx/Z[n/2]);}
    if(!as.empty()){en.asset=as;Model* m=modelFor(as);float mh=m&&m->height>0.1f?m->height:1.5f;float sc=animal?(cls=="dog"||cls=="cat"?0.5f:hM/mh):hM/mh;sc=std::max(0.2f,std::min(6.f,sc));en.scale={sc,sc,sc};if(animal&&m&&m->animIndex("walk")>=0)en.anim="walk";}
    else{hM=std::min(hM,3.f);wM=std::min(wM,3.f);en.scale={std::max(0.1f,wM),std::max(0.1f,hM),std::max(0.1f,wM*0.8f)};en.color=Col::hex(0x8a8f99);}
    float yawP=0;for(int k=0;k<T;k++){int q=ix(k);int k0=std::max(0,q-4),k1=std::min(n-1,q+4);float vx=xw[k1]-xw[k0],vz=-(Z[k1]-Z[k0]);float sp=std::sqrt(vx*vx+vz*vz)/std::max(1e-3f,(k1-k0)/fps);if(sp>0.4f)yawP=std::atan2(vx,vz)*57.29578f;PathKey pk;pk.t=k/fps;pk.pos={xw[q],inR(k)?(as.empty()?hM*0.5f:0.f):-500.f,-Z[q]};pk.yaw=yawP;en.path.push_back(pk);}
    en.pathDur=dur;en.pos=en.path[0].pos;en.rot.y=en.path[0].yaw;objs++;}
  toast("Scene: "+std::to_string(people)+" people, "+std::to_string(objs)+" objects");return people+objs>0;}
}
