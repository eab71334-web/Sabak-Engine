// Sabak Core - realistic human generator: deforms the CC0 MakeHuman base mesh (assets/human.bin) with macro + detail targets, skins it, adds eyes/brows/hair/clothes.
#include <cmath>
#include <cstring>
#include <fstream>
#include <algorithm>
#include <map>
#include <set>
#include <array>
#include "model.h"
#include "stb_image.h"
#include <fstream>
namespace sk {
const HumanSlider kHumanSliders[24]={
 {"Head width","head/head-scale-horiz","decr","incr",false},{"Head depth","head/head-scale-depth","decr","incr",false},{"Head height","head/head-scale-vert","decr","incr",false},
 {"Chin width","chin/chin-width","decr","incr",false},{"Chin forward","chin/chin-prominent","decr","incr",false},{"Chin height","chin/chin-height","decr","incr",false},
 {"Nose size","nose/nose-volume","decr","incr",false},{"Nose width","nose/nose-width1","decr","incr",false},{"Nose length","nose/nose-scale-vert","decr","incr",false},{"Nose bridge","nose/nose-hump","decr","incr",false},
 {"Eye size","eyes/%-eye-scale","decr","incr",true},{"Eye height","eyes/%-eye-height1","decr","incr",true},{"Eye distance","eyes/%-eye-trans","in","out",true},
 {"Upper lip","mouth/mouth-upperlip-volume","decr","incr",false},{"Lower lip","mouth/mouth-lowerlip-volume","decr","incr",false},{"Mouth width","mouth/mouth-scale-horiz","decr","incr",false},
 {"Ear size","ears/%-ear-scale","decr","incr",true},{"Cheek bones","cheek/%-cheek-bones","decr","incr",true},{"Cheek volume","cheek/%-cheek-volume","decr","incr",true},
 {"Forehead","forehead/forehead-scale-vert","decr","incr",false},{"Neck width","neck/neck-scale-horiz","decr","incr",false},{"Chest","torso/torso-muscle-pectoral","decr","incr",false},
 {"V-shape","torso/torso-vshape","decr","incr",false},{"Belly","stomach/stomach-pregnant","decr","incr",false}};
namespace {
struct Tgt{float sc=0;std::vector<uint16_t> i;std::vector<int16_t> d;};
struct HBone{std::string name;int parent;std::vector<uint32_t> head,tail;};
struct HData{bool ok=false;uint32_t nV=0;std::vector<float> base;std::vector<uint32_t> oOrig;std::vector<float> oUV;std::vector<uint32_t> idx;std::vector<HBone> bones;std::vector<unsigned char> wj,ww;std::map<std::string,Tgt> T;};
HData& hd(){static HData d;static bool tried=false;if(tried)return d;tried=true;
  std::ifstream f(g_assetDir+"/human.bin",std::ios::binary);if(!f)return d;std::string buf((std::istreambuf_iterator<char>(f)),std::istreambuf_iterator<char>());size_t p=0;
  auto rd=[&](void* dst,size_t n){if(p+n>buf.size()){p=buf.size();return;}std::memcpy(dst,buf.data()+p,n);p+=n;};
  auto u32=[&](){uint32_t v=0;rd(&v,4);return v;};auto str=[&](){unsigned char l=0;rd(&l,1);std::string s(l,' ');if(l)rd(&s[0],l);return s;};
  char mg[4];rd(mg,4);if(std::memcmp(mg,"SKHM",4))return d;u32();d.nV=u32();d.base.resize(d.nV*3);rd(d.base.data(),d.nV*12);
  uint32_t no=u32();d.oOrig.resize(no);d.oUV.resize(no*2);for(uint32_t i=0;i<no;i++){d.oOrig[i]=u32();rd(&d.oUV[i*2],8);}
  uint32_t ni=u32();d.idx.resize(ni);rd(d.idx.data(),ni*4);
  uint32_t nb=u32();d.bones.resize(nb);for(auto& b:d.bones){b.name=str();int16_t pa;rd(&pa,2);b.parent=pa;uint32_t n=u32();b.head.resize(n);rd(b.head.data(),n*4);n=u32();b.tail.resize(n);rd(b.tail.data(),n*4);}
  d.wj.resize(13380*4);d.ww.resize(13380*4);for(int v=0;v<13380;v++){rd(&d.wj[v*4],4);rd(&d.ww[v*4],4);}
  uint32_t nt=u32();for(uint32_t t=0;t<nt;t++){std::string n=str();Tgt g;uint32_t c=u32();rd(&g.sc,4);g.i.resize(c);g.d.resize(c*3);for(uint32_t k=0;k<c;k++){rd(&g.i[k],2);rd(&g.d[k*3],6);}d.T[n]=std::move(g);}
  d.ok=p<=buf.size()&&!d.bones.empty();return d;}
void applyT(const HData& d,std::vector<float>& pos,const std::string& n,float w){if(w<1e-4f)return;auto it=d.T.find(n);if(it==d.T.end())return;const Tgt& t=it->second;float k=t.sc/32767.f*w;for(size_t e=0;e<t.i.size();e++){size_t v=t.i[e];pos[v*3]+=t.d[e*3]*k;pos[v*3+1]+=t.d[e*3+1]*k;pos[v*3+2]+=t.d[e*3+2]*k;}}
void applySlider(const HData& d,std::vector<float>& pos,const HumanSlider& s,float v){float w=(v-0.5f)*2.f;if(std::fabs(w)<1e-3f)return;const char* sides[2]={"l","r"};
  for(int sd=0;sd<(s.sym?2:1);sd++){std::string base=s.pat;size_t q=base.find('%');if(q!=std::string::npos)base.replace(q,1,sides[sd]);applyT(d,pos,base+"-"+(w<0?s.neg:s.pos),std::fabs(w));}}
struct Mb{std::vector<SkinVertex> v;std::vector<uint32_t> idx;};
}

// ---- one level of Loop subdivision on a skinned prim (positions, morph deltas, UVs, skin weights, vertex colours). UV seams stay crack-free by smoothing on position-welded topology.
static void subdividePrim(ModelPrim& mp){
  size_t nv=mp.cv.size();if(nv==0||mp.ci.size()<3)return;
  std::vector<int> mk;for(size_t k=0;k<mp.md.size();k++)if(mp.md[k].size()==nv*3)mk.push_back((int)k);
  const int T=3*(1+(int)mk.size());
  std::vector<float> tab(nv*T);for(size_t i=0;i<nv;i++){float* t=&tab[i*T];t[0]=mp.cv[i].p[0];t[1]=mp.cv[i].p[1];t[2]=mp.cv[i].p[2];for(size_t q=0;q<mk.size();q++)for(int c=0;c<3;c++)t[3+q*3+c]=mp.md[mk[q]][i*3+c];}
  std::map<std::array<int,3>,int> wm;std::vector<int> W(nv),rep;for(size_t i=0;i<nv;i++){std::array<int,3> k={(int)std::lround(mp.cv[i].p[0]*10000),(int)std::lround(mp.cv[i].p[1]*10000),(int)std::lround(mp.cv[i].p[2]*10000)};auto it=wm.find(k);if(it==wm.end()){it=wm.emplace(k,(int)rep.size()).first;rep.push_back((int)i);}W[i]=it->second;}
  size_t nw=rep.size();
  struct E{int cnt=0;int opp[2]={-1,-1};};std::map<std::pair<int,int>,E> em;std::vector<std::set<int>> nb(nw);
  for(size_t t=0;t+2<mp.ci.size();t+=3){int w[3]={W[mp.ci[t]],W[mp.ci[t+1]],W[mp.ci[t+2]]};for(int e=0;e<3;e++){int a=w[e],b=w[(e+1)%3],c=w[(e+2)%3];if(a==b)continue;auto key=std::make_pair(std::min(a,b),std::max(a,b));E& ed=em[key];if(ed.cnt<2)ed.opp[ed.cnt]=c;ed.cnt++;nb[a].insert(b);nb[b].insert(a);}}
  std::vector<char> bd(nw,0);std::vector<std::vector<int>> bn(nw);for(auto& kv:em)if(kv.second.cnt==1){bd[kv.first.first]=bd[kv.first.second]=1;bn[kv.first.first].push_back(kv.first.second);bn[kv.first.second].push_back(kv.first.first);}
  // new table for old (welded) vertices
  std::vector<float> ot(nw*T);for(size_t w=0;w<nw;w++){const float* P=&tab[(size_t)rep[w]*T];float* O=&ot[w*T];int n=(int)nb[w].size();
    if(bd[w]&&bn[w].size()==2){const float* A=&tab[(size_t)rep[bn[w][0]]*T];const float* B=&tab[(size_t)rep[bn[w][1]]*T];for(int c=0;c<T;c++)O[c]=0.75f*P[c]+0.125f*(A[c]+B[c]);}
    else if(bd[w]||n<3){for(int c=0;c<T;c++)O[c]=P[c];}
    else{float beta=n==3?3.f/16.f:3.f/(8.f*n);for(int c=0;c<T;c++)O[c]=(1-n*beta)*P[c];for(int q:nb[w]){const float* A=&tab[(size_t)rep[q]*T];for(int c=0;c<T;c++)O[c]+=beta*A[c];}}}
  // edge values
  std::map<std::pair<int,int>,std::vector<float>> ev;for(auto& kv:em){const float* A=&tab[(size_t)rep[kv.first.first]*T];const float* B=&tab[(size_t)rep[kv.first.second]*T];std::vector<float> v(T);
    if(kv.second.cnt==2&&kv.second.opp[0]>=0&&kv.second.opp[1]>=0){const float* C=&tab[(size_t)rep[kv.second.opp[0]]*T];const float* D=&tab[(size_t)rep[kv.second.opp[1]]*T];for(int c=0;c<T;c++)v[c]=0.375f*(A[c]+B[c])+0.125f*(C[c]+D[c]);}
    else for(int c=0;c<T;c++)v[c]=0.5f*(A[c]+B[c]);ev[kv.first]=std::move(v);}
  std::vector<SkinVertex> nvv;std::vector<float> ntab;nvv.reserve(nv*4);ntab.reserve(nv*4*T);
  for(size_t i=0;i<nv;i++){nvv.push_back(mp.cv[i]);const float* O=&ot[(size_t)W[i]*T];ntab.insert(ntab.end(),O,O+T);}
  std::map<std::pair<uint32_t,uint32_t>,uint32_t> mid;
  auto midpoint=[&](uint32_t a,uint32_t b)->uint32_t{auto key=std::make_pair(std::min(a,b),std::max(a,b));auto it=mid.find(key);if(it!=mid.end())return it->second;
    const SkinVertex& A=mp.cv[a];const SkinVertex& B=mp.cv[b];SkinVertex m=A;for(int c=0;c<2;c++)m.uv[c]=0.5f*(A.uv[c]+B.uv[c]);for(int c=0;c<4;c++)m.c[c]=(unsigned char)((A.c[c]+B.c[c])/2);
    std::map<int,float> ws;for(int k=0;k<4;k++){if(A.w[k]>0)ws[A.j[k]]+=0.5f*A.w[k];if(B.w[k]>0)ws[B.j[k]]+=0.5f*B.w[k];}std::vector<std::pair<float,int>> sv;for(auto& q:ws)sv.push_back({q.second,q.first});std::sort(sv.begin(),sv.end(),[](const std::pair<float,int>& x,const std::pair<float,int>& y){return x.first>y.first;});
    float sum=0;for(size_t k=0;k<sv.size()&&k<4;k++)sum+=sv[k].first;for(int k=0;k<4;k++){if(k<(int)sv.size()&&sum>0){m.j[k]=(unsigned char)sv[k].second;m.w[k]=sv[k].first/sum;}else{m.j[k]=m.j[0];m.w[k]=0;}}
    const std::vector<float>& e=ev[std::make_pair(std::min(W[a],W[b]),std::max(W[a],W[b]))];if(e.empty()){m.p[0]=0.5f*(A.p[0]+B.p[0]);m.p[1]=0.5f*(A.p[1]+B.p[1]);m.p[2]=0.5f*(A.p[2]+B.p[2]);ntab.insert(ntab.end(),T,0.f);for(int c=0;c<3;c++)ntab[ntab.size()-T+c]=m.p[c];}else ntab.insert(ntab.end(),e.begin(),e.end());
    uint32_t id=(uint32_t)nvv.size();nvv.push_back(m);mid[key]=id;return id;};
  std::vector<uint32_t> ni;ni.reserve(mp.ci.size()*4);
  for(size_t t=0;t+2<mp.ci.size();t+=3){uint32_t a=mp.ci[t],b=mp.ci[t+1],c=mp.ci[t+2];uint32_t ab=midpoint(a,b),bc=midpoint(b,c),ca=midpoint(c,a);
    ni.insert(ni.end(),{a,ab,ca,b,bc,ab,c,ca,bc,ab,bc,ca});}
  size_t n2=nvv.size();for(size_t i=0;i<n2;i++){const float* t=&ntab[i*T];nvv[i].p[0]=t[0];nvv[i].p[1]=t[1];nvv[i].p[2]=t[2];}
  for(size_t q=0;q<mk.size();q++){std::vector<float>& m=mp.md[mk[q]];m.assign(n2*3,0.f);for(size_t i=0;i<n2;i++)for(int c=0;c<3;c++)m[i*3+c]=ntab[i*T+3+q*3+c];}
  // welded smooth normals
  {std::map<std::array<int,3>,int> wk;std::vector<int> ww(n2);std::vector<Vec3> acc;for(size_t i=0;i<n2;i++){std::array<int,3> k={(int)std::lround(nvv[i].p[0]*10000),(int)std::lround(nvv[i].p[1]*10000),(int)std::lround(nvv[i].p[2]*10000)};auto it=wk.find(k);if(it==wk.end()){it=wk.emplace(k,(int)acc.size()).first;acc.push_back(Vec3{0,0,0});}ww[i]=it->second;}
   for(size_t t=0;t+2<ni.size();t+=3){auto P=[&](uint32_t k){return Vec3{nvv[k].p[0],nvv[k].p[1],nvv[k].p[2]};};Vec3 a=P(ni[t]),b=P(ni[t+1]),c=P(ni[t+2]);Vec3 e1=b-a,e2=c-a;Vec3 f{e1.y*e2.z-e1.z*e2.y,e1.z*e2.x-e1.x*e2.z,e1.x*e2.y-e1.y*e2.x};for(int k=0;k<3;k++)acc[ww[ni[t+k]]]=acc[ww[ni[t+k]]]+f;}
   for(size_t i=0;i<n2;i++){Vec3 n=acc[ww[i]];float l=std::sqrt(n.x*n.x+n.y*n.y+n.z*n.z);if(l<1e-12f){nvv[i].n[0]=0;nvv[i].n[1]=1;nvv[i].n[2]=0;}else{nvv[i].n[0]=n.x/l;nvv[i].n[1]=n.y/l;nvv[i].n[2]=n.z/l;}}}
  mp.cv=std::move(nvv);mp.ci=std::move(ni);}

const FaceSl kFaceSl[]={
 {"Brow ridge","forehead/forehead-nubian-incr","forehead/forehead-nubian-decr"},{"Forehead height","forehead/forehead-scale-vert-incr","forehead/forehead-scale-vert-decr"},{"Temples","forehead/forehead-temple-incr","forehead/forehead-temple-decr"},{"Forehead tilt","forehead/forehead-trans-forward","forehead/forehead-trans-backward"},{"Face shape (rect/round)","head/head-rectangular","head/head-round"},
 {"Face leanness","head/head-fat-decr","head/head-fat-incr"},{"Face age","head/head-age-incr","head/head-age-decr"},{"Face length","head/head-scale-vert-incr","head/head-scale-vert-decr"},{"Eye depth (deep-set)","eyes/%-eye-push1-in","eyes/%-eye-push1-out"},{"Eye bags","eyes/%-eye-bag-incr","eyes/%-eye-bag-decr"},
 {"Eyelid fold","eyes/%-eye-eyefold-down","eyes/%-eye-eyefold-up"},{"Eye size","eyes/%-eye-scale-incr","eyes/%-eye-scale-decr"},{"Eye corner tilt","eyes/%-eye-corner1-up","eyes/%-eye-corner1-down"},{"Eye opening","eyes/%-eye-height1-incr","eyes/%-eye-height1-decr"},{"Eye spacing","eyes/%-eye-trans-out","eyes/%-eye-trans-in"},
 {"Nose hump","nose/nose-hump-incr","nose/nose-hump-decr"},{"Nose straightness (Greek)","nose/nose-greek-incr","nose/nose-greek-decr"},{"Nose tip","nose/nose-point-up","nose/nose-point-down"},{"Nose width","nose/nose-scale-horiz-incr","nose/nose-scale-horiz-decr"},{"Nostril width","nose/nose-nostrils-width-incr","nose/nose-nostrils-width-decr"},
 {"Nose base","nose/nose-base-up","nose/nose-base-down"},{"Nose length","nose/nose-scale-vert-incr","nose/nose-scale-vert-decr"},{"Nose depth","nose/nose-scale-depth-incr","nose/nose-scale-depth-decr"},{"Upper lip volume","mouth/mouth-upperlip-volume-incr","mouth/mouth-upperlip-volume-decr"},{"Lower lip volume","mouth/mouth-lowerlip-volume-incr","mouth/mouth-lowerlip-volume-decr"},
 {"Mouth width","mouth/mouth-scale-horiz-incr","mouth/mouth-scale-horiz-decr"},{"Mouth corners","mouth/mouth-angles-up","mouth/mouth-angles-down"},{"Cupid's bow","mouth/mouth-cupidsbow-incr","mouth/mouth-cupidsbow-decr"},{"Philtrum","mouth/mouth-philtrum-volume-incr","mouth/mouth-philtrum-volume-decr"},{"Mouth height","mouth/mouth-trans-up","mouth/mouth-trans-down"},
 {"Chin bone","chin/chin-bones-incr","chin/chin-bones-decr"},{"Chin cleft","chin/chin-cleft-incr","chin/chin-cleft-decr"},{"Chin prominence","chin/chin-prominent-incr","chin/chin-prominent-decr"},{"Jaw drop","chin/chin-jaw-drop-incr","chin/chin-jaw-drop-decr"},{"Chin width","chin/chin-width-incr","chin/chin-width-decr"},
 {"Cheekbones","cheek/%-cheek-bones-incr","cheek/%-cheek-bones-decr"},{"Cheek hollows","cheek/%-cheek-volume-decr","cheek/%-cheek-volume-incr"},{"Inner cheeks","cheek/%-cheek-inner-incr","cheek/%-cheek-inner-decr"},{"Ear size","ears/%-ear-scale-incr","ears/%-ear-scale-decr"},{"Ear flare","ears/%-ear-wing-incr","ears/%-ear-wing-decr"},
 {"Ear lobes","ears/%-ear-lobe-incr","ears/%-ear-lobe-decr"},{"Neck thickness","neck/neck-scale-horiz-incr","neck/neck-scale-horiz-decr"},{"Neck length","neck/neck-scale-vert-incr","neck/neck-scale-vert-decr"},{"Double chin","neck/neck-double-incr","neck/neck-double-decr"},{"Head width","head/head-scale-horiz-incr","head/head-scale-horiz-decr"}};
const int kFaceSlN=(int)(sizeof(kFaceSl)/sizeof(kFaceSl[0]));
std::string g_skinTexDir;
bool humanAvailable(){return hd().ok;}
std::vector<std::string> humanTargetNames(){std::vector<std::string> v;for(auto& kv:hd().T)v.push_back(kv.first);return v;}
bool buildHuman(Renderer& r,const CharDef& cd,Model& out){
  const HData& d=hd();if(!d.ok)return false;std::vector<float> pos=d.base;
  float g=std::min(1.f,std::max(0.f,cd.hv[0])),ao=std::min(1.f,std::max(0.f,cd.hv[1]));float mus=cd.hv[2],wei=cd.hv[3];
  auto tri3=[](float x,float* o){o[0]=x<0.5f?1-2*x:0;o[1]=x<0.5f?2*x:2-2*x;o[2]=x<0.5f?0:2*x-1;};
  float mw[3],ww[3];tri3(mus,mw);tri3(wei,ww);const char* mn[3]={"minmuscle","averagemuscle","maxmuscle"};const char* wn[3]={"minweight","averageweight","maxweight"};
  const char* gn[2]={"female","male"};const char* an[2]={"young","old"};float gw[2]={1-g,g},aw[2]={1-ao,ao};
  for(int a=0;a<2;a++)for(int s=0;s<2;s++)for(int m=0;m<3;m++)for(int w=0;w<3;w++)applyT(d,pos,std::string("u-")+gn[s]+"-"+an[a]+"-"+mn[m]+"-"+wn[w],gw[s]*aw[a]*mw[m]*ww[w]);
  float rw[3]={cd.hv[5],cd.hv[6],cd.hv[7]};float rs=rw[0]+rw[1]+rw[2];if(rs<1e-3f){rw[0]=rw[1]=0;rw[2]=1;rs=1;}const char* rn[3]={"african","asian","caucasian"};
  for(int k=0;k<3;k++)for(int a=0;a<2;a++)for(int s=0;s<2;s++)applyT(d,pos,std::string("r-")+rn[k]+"-"+gn[s]+"-"+an[a],rw[k]/rs*gw[s]*aw[a]);
  for(int k=0;k<24;k++)applySlider(d,pos,kHumanSliders[k],cd.hv[8+k]);
  for(int k=0;k<kFaceSlN&&k<48;k++){float w=(cd.xs[k]-0.5f)*2.f;if(std::fabs(w)<0.01f)continue;const char* tn=w>0?kFaceSl[k].incr:kFaceSl[k].decr;float a=std::fabs(w);std::string nm=tn;size_t pc=nm.find('%');
    if(pc==std::string::npos)applyT(d,pos,nm,a);else for(const char* sd:{"l","r"}){std::string n2=nm;n2.replace(pc,1,sd);applyT(d,pos,n2,a);}}
  for(auto& q:cd.xt){std::string nm=q.first;size_t pc=nm.find('%');if(pc==std::string::npos)applyT(d,pos,nm,q.second);else{for(const char* sd:{"l","r"}){std::string n2=nm;n2.replace(pc,1,sd);applyT(d,pos,n2,q.second);}}}
  // metres, feet on the ground, centred
  for(auto& x:pos)x*=0.1f;float mnY=1e9f,mxY=-1e9f,cx=0;for(int v=0;v<13380;v++){mnY=std::min(mnY,pos[v*3+1]);mxY=std::max(mxY,pos[v*3+1]);}
  for(int b=0;b<(int)d.bones.size();b++)if(d.bones[b].name=="root"){double sx=0;for(uint32_t v:d.bones[b].head)sx+=pos[v*3];cx=(float)(sx/d.bones[b].head.size());}
  for(uint32_t v=0;v<d.nV;v++){pos[v*3]-=cx;pos[v*3+1]-=mnY;}
  float Hh=std::max(0.5f,mxY-mnY);bool flip=false;
  auto joint=[&](const std::vector<uint32_t>& vs){Vec3 c{0,0,0};for(uint32_t v:vs){c.x+=pos[v*3];c.y+=pos[v*3+1];c.z+=pos[v*3+2];}float n=(float)std::max<size_t>(1,vs.size());return Vec3{c.x/n,c.y/n,c.z/n};};
  for(auto& b:d.bones)if(b.name=="upperarm01.L"&&joint(b.head).x<0)flip=true;
  if(flip)for(uint32_t v=0;v<d.nV;v++)pos[v*3]=-pos[v*3];
  // skeleton
  size_t nb=d.bones.size();out=Model();out.name=cd.name;out.nodeName.resize(nb);out.parent.resize(nb);out.rest.resize(nb);std::vector<Vec3> hp(nb);
  for(size_t i=0;i<nb;i++){out.nodeName[i]=d.bones[i].name;out.parent[i]=d.bones[i].parent;hp[i]=joint(d.bones[i].head);}
  for(size_t i=0;i<nb;i++){TRS t;int pa=d.bones[i].parent;t.t={hp[i].x-(pa>=0?hp[pa].x:0),hp[i].y-(pa>=0?hp[pa].y:0),hp[i].z-(pa>=0?hp[pa].z:0)};out.rest[i]=t;out.joints.push_back((int)i);out.ibm.push_back(Mat4::translate({-hp[i].x,-hp[i].y,-hp[i].z}));}
  auto bidx=[&](const char* n){for(size_t i=0;i<nb;i++)if(d.bones[i].name==n)return (int)i;return 0;};int jHead=bidx("head"),jEyeL=bidx("eye.L"),jEyeR=bidx("eye.R");
  // body mesh
  Mb body;size_t no=d.oOrig.size();body.v.resize(no);
  for(size_t i=0;i<no;i++){SkinVertex& s=body.v[i];uint32_t o=d.oOrig[i];s.p[0]=pos[o*3];s.p[1]=pos[o*3+1];s.p[2]=pos[o*3+2];s.uv[0]=d.oUV[i*2];s.uv[1]=1-d.oUV[i*2+1];s.n[0]=0;s.n[1]=1;s.n[2]=0;
    for(int k=0;k<4;k++){s.j[k]=d.wj[o*4+k];s.w[k]=d.ww[o*4+k]/255.f;}}
  body.idx=d.idx;if(flip)for(size_t i=0;i+2<body.idx.size();i+=3)std::swap(body.idx[i+1],body.idx[i+2]);
  auto normals=[&](Mb& m){std::vector<Vec3> nn(m.v.size(),Vec3{0,0,0});for(size_t i=0;i+2<m.idx.size();i+=3){auto P=[&](uint32_t k){return Vec3{m.v[k].p[0],m.v[k].p[1],m.v[k].p[2]};};Vec3 a=P(m.idx[i]),b=P(m.idx[i+1]),c=P(m.idx[i+2]);Vec3 e1=b-a,e2=c-a;Vec3 f{e1.y*e2.z-e1.z*e2.y,e1.z*e2.x-e1.x*e2.z,e1.x*e2.y-e1.y*e2.x};for(int k=0;k<3;k++)nn[m.idx[i+k]]=nn[m.idx[i+k]]+f;}
    // weld normals of vertices sharing the same source position (UV seams)
    std::map<std::array<int,3>,Vec3> acc;auto key=[&](const SkinVertex& s){return std::array<int,3>{(int)std::lround(s.p[0]*10000),(int)std::lround(s.p[1]*10000),(int)std::lround(s.p[2]*10000)};};
    for(size_t i=0;i<m.v.size();i++){auto& a=acc[key(m.v[i])];a=a+nn[i];}
    for(size_t i=0;i<m.v.size();i++){Vec3 n=acc[key(m.v[i])];float l=std::sqrt(n.x*n.x+n.y*n.y+n.z*n.z);if(l<1e-9f){m.v[i].n[0]=0;m.v[i].n[1]=1;m.v[i].n[2]=0;}else{m.v[i].n[0]=n.x/l;m.v[i].n[1]=n.y/l;m.v[i].n[2]=n.z/l;}}};
  normals(body);
  // helpers: dominant bone of each out-vertex
  auto dom=[&](const SkinVertex& s){int bi=0;float bw=-1;for(int k=0;k<4;k++)if(s.w[k]>bw){bw=s.w[k];bi=s.j[k];}return bi;};
  auto nameOf=[&](int b){return d.bones[b].name;};
  Vec3 eL=joint(d.bones[jEyeL].head),eR=joint(d.bones[jEyeR].head);float eyeY=(eL.y+eR.y)*0.5f,headZ=(eL.z+eR.z)*0.5f;
  auto patch=[&](auto pred,float off,Vec3 col,int cat,Mb& dst){// copy triangles whose vertices all satisfy pred, pushed out along the normal
    std::map<uint32_t,uint32_t> mp;for(size_t i=0;i+2<body.idx.size();i+=3){bool ok=true;for(int k=0;k<3;k++){const SkinVertex& s=body.v[body.idx[i+k]];if(!pred(s,nameOf(dom(s)))){ok=false;break;}}if(!ok)continue;
      for(int k=0;k<3;k++){uint32_t o=body.idx[i+k];auto it=mp.find(o);if(it==mp.end()){SkinVertex s=body.v[o];for(int c=0;c<3;c++)s.p[c]+=s.n[c]*off;mp[o]=(uint32_t)dst.v.size();dst.v.push_back(s);it=mp.find(o);}dst.idx.push_back(it->second);}}
    (void)col;(void)cat;};
  Mb shirt,pants,shoes,hair,brow,eyeW,iris,jacket,hat;
  auto starts=[](const std::string& n,const char* p){return n.rfind(p,0)==0;};
  auto sstep=[](float x){x=std::min(1.f,std::max(0.f,x));return x*x*(3-2*x);};
  // weighted patch: region weight w in (0,1] tapers to 0 at the borders so edges sit flush on the skin (no jagged cut line); offset function gives thickness
  std::vector<char> hideT(body.idx.size()/3,0);bool hideOn=false;   // body triangles fully covered by clothing are removed afterwards (no clipping, less overdraw)
  auto patchF=[&](auto wf,auto of,Mb& dst){std::map<uint32_t,uint32_t> mp;std::vector<float> wv(body.v.size(),-1.f);
    for(size_t i=0;i<body.v.size();i++){const SkinVertex& s=body.v[i];wv[i]=wf(s,nameOf(dom(s)));}
    for(size_t i=0;i+2<body.idx.size();i+=3){if(wv[body.idx[i]]<=0||wv[body.idx[i+1]]<=0||wv[body.idx[i+2]]<=0)continue;
      if(hideOn&&wv[body.idx[i]]>=0.97f&&wv[body.idx[i+1]]>=0.97f&&wv[body.idx[i+2]]>=0.97f)hideT[i/3]=1;
      for(int k=0;k<3;k++){uint32_t o=body.idx[i+k];auto it=mp.find(o);if(it==mp.end()){SkinVertex s=body.v[o];float t=of(s,wv[o]);for(int c=0;c<3;c++)s.p[c]+=s.n[c]*t;mp[o]=(uint32_t)dst.v.size();dst.v.push_back(s);it=mp.find(o);}dst.idx.push_back(it->second);}}};
  Vec3 hNeck=hp[bidx("neck01")],hUA=hp[bidx("upperarm01.L")],hLA=hp[bidx("lowerarm01.L")],hWr=hp[bidx("wrist.L")];
  float armEnd=std::fabs(hUA.x)+(std::fabs(hLA.x)-std::fabs(hUA.x))*0.55f;
  float armEndLong=std::fabs(hWr.x)-0.02f;
  float sleeveEnd=cd.outfit==1?std::fabs(hUA.x)*0.9f:armEnd;
  bool longSl=cd.outfit==3;if(longSl)sleeveEnd=armEndLong;
  float waistY=hp[bidx("spine05")].y;
  if(std::getenv("SABAK_HIPDBG")){std::map<std::string,int> cnt;for(const SkinVertex& sv:body.v)if(sv.p[1]>waistY-0.16f&&sv.p[1]<waistY+0.03f)cnt[nameOf(dom(sv))]++;for(auto& kv:cnt)std::fprintf(stderr,"hip %s %d\n",kv.first.c_str(),kv.second);std::fprintf(stderr,"waistY %.3f\n",waistY);}
  hideOn=true;
  if(cd.outfit!=2){
    float fold=1.f;
    patchF([&](const SkinVertex& s,const std::string& n){bool torso=starts(n,"spine")||starts(n,"clavicle")||n=="root";bool arm=starts(n,"upperarm")||(longSl&&starts(n,"lowerarm"));
        if(!torso&&!arm&&n!="neck01")return -1.f;float hemY=waistY-0.16f;float w=sstep((s.p[1]-hemY)/0.05f);
        if(n=="neck01"||s.p[1]>hNeck.y-0.012f)w=std::min(w,sstep((hNeck.y+0.03f-s.p[1])/0.03f));
        if(arm||starts(n,"clavicle")){float ax=std::fabs(s.p[0]);w=std::min(w,sstep((sleeveEnd-ax)/0.035f));}
        if(cd.outfit==1&&arm)return -1.f; return w;},
      [&](const SkinVertex& s,float w){float f=0.0016f*std::sin(s.p[1]*95.f+s.p[0]*38.f)+0.0010f*std::sin(s.p[1]*41.f-s.p[0]*57.f+s.p[2]*20.f);
        float loose=0.0045f+0.0035f*sstep((hNeck.y-0.18f-s.p[1])/0.2f)*(s.p[1]<waistY+0.15f?1.f:0.5f);return std::max(0.0030f,(loose+f*fold)*(0.6f+0.4f*w));},shirt);
    patchF([&](const SkinVertex& s,const std::string& n){bool leg=starts(n,"upperleg")||starts(n,"lowerleg");bool pel=n=="root"||starts(n,"spine05");if(!leg&&!pel)return -1.f;
        float topY=waistY+0.05f;if(s.p[1]>topY)return -1.f;float w=sstep((topY-s.p[1])/0.03f);
        float botY=cd.outfit==1?Hh*0.27f:Hh*0.06f;w=std::min(w,sstep((s.p[1]-botY)/0.04f));if(s.p[1]<botY)return -1.f;return std::max(w,0.001f);},
      [&](const SkinVertex& s,float w){float f=0.0013f*std::sin(s.p[1]*80.f+s.p[0]*45.f)+0.0008f*std::sin(s.p[1]*33.f+s.p[2]*60.f);return std::max(0.0028f,(0.0040f+0.0018f*sstep((waistY-s.p[1])/0.4f)+f)*(0.6f+0.4f*w));},pants);
    patchF([&](const SkinVertex& s,const std::string& n){if(!starts(n,"foot")&&!starts(n,"toe"))return -1.f;float lim=Hh*0.07f;if(s.p[1]>=lim)return -1.f;return std::max(0.001f,sstep((lim-s.p[1])/0.03f));},
      [&](const SkinVertex&,float w){return 0.0032f*(0.7f+0.3f*w);},shoes);}
  hideOn=false;{std::vector<uint32_t> ni;ni.reserve(body.idx.size());for(size_t t=0;t<hideT.size();t++)if(!hideT[t]){ni.push_back(body.idx[t*3]);ni.push_back(body.idx[t*3+1]);ni.push_back(body.idx[t*3+2]);}if(!ni.empty())body.idx=ni;}
  // ---- layered clothing: jacket (over the shirt, long sleeves, collar) and cap (dome + brim), each its own mesh/material
  if(cd.layers&1){float hemY=waistY-0.17f;
    patchF([&](const SkinVertex& s,const std::string& n){bool torso=starts(n,"spine")||starts(n,"clavicle")||n=="root";bool arm=starts(n,"upperarm")||starts(n,"lowerarm");
        if(!torso&&!arm&&n!="neck01")return -1.f;float w=sstep((s.p[1]-hemY)/0.05f);
        if(n=="neck01"||s.p[1]>hNeck.y-0.005f)w=std::min(w,sstep((hNeck.y+0.05f-s.p[1])/0.03f));
        if(arm||starts(n,"clavicle")){float ax=std::fabs(s.p[0]);w=std::min(w,sstep((armEndLong+0.01f-ax)/0.03f));}
        return w;},
      [&](const SkinVertex& s,float w){float f=0.0022f*std::sin(s.p[1]*70.f+s.p[0]*30.f)+0.0014f*std::sin(s.p[1]*33.f-s.p[0]*47.f+s.p[2]*18.f);
        float collar=sstep((s.p[1]-(hNeck.y-0.045f))/0.03f)*0.012f;float loose=0.019f+0.006f*sstep((hNeck.y-0.2f-s.p[1])/0.25f);return std::max(0.014f,(loose+f+collar)*(0.6f+0.4f*w));},jacket);}
  if(cd.layers&2){
    float topY=-1e9f,mxX=0,zf=-1e9f,zb=1e9f;for(const SkinVertex& s:body.v){if(nameOf(dom(s))!="head")continue;topY=std::max(topY,s.p[1]);if(s.p[1]>eyeY-0.02f&&s.p[1]<eyeY+0.06f){mxX=std::max(mxX,std::fabs(s.p[0]));zf=std::max(zf,s.p[2]);zb=std::min(zb,s.p[2]);}}
    if(topY>-1e8f&&mxX>0.03f){float cz=(zf+zb)*0.5f,Rx=mxX+0.014f,Rz=(zf-zb)*0.5f+0.014f,y0=eyeY+0.050f,y1=topY+0.016f;const int NR=9,NS=28;
      auto push=[&](float x,float y,float z,float nx,float ny,float nz,float u,float v){SkinVertex sv{};sv.p[0]=x;sv.p[1]=y;sv.p[2]=z;float l=std::sqrt(nx*nx+ny*ny+nz*nz)+1e-9f;sv.n[0]=nx/l;sv.n[1]=ny/l;sv.n[2]=nz/l;sv.uv[0]=u;sv.uv[1]=v;sv.j[0]=(unsigned char)jHead;sv.w[0]=1.f;sv.c[0]=sv.c[1]=sv.c[2]=255;sv.c[3]=255;hat.v.push_back(sv);return (uint32_t)(hat.v.size()-1);};
      for(int k=0;k<=NR;k++){float ph=1.5707963f*k/NR;float rr=std::cos(ph),yy=y0+(y1-y0)*std::sin(ph*0.98f);
        for(int i=0;i<=NS;i++){float a=6.2831853f*i/NS;float x=Rx*rr*std::sin(a),z=cz+Rz*rr*std::cos(a)*(std::cos(a)<0?0.96f:1.f);float fb=0.0016f*std::sin(a*14.f)*rr;push(x+fb,yy,z,x/Rx,std::sin(ph),(z-cz)/Rz,i/(float)NS,k/(float)NR);}}
      for(int k=0;k<NR;k++)for(int i=0;i<NS;i++){uint32_t a=k*(NS+1)+i,b=a+1,c=a+NS+1,d2=c+1;hat.idx.insert(hat.idx.end(),{a,c,b,b,c,d2});
        hat.idx.insert(hat.idx.end(),{a,b,c,b,d2,c});}   // both windings: robust against culling
      uint32_t b0=(uint32_t)hat.v.size();for(int i=0;i<=NS;i++){float a=6.2831853f*i/NS;float fr=std::max(0.f,std::cos(a));float L=0.075f*fr*fr+0.004f;float x0=Rx*std::sin(a),z0=cz+Rz*std::cos(a);float x1=(Rx+L)*std::sin(a),z1=cz+(Rz+L)*std::cos(a);
        push(x0,y0,z0,0,1,0,i/(float)NS,0);push(x1,y0-0.012f*fr,z1,0,1,0,i/(float)NS,1);}
      for(int i=0;i<NS;i++){uint32_t a=b0+i*2,b=a+1,c=a+2,d2=a+3;hat.idx.insert(hat.idx.end(),{a,b,c,c,b,d2,a,c,b,c,d2,b});}}}
  // glasses (layers bit2) + scarf (bit3): thin tube geometry sharing the cap mesh; vertex colour tints (glasses dark)
  if(cd.layers&12){
    auto vtx=[&](float x,float y,float z,float nx,float ny,float nz,unsigned char cc,int jn){SkinVertex sv{};sv.p[0]=x;sv.p[1]=y;sv.p[2]=z;float l=std::sqrt(nx*nx+ny*ny+nz*nz)+1e-9f;sv.n[0]=nx/l;sv.n[1]=ny/l;sv.n[2]=nz/l;sv.j[0]=(unsigned char)jn;sv.w[0]=1.f;sv.c[0]=sv.c[1]=sv.c[2]=cc;sv.c[3]=255;hat.v.push_back(sv);return (uint32_t)(hat.v.size()-1);};
    auto tube=[&](Vec3 p0,Vec3 p1,float r,unsigned char cc,int jn){Vec3 ax{p1.x-p0.x,p1.y-p0.y,p1.z-p0.z};float L=std::sqrt(ax.x*ax.x+ax.y*ax.y+ax.z*ax.z);if(L<1e-6f)return;ax={ax.x/L,ax.y/L,ax.z/L};
      Vec3 up=std::fabs(ax.y)<0.9f?Vec3{0,1,0}:Vec3{1,0,0};Vec3 u{ax.y*up.z-ax.z*up.y,ax.z*up.x-ax.x*up.z,ax.x*up.y-ax.y*up.x};float ul=std::sqrt(u.x*u.x+u.y*u.y+u.z*u.z);u={u.x/ul,u.y/ul,u.z/ul};Vec3 w{ax.y*u.z-ax.z*u.y,ax.z*u.x-ax.x*u.z,ax.x*u.y-ax.y*u.x};
      const int K=6;uint32_t b=(uint32_t)hat.v.size();for(int e=0;e<2;e++){Vec3 P=e?p1:p0;for(int k=0;k<K;k++){float a=6.2831853f*k/K;float cx=std::cos(a),sx=std::sin(a);Vec3 n{u.x*cx+w.x*sx,u.y*cx+w.y*sx,u.z*cx+w.z*sx};vtx(P.x+n.x*r,P.y+n.y*r,P.z+n.z*r,n.x,n.y,n.z,cc,jn);}}
      for(int k=0;k<K;k++){uint32_t a0=b+k,a1=b+(k+1)%K,c0=a0+K,c1=a1+K;hat.idx.insert(hat.idx.end(),{a0,c0,a1,a1,c0,c1,a0,a1,c0,a1,c1,c0});}};
    if(cd.layers&4){float ex=(std::fabs(eL.x-eR.x))*0.5f,cxm=(eL.x+eR.x)*0.5f;float zE=-1e9f;for(const SkinVertex& sv:body.v){if(nameOf(dom(sv))!="head")continue;if(std::fabs(std::fabs(sv.p[0]-cxm)-ex)<0.022f&&std::fabs(sv.p[1]-eyeY)<0.022f)zE=std::max(zE,sv.p[2]);}
      if(zE>-1e8f){zE+=0.014f;float rx=ex*0.78f,ry=rx*0.78f;unsigned char fc=34;const int N=22;
        for(int sd=-1;sd<=1;sd+=2){float cx=cxm+sd*ex;for(int i=0;i<N;i++){float a0=6.2831853f*i/N,a1=6.2831853f*(i+1)/N;tube({cx+rx*std::cos(a0),eyeY+0.002f+ry*std::sin(a0),zE},{cx+rx*std::cos(a1),eyeY+0.002f+ry*std::sin(a1),zE},0.0024f,fc,jHead);}
          tube({cx+sd*rx,eyeY+0.012f,zE},{cx+sd*(rx+0.012f),eyeY+0.012f,zE-0.02f},0.0022f,fc,jHead);
          float hx=0;float topZ=zE-0.115f;for(const SkinVertex& sv:body.v){if(nameOf(dom(sv))!="head")continue;if(std::fabs(sv.p[1]-eyeY)<0.02f&&std::fabs(sv.p[2]-topZ)<0.02f)hx=std::max(hx,std::fabs(sv.p[0]-cxm));}if(hx<ex)hx=ex*1.7f;
          tube({cx+sd*(rx+0.012f),eyeY+0.012f,zE-0.02f},{cxm+sd*(hx+0.004f),eyeY+0.008f,zE-0.115f},0.0021f,fc,jHead);tube({cxm+sd*(hx+0.004f),eyeY+0.008f,zE-0.115f},{cxm+sd*(hx+0.004f),eyeY-0.02f,zE-0.15f},0.0021f,fc,jHead);}
        tube({cxm-rx*0.12f,eyeY+0.008f,zE},{cxm+rx*0.12f,eyeY+0.008f,zE},0.0026f,fc,jHead);   // bridge
        tube({cxm-ex-rx,eyeY+0.012f,zE},{cxm-ex-rx-0.0f,eyeY+0.012f,zE},0.0001f,fc,jHead);}}
    if(cd.layers&8){float minY=1e9f,maxY=-1e9f,mxX=0,zf=-1e9f,zb=1e9f;for(const SkinVertex& sv:body.v){if(nameOf(dom(sv))!="neck")continue;minY=std::min(minY,sv.p[1]);maxY=std::max(maxY,sv.p[1]);mxX=std::max(mxX,std::fabs(sv.p[0]));zf=std::max(zf,sv.p[2]);zb=std::min(zb,sv.p[2]);}
      if(maxY>minY&&mxX>0.02f){float cz=(zf+zb)*0.5f,Rx=mxX+0.020f,Rz=(zf-zb)*0.5f+0.020f;const int NS=28,NW=3;uint32_t base=(uint32_t)hat.v.size();
        for(int w=0;w<NW;w++){float y=minY+(maxY-minY)*(0.12f+0.30f*w);float th=0.016f;for(int i=0;i<=NS;i++){float a=6.2831853f*i/NS;float wob=1.f+0.06f*std::sin(a*5.f+w);for(int q=0;q<2;q++){(void)q;}
            for(int k=0;k<8;k++){float b=6.2831853f*k/8;float rr=th*(0.55f+0.45f*std::cos(b));float cxr=Rx*wob+th*std::cos(b)*1.0f,czr=Rz*wob+th*std::cos(b);float x=cxr*std::sin(a),z=cz+czr*std::cos(a),yy=y+th*1.1f*std::sin(b);(void)rr;vtx(x,yy,z,std::sin(a)*std::cos(b),std::sin(b),std::cos(a)*std::cos(b),255,jHead);}}}
        for(int w=0;w<NW;w++)for(int i=0;i<NS;i++)for(int k=0;k<8;k++){uint32_t o=base+(uint32_t)((w*(NS+1)+i)*8);uint32_t a0=o+k,a1=o+(k+1)%8,c0=o+8+k,c1=o+8+(k+1)%8;hat.idx.insert(hat.idx.end(),{a0,c0,a1,a1,c0,c1,a0,a1,c0,a1,c1,c0});}}}
  }
  // hair: tapered cap with a real hairline, side/back coverage, clumped strand ripples
  if(cd.hair>0){
    patchF([&](const SkinVertex& s,const std::string& n){bool hd2=n=="head"||n=="jaw"||(cd.hair==2&&n=="neck01");if(!hd2)return -1.f;
        float dz=s.p[2]-headZ;float ax=std::fabs(s.p[0]);
        float hl=eyeY+0.052f+(dz>0.02f?0.012f:0.f)+(ax>0.07f&&dz>-0.01f?0.015f:0.f);       // forehead & temple hairline
        float w=sstep((s.p[1]-hl)/0.028f);if(cd.hair==6){float dn=cd.hairDensAt(s.p[0],s.p[1],s.p[2]);return dn>0.02f?1.f:-1.f;}
        if(cd.hair==2){float back=sstep((-dz-0.015f)/0.03f);float low=eyeY-0.17f;float wb=back*sstep((s.p[1]-low)/0.04f)*(ax<0.075f?1.f:0.f);w=std::max(w,wb);}
        else if(cd.hair==1||cd.hair==5){float back=sstep((-dz-0.03f)/0.03f);float wb=back*sstep((s.p[1]-(eyeY-0.03f))/0.03f)*(ax<0.07f?1.f:0.f);w=std::max(w,wb);} // nape
        if(cd.hair==3)w=std::min(w,sstep((s.p[1]-(eyeY+0.07f))/0.02f));
        return w;},
      [&](const SkinVertex& s,float w){float ang=std::atan2(s.p[0],s.p[2]-headZ);float cl=0.0022f*std::sin(ang*26.f+s.p[1]*55.f)+0.0015f*std::sin(ang*53.f-s.p[1]*31.f);
        float base=cd.hair>=5?0.0016f:cd.hair==3?0.0025f:cd.hair==2?0.007f:0.0035f;float top=sstep((s.p[1]-eyeY)/0.12f);return std::max(0.0022f,(base*(0.5f+0.5f*top)+(cd.hair==3||cd.hair>=5?0.f:cl))*(0.5f+0.5f*w));},hair);}
  for(int sd=0;sd<2;sd++){Vec3 e=sd?eR:eL;float sgn=sd?-1.f:1.f;patchF([&](const SkinVertex& s,const std::string&){float dx=(s.p[0]-e.x)*sgn;float dy=s.p[1]-e.y-0.026f-0.005f*std::max(0.f,1.f-std::fabs(dx+0.002f)/0.026f)-0.003f*std::max(0.f,-dx/0.026f);if(s.p[2]<e.z+0.004f)return -1.f;float u=dx/0.027f,v=dy/(0.0068f*(1.f-0.40f*std::max(0.f,u)));float q=1.f-(u*u+v*v);(void)q;return -1.f;},[&](const SkinVertex&,float w){return 0.0010f+0.0014f*std::min(1.f,w*2.f);},brow);}
  // ---- realistic hair + brows: strand cards (alpha-cut strand texture, Kajiya-Kay shading, sway morphs)
  Mb pst[10][9];std::vector<float> pTip[10][9];Mb cardsU,cardsO[3],cardsF,cardsB,strands[9];std::vector<float> tipU,tipO[3],tipF,tipB,tipS[9];
  struct V3{float x,y,z;};
  auto vsub=[](V3 a,V3 b){return V3{a.x-b.x,a.y-b.y,a.z-b.z};};auto vadd=[](V3 a,V3 b){return V3{a.x+b.x,a.y+b.y,a.z+b.z};};auto vmul=[](V3 a,float s){return V3{a.x*s,a.y*s,a.z*s};};
  auto vdot=[](V3 a,V3 b){return a.x*b.x+a.y*b.y+a.z*b.z;};auto vcr=[](V3 a,V3 b){return V3{a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};};
  auto vnorm=[&](V3 a){float l=std::sqrt(vdot(a,a));return l<1e-9f?V3{0,1,0}:vmul(a,1.f/l);};
  unsigned seed=cd.hair*7919u+13u;auto rnd=[&](){seed=seed*1664525u+1013904223u;return ((seed>>8)&0xffff)/65535.f;};
  V3 hc{0.f,eyeY+0.010f,headZ-0.020f};
  // ribbon from a path: side vectors face the viewer; uv.x in [u0,u1] picks a strand sub-range of the texture
  auto buildCard=[&](Mb& dst,std::vector<float>& tip,const std::vector<V3>& path,const std::vector<V3>& outN,float wid,float u0,float u1,float taper,float aoBase=1.f,float aoRoot=0.6f){
    int K=(int)path.size();uint32_t base=(uint32_t)dst.v.size();float plen=0;for(int i=1;i<K;i++){V3 q=vsub(path[i],path[i-1]);plen+=std::sqrt(vdot(q,q));}unsigned char lenB=(unsigned char)(std::min(1.f,plen/0.25f)*255.f);float sRnd=0.9f+0.1f*rnd();
    for(int i=0;i<K;i++){V3 dd=i+1<K?vsub(path[i+1],path[i]):vsub(path[i],path[i-1]);V3 sd=vnorm(vcr(dd,outN[i]));float f=(float)i/(K-1);float ww=wid*(1.f-taper*f*f)*0.5f;
      for(int s=0;s<2;s++){SkinVertex sv{};V3 q=vadd(path[i],vmul(sd,(s?1.f:-1.f)*ww));sv.p[0]=q.x;sv.p[1]=q.y;sv.p[2]=q.z;sv.n[0]=outN[i].x;sv.n[1]=outN[i].y;sv.n[2]=outN[i].z;sv.uv[0]=s?u1:u0;sv.uv[1]=f;sv.j[0]=(unsigned char)jHead;sv.w[0]=1;{float ao=aoBase*(aoRoot+(1.f-aoRoot)*std::min(1.f,f*2.5f));unsigned char c8=(unsigned char)(std::min(1.f,ao*sRnd)*255.f);sv.c[0]=c8;sv.c[2]=lenB;sv.c[1]=(unsigned char)(std::min(1.f,f)*255.f);sv.c[3]=255;}dst.v.push_back(sv);tip.push_back(std::pow(f,1.5f));}}
    for(int i=0;i+1<K;i++){uint32_t a=base+i*2,b=a+1,c=a+2,e=a+3;dst.idx.push_back(a);dst.idx.push_back(c);dst.idx.push_back(b);dst.idx.push_back(b);dst.idx.push_back(c);dst.idx.push_back(e);}};
  if(cd.hair==1||cd.hair==2||cd.hair==4||cd.hair==5){
    std::vector<float> cum;std::vector<int> triIdx;float tot=0;
    for(size_t i=0;i+2<hair.idx.size();i+=3){const SkinVertex &a=hair.v[hair.idx[i]],&b=hair.v[hair.idx[i+1]],&c=hair.v[hair.idx[i+2]];
      V3 e1{b.p[0]-a.p[0],b.p[1]-a.p[1],b.p[2]-a.p[2]},e2{c.p[0]-a.p[0],c.p[1]-a.p[1],c.p[2]-a.p[2]};V3 cr=vcr(e1,e2);tot+=0.5f*std::sqrt(vdot(cr,cr));cum.push_back(tot);triIdx.push_back((int)i);}
    V3 crown{0.f,eyeY+0.085f,headZ-0.035f};
    auto samp=[&](V3& P,V3& Nn){float r=rnd()*tot;size_t lo=0,hi=cum.size()-1;while(lo<hi){size_t mid=(lo+hi)/2;if(cum[mid]<r)lo=mid+1;else hi=mid;}
      int ti=triIdx[lo];const SkinVertex &A=hair.v[hair.idx[ti]],&B=hair.v[hair.idx[ti+1]],&Cc=hair.v[hair.idx[ti+2]];float u=rnd(),v=rnd();if(u+v>1){u=1-u;v=1-v;}float w=1-u-v;
      P=V3{A.p[0]*w+B.p[0]*u+Cc.p[0]*v,A.p[1]*w+B.p[1]*u+Cc.p[1]*v,A.p[2]*w+B.p[2]*u+Cc.p[2]*v};
      Nn=vnorm(V3{A.n[0]*w+B.n[0]*u+Cc.n[0]*v,A.n[1]*w+B.n[1]*u+Cc.n[1]*v,A.n[2]*w+B.n[2]*u+Cc.n[2]*v});};
    auto keepOutside=[&](V3 np,float margin){if(cd.hair>=5){   // hug the scalp: push out along the nearest cap vertex normal
      float bd=1e9f;const SkinVertex* bv=nullptr;for(size_t i=0;i<hair.v.size();i+=2){const SkinVertex& v=hair.v[i];float dx=v.p[0]-np.x,dy=v.p[1]-np.y,dz=v.p[2]-np.z;float d=dx*dx+dy*dy+dz*dz;if(d<bd){bd=d;bv=&v;}}
      if(bv){float sdv=(np.x-bv->p[0])*bv->n[0]+(np.y-bv->p[1])*bv->n[1]+(np.z-bv->p[2])*bv->n[2];float mg=cd.hair==6?0.0015f:0.f;if(sdv<mg){float k=mg-sdv;np.x+=bv->n[0]*k;np.y+=bv->n[1]*k;np.z+=bv->n[2]*k;}}
      return np;}V3 q=vsub(np,hc);V3 qs{q.x/0.088f,q.y/0.108f,q.z/0.108f};float ql=std::sqrt(vdot(qs,qs));float R=1.0f+margin;if(ql<R){float k2=R/std::max(ql,1e-3f);np=V3{hc.x+q.x*k2,hc.y+q.y*k2,hc.z+q.z*k2};}return np;};
    // ---- groom: guide strands (the "style") -> thousands of child strands with clumping, frizz and depth layers
    const int K=cd.hair==6?4:cd.hair==5?3:cd.hair==2?10:8;const int NG=cum.empty()?0:(cd.hair==2?420:560);
    struct Guide{V3 root,Nn;std::vector<V3> path;float len;};std::vector<Guide> guides;
    for(int n=0;n<NG;n++){V3 P,Nn;samp(P,Nn);
      float rel=P.y-eyeY;float top=sstep((rel-0.02f)/0.11f);bool front=P.z>headZ+0.012f;bool backNape=P.z<headZ-0.035f;
      float len;if(cd.hair==2){len=0.12f+0.14f*(0.35f+0.65f*(backNape?1.f:top))+0.02f*(rnd()-0.5f);}else{len=0.036f+0.036f*top;if(front&&top>0.4f)len*=1.20f;if(backNape&&rel<0.0f)len*=0.8f;len+=0.008f*(rnd()-0.5f);}if(cd.hair==6)len=0.009f*(0.85f+0.3f*rnd());else if(cd.hair==5)len=(0.0042f+0.0026f*top+0.0008f*(rnd()-0.5f));len*=cd.hairLen;
      V3 fl=vsub(P,crown);fl=vsub(fl,vmul(Nn,vdot(fl,Nn)));fl=vnorm(fl);
        {float uf[3];if(cd.flowAt(P.x,P.y,P.z,uf)){V3 u{uf[0],uf[1],uf[2]};u=vnorm(vsub(u,vmul(Nn,vdot(u,Nn))));fl=vnorm(vadd(vmul(fl,0.15f),vmul(u,0.85f)));}else if(cd.partX>-5.f){float sdp=P.x>cd.partX?1.f:-1.f;fl=vnorm(vadd(fl,V3{sdp*0.9f,0.f,0.f}));}}
      V3 sweep{front?0.85f:0.32f,0.f,0.f};fl=vnorm(vadd(fl,vmul(sweep,top)));
      float g=cd.hair==6?(cd.hairLen>1.4f?0.35f:0.05f):cd.hair==5?0.f:cd.hair==2?0.85f:(front?0.12f:0.36f);V3 d=vnorm(vadd(vmul(Nn,0.20f),vmul(fl,0.90f)));
      float ymin=front?eyeY+0.047f:(std::fabs(P.x)>0.055f&&P.z>headZ-0.03f)?eyeY-0.030f:eyeY-0.115f;
      Guide G;G.root=vadd(P,vmul(Nn,0.0015f));G.Nn=Nn;G.len=len;G.path.resize(K);G.path[0]=G.root;float seg=len/(K-1);float curl=(rnd()-0.5f)*0.10f;
      for(int i=1;i<K;i++){float f=(float)i/(K-1);d=vnorm(vadd(d,vadd(vmul(fl,0.10f),V3{curl*std::sin(f*4.f+n),-g*std::pow(f,1.2f)*0.55f,curl*std::cos(f*3.f)})));
        V3 np=keepOutside(vadd(G.path[i-1],vmul(d,seg)),cd.hair==5?0.001f:0.008f);if(np.y<ymin)np.y=ymin+(np.y-ymin)*0.12f;G.path[i]=np;}
      guides.push_back(G);}
    static const float tintMul[3]={0.80f,1.0f,1.38f};
    int NCH=guides.empty()?0:(int)((cd.hair==2?17000:cd.hair>=5?52000:24000)*cd.hairDens);
    for(int n=0;n<NCH;n++){V3 P,Nn;samp(P,Nn);
      float rel=P.y-eyeY;bool front=P.z>headZ+0.012f;if(cd.hair==6){if(rnd()>cd.hairDensAt(P.x,P.y,P.z))continue;}else if(cd.hair==5){float pk=std::max(0.f,std::min(1.f,(0.056f-rel)/0.030f));if(front&&rnd()<pk)continue;}else if(front&&rel<0.044f&&rnd()<0.80f)continue;
      int gi=0;float bd=1e9f;for(int q=0;q<(int)guides.size();q++){V3 dv=vsub(guides[q].root,P);float dd=vdot(dv,dv)*(0.7f+0.6f*((q*2654435761u>>8&255)/255.f)*0.0f+0.f);if(dd<bd){bd=dd;gi=q;}}
      const Guide& G=guides[gi];
      float rd=rnd();int depth=rd<0.30f?0:(rd<0.65f?1:2);
      float lenS=(depth==0?0.62f:depth==1?0.88f:1.08f)*(0.90f+0.2f*rnd());
      float tr=rnd();int tint=tr<0.30f?0:(tr<0.85f?1:2);int grp=depth*3+tint;
      V3 off=vsub(P,G.root);float clump=(0.75f+(0.08f-0.75f)*cd.hairClump)*(0.8f+0.4f*rnd());
      std::vector<V3> path(K),on(K);float frz=(cd.hair==2?0.0030f:0.0016f)*cd.hairFrizz;float ph=rnd()*6.28f;float ph2=rnd()*6.28f;float curlA=(rnd()<0.12f+0.88f*cd.hairCurl)?0.0030f+0.0050f*cd.hairCurl:0.f;float cf=14.f+10.f*cd.hairCurl;
      for(int i=0;i<K;i++){float f=(float)i/(K-1);V3 gp=vadd(G.root,vmul(vsub(G.path[i],G.root),lenS));
        float oFac=1.f-(1.f-clump)*std::pow(f,0.8f);V3 q=vadd(gp,vmul(off,oFac));
        q=vadd(q,V3{frz*f*std::sin(ph+f*7.f)+curlA*f*std::sin(f*cf+ph2),frz*f*std::sin(ph2+f*5.f),frz*f*std::cos(ph+f*6.f)+curlA*f*std::cos(f*cf+ph2)});
        q=keepOutside(q,cd.hair==5?0.0006f+0.0010f*depth:0.0045f+0.0032f*depth);path[i]=q;}
      path[0]=vadd(P,vmul(Nn,0.0008f+0.0016f*depth));
      for(int i=0;i<K;i++)on[i]=vnorm(vsub(path[i],hc));
      buildCard(strands[grp],tipS[grp],path,on,0.00135f*(0.8f+0.4f*rnd()),0.f,1.f,0.65f,depth==0?0.40f:depth==1?0.70f:1.0f,0.50f);
    }
    // flyaways + hairline wisps: single thin strands that break the silhouette
    int NF=(cum.empty()||cd.hair>=5)?0:(cd.hair==2?420:330);
    for(int n=0;n<NF;n++){V3 P,Nn;samp(P,Nn);float rel=P.y-eyeY;bool wisp=n%3==0;if(wisp&&(P.z<headZ+0.01f||rel>0.075f))continue;
      V3 fl=vsub(P,crown);fl=vsub(fl,vmul(Nn,vdot(fl,Nn)));fl=vnorm(vadd(vnorm(fl),V3{wisp?0.9f:0.2f,0.f,0.f}));
      V3 rv{rnd()-0.5f,rnd()-0.5f,rnd()-0.5f};V3 d=vnorm(vadd(vadd(vmul(Nn,wisp?0.30f:0.55f),vmul(fl,0.6f)),vmul(V3{rv.x,rv.y*0.5f-0.1f,rv.z},wisp?0.5f:0.9f)));
      int KK=6;float len=wisp?0.014f+0.016f*rnd():0.022f+0.026f*rnd();float seg=len/(KK-1);std::vector<V3> path(KK),on(KK);path[0]=vadd(P,vmul(Nn,0.003f));
      for(int i=1;i<KK;i++){float f=(float)i/(KK-1);d=vnorm(vadd(d,V3{0.f,-0.25f*f,0.f}));V3 np=keepOutside(vadd(path[i-1],vmul(d,seg)),0.006f);
        if(wisp&&np.y<eyeY+0.047f)np.y=eyeY+0.047f+(np.y-eyeY-0.047f)*0.1f;path[i]=np;}
      for(int i=0;i<KK;i++)on[i]=vnorm(vsub(path[i],hc));
      buildCard(strands[4+(n%2)],tipS[4+(n%2)],path,on,0.0016f,0.f,1.f,0.6f);}
  }

  // ---- painted hair (Hair brush): per-region brush types, strands grown only where painted
  if(cd.hair==6&&!hair.idx.empty()){
    struct BT{float len,lv,wid,grav,curl,frz,up,dens;int K;};
    static const BT bt[10]={{0.012f,0.3f,0.00135f,0.05f,0.f,0.0016f,0.5f,1.0f,4},{0.030f,0.3f,0.00175f,0.20f,0.f,0.0020f,0.6f,1.6f,5},{0.120f,0.25f,0.0016f,0.80f,0.1f,0.0030f,0.3f,0.5f,9},{0.260f,0.10f,0.0016f,1.00f,0.30f,0.0007f,0.10f,0.75f,12},
      {0.060f,0.3f,0.0016f,0.30f,1.0f,0.0035f,0.7f,0.9f,7},{0.0045f,0.4f,0.0010f,0.0f,0.f,0.0008f,0.9f,0.20f,3},{0.035f,0.4f,0.0014f,0.0f,0.f,0.0020f,1.6f,1.2f,4},{0.075f,0.2f,0.0020f,0.10f,1.0f,0.0050f,1.8f,1.0f,6},{0.24f,0.10f,0.0015f,1.0f,0.f,0.0009f,0.2f,0.8f,11},{0.30f,0.08f,0.0015f,1.0f,0.f,0.0007f,0.2f,0.8f,16}};
    std::vector<float> cum;std::vector<int> triIdx;float tot=0;
    for(size_t i=0;i+2<hair.idx.size();i+=3){const SkinVertex &a=hair.v[hair.idx[i]],&b=hair.v[hair.idx[i+1]],&c=hair.v[hair.idx[i+2]];
      V3 e1{b.p[0]-a.p[0],b.p[1]-a.p[1],b.p[2]-a.p[2]},e2{c.p[0]-a.p[0],c.p[1]-a.p[1],c.p[2]-a.p[2]};V3 cr=vcr(e1,e2);tot+=0.5f*std::sqrt(vdot(cr,cr));cum.push_back(tot);triIdx.push_back((int)i);}
    V3 crown{0.f,eyeY+0.085f,headZ-0.035f};
    auto samp=[&](V3& P,V3& Nn){float r=rnd()*tot;size_t lo=0,hi=cum.size()-1;while(lo<hi){size_t mid=(lo+hi)/2;if(cum[mid]<r)lo=mid+1;else hi=mid;}
      int ti=triIdx[lo];const SkinVertex &A=hair.v[hair.idx[ti]],&B=hair.v[hair.idx[ti+1]],&Cc=hair.v[hair.idx[ti+2]];float u=rnd(),v=rnd();if(u+v>1){u=1-u;v=1-v;}float w=1-u-v;
      P=V3{A.p[0]*w+B.p[0]*u+Cc.p[0]*v,A.p[1]*w+B.p[1]*u+Cc.p[1]*v,A.p[2]*w+B.p[2]*u+Cc.p[2]*v};
      Nn=vnorm(V3{A.n[0]*w+B.n[0]*u+Cc.n[0]*v,A.n[1]*w+B.n[1]*u+Cc.n[1]*v,A.n[2]*w+B.n[2]*u+Cc.n[2]*v});};
    // collision sets: scalp cap for short styles, head+neck+shoulders for long ones
    std::vector<const SkinVertex*> consS,consL;for(size_t i=0;i<hair.v.size();i+=2)consS.push_back(&hair.v[i]);
    for(size_t i=0;i<body.v.size();i+=3)if(body.v[i].p[1]>eyeY-0.40f&&std::fabs(body.v[i].p[0])<0.30f)consL.push_back(&body.v[i]);
    auto keep=[&](V3 np,bool lg,float mg){const std::vector<const SkinVertex*>& C=lg?consL:consS;float bd=1e9f;const SkinVertex* bv=nullptr;
      for(const SkinVertex* v:C){float dx=v->p[0]-np.x,dy=v->p[1]-np.y,dz=v->p[2]-np.z;float d=dx*dx+dy*dy+dz*dz;if(d<bd){bd=d;bv=v;}}
      if(bv){float sdv=(np.x-bv->p[0])*bv->n[0]+(np.y-bv->p[1])*bv->n[1]+(np.z-bv->p[2])*bv->n[2];if(sdv<mg){float k=mg-sdv;np.x+=bv->n[0]*k;np.y+=bv->n[1]*k;np.z+=bv->n[2]*k;}}return np;};
    struct Guide{V3 root,Nn;std::vector<V3> path;};std::vector<Guide> guides[10];
    int cnt[10]={0};for(int n=0;n<3000;n++){V3 P,Nn;samp(P,Nn);int t=0;float dn=cd.hairDensAt(P.x,P.y,P.z,&t);if(dn>0.02f)cnt[std::min(9,t)]++;}
    for(int t=0;t<8;t++){if(cnt[t]<8)continue;const BT& B=bt[t];bool lg=B.len*cd.hairLen>0.05f;int NG=lg?(t==3?260:150):260;
      for(int n=0,tries=0;n<NG&&tries<NG*30;tries++){V3 P,Nn;samp(P,Nn);int tt=0;float dn=cd.hairDensAt(P.x,P.y,P.z,&tt);if(dn<0.02f||tt!=t)continue;n++;
        float len=B.len*(1.f+B.lv*(rnd()-0.5f))*cd.hairLen;V3 fl=vsub(P,crown);fl=vsub(fl,vmul(Nn,vdot(fl,Nn)));fl=vnorm(fl);
        {float uf[3];if(cd.flowAt(P.x,P.y,P.z,uf)){V3 u{uf[0],uf[1],uf[2]};u=vnorm(vsub(u,vmul(Nn,vdot(u,Nn))));fl=vnorm(vadd(vmul(fl,0.15f),vmul(u,0.85f)));}else if(cd.partX>-5.f){float sdp=P.x>cd.partX?1.f:-1.f;fl=vnorm(vadd(fl,V3{sdp*0.9f,0.f,0.f}));}}
       
        float gk=std::min(1.f,B.grav);V3 d=vnorm(vadd(vmul(Nn,B.up),vmul(fl,0.9f-0.6f*gk)));Guide G;G.root=vadd(P,vmul(Nn,0.0012f));G.Nn=Nn;G.path.resize(B.K);G.path[0]=G.root;float seg=len/(B.K-1);float curl=(rnd()-0.5f)*0.10f*(1.f+2.f*B.curl);
        for(int i=1;i<B.K;i++){float f=(float)i/(B.K-1);d=vnorm(vadd(d,vadd(vmul(fl,0.10f*(1.f-0.8f*gk)),V3{curl*std::sin(f*4.f+n),-B.grav*1.6f*std::pow(f,1.2f)*0.55f,curl*std::cos(f*3.f)})));
          G.path[i]=keep(vadd(G.path[i-1],vmul(d,seg)),lg,lg?0.0035f:0.0012f);}
        guides[t].push_back(G);}}
    int NCH=(int)(46000*cd.hairDens);
    auto hsh=[&](V3 p){int ix=(int)std::floor(p.x*250.f),iy=(int)std::floor(p.y*250.f),iz=(int)std::floor(p.z*250.f);unsigned q=(unsigned)(ix*73856093)^(unsigned)(iy*19349663)^(unsigned)(iz*83492791);q^=q>>13;q*=0x5bd1e995u;q^=q>>15;return (q&0xffff)/65535.f;};
    struct Kid{V3 P,Nn;int t;float dn;};std::vector<Kid> kids;
    for(int n=0;n<NCH;n++){V3 P,Nn;samp(P,Nn);int t=0;float dn=cd.hairDensAt(P.x,P.y,P.z,&t);t=std::min(9,t);if(dn<0.02f||(t<8&&guides[t].empty()))continue;const BT& B=bt[t];
      float e=std::max(0.f,std::min(1.f,(dn+0.30f*(hsh(P)-0.5f))/0.7f));e=e*e*(3.f-2.f*e);   // feathered, irregular edge of the painted area
      float pr=std::min(1.f,e*B.dens*(B.K>=9?0.4f:1.f));if(rnd()>pr)continue;kids.push_back({P,Nn,t,dn});}
    // vertex budget: keep the hair light enough for phones, thicken the remaining strands to keep coverage
    float vb=0;for(auto& kd:kids)vb+=2.f*bt[kd.t].K;const float kBudget=430000.f;float keepP=vb>kBudget?kBudget/vb:1.f;float wMul=std::min(1.8f,1.f/std::sqrt(keepP));
    for(auto& kd:kids){if(keepP<1.f&&rnd()>keepP)continue;V3 P=kd.P,Nn=kd.Nn;int t=kd.t;float dn=kd.dn;const BT& B=bt[t];
      if(t>=8){   // ponytail / braid: strands gather at the tie point and hang as one bundle
        V3 T=cd.hasTie?V3{cd.tie[0],cd.tie[1],cd.tie[2]}:V3{0.f,eyeY+0.07f,headZ-0.10f};int K=B.K;float ft=0.36f;float Lt=B.len*cd.hairLen*(0.94f+0.12f*rnd());
        std::vector<V3> path(K),on(K);float ang=rnd()*6.28f,rr=0.0125f*std::sqrt(rnd());int bn=(int)(rnd()*3.f)%3;V3 root=vadd(P,vmul(Nn,0.0010f));
        for(int i=0;i<K;i++){float f=(float)i/(K-1);V3 q;
          if(f<=ft){float u=f/ft;u=u*u*(3.f-2.f*u);q=vadd(vadd(vmul(root,1.f-u),vmul(T,u)),vmul(Nn,0.006f*std::sin(u*3.14159f)));q=keep(q,true,0.003f);}
          else{float u=(f-ft)/(1.f-ft);float spr=rr*std::min(1.f,u*4.f)*(1.f-0.35f*u*u);V3 o{std::cos(ang)*spr,0.f,std::sin(ang)*spr};
            if(t==9){float s=Lt*u,w=6.2832f/0.055f;float A=0.0085f*std::min(1.f,u*5.f);float ph=s*w+bn*2.094f;o=vadd(vmul(o,0.35f),V3{A*std::sin(ph),0.f,A*0.6f*std::cos(ph)});}
            q=vadd(vadd(T,V3{0.f,-Lt*u,-0.012f*std::sin(u*3.14159f)}),o);q=keep(q,true,0.003f);}
          path[i]=q;}
        path[0]=vadd(P,vmul(Nn,0.0008f));for(int i=0;i<K;i++)on[i]=vnorm(vsub(path[i],hc));
        float tr=rnd();int tint=tr<0.30f?0:(tr<0.85f?1:2);if(cd.hairCol2[t]&&cd.hairMode[t]==0){float mx=cd.hairMix[t];tint=tr<mx?2:(tr<mx+0.18f?1:0);}
        int depth=rnd()<0.5f?1:2;int grp=depth*3+tint;buildCard(pst[t][grp],pTip[t][grp],path,on,B.wid*wMul*(0.8f+0.4f*rnd()),0.f,1.f,0.65f,depth==1?0.70f:1.0f,0.50f);continue;}
      const auto& GV=guides[t];int gi=0;float bd=1e9f;for(int q=0;q<(int)GV.size();q++){V3 dv=vsub(GV[q].root,P);float dd=vdot(dv,dv);if(dd<bd){bd=dd;gi=q;}}
      const Guide& G=GV[gi];float rd=rnd();int depth=rd<0.30f?0:(rd<0.65f?1:2);float lenS=t==3?(0.78f+0.10f*depth)*(0.97f+0.06f*rnd()):(depth==0?0.62f:depth==1?0.88f:1.08f)*(0.90f+0.2f*rnd());
      lenS*=0.55f+0.45f*std::max(0.f,std::min(1.f,(dn-0.05f)/0.45f));float tr=rnd();int tint=tr<0.30f?0:(tr<0.85f?1:2);if(cd.hairCol2[t]&&cd.hairMode[t]==0){float mx=cd.hairMix[t];tint=tr<mx?2:(tr<mx+0.18f?1:0);}int grp=depth*3+tint;bool lg=B.len*cd.hairLen>0.05f;
      V3 off=vsub(P,G.root);float clump=t==3?0.22f*(0.8f+0.4f*rnd()):(0.75f+(0.08f-0.75f)*cd.hairClump)*(0.8f+0.4f*rnd());int K=B.K;
      std::vector<V3> path(K),on(K);float frz=(t==3?0.0007f:B.frz)*cd.hairFrizz;float ph=rnd()*6.28f,ph2=rnd()*6.28f;float curlA=B.curl>0.f?(0.0030f+0.0050f*B.curl)*(0.6f+0.8f*rnd()):0.f;float cf=14.f+10.f*B.curl;
      for(int i=0;i<K;i++){float f=(float)i/(K-1);V3 gp=vadd(G.root,vmul(vsub(G.path[i],G.root),lenS));
        float oFac=1.f-(1.f-clump)*std::pow(f,0.8f);V3 q=vadd(gp,vmul(off,oFac));
        q=vadd(q,V3{frz*f*std::sin(ph+f*7.f)+curlA*f*std::sin(f*cf+ph2),frz*f*std::sin(ph2+f*5.f),frz*f*std::cos(ph+f*6.f)+curlA*f*std::cos(f*cf+ph2)});
        path[i]=keep(q,lg,lg?0.0035f+0.0010f*depth:0.0012f+0.0008f*depth);}
      path[0]=vadd(P,vmul(Nn,0.0008f+0.0012f*depth));
      for(int i=0;i<K;i++)on[i]=vnorm(vsub(path[i],hc));
      buildCard(pst[t][grp],pTip[t][grp],path,on,B.wid*wMul*(t==3?1.15f:1.f)*(0.8f+0.4f*rnd())*(0.78f+0.22f*std::max(0.f,std::min(1.f,dn*1.5f))),0.f,1.f,0.65f,depth==0?0.40f:depth==1?0.70f:1.0f,0.50f);}
  }
  if(cd.hair==6)hair.idx.clear();   // painted hair = strands only (skin shows through where sparse)
  // eyebrows: individual short hairs along the brow arch, growing up/inward at the head and flattening outward
  {std::vector<V3> faceV;for(size_t i=0;i<body.v.size();i++){const SkinVertex& s=body.v[i];if(s.p[2]>headZ-0.01f&&std::fabs(s.p[1]-eyeY)<0.12f&&std::fabs(s.p[0])<0.12f)faceV.push_back(V3{s.p[0],s.p[1],s.p[2]});}
   auto surfZ=[&](float x,float y,float& z){float sw=0,sz=0;for(const V3& q:faceV){float dx=q.x-x,dy=q.y-y;float dd=std::sqrt(dx*dx+dy*dy);if(dd<0.008f){float w=1.f-dd/0.008f;w*=w;sw+=w;sz+=w*q.z;}}if(sw<1e-5f)return false;z=sz/sw;return true;};
   for(int sd=0;sd<2;sd++){Vec3 e=sd?eR:eL;float sgn=sd?-1.f:1.f;
     for(int n=0;n<(int)(260*cd.browK);n++){float t=-0.88f+1.88f*std::pow(rnd(),0.85f);float dx=t*0.029f;
       float yc=e.y+0.0165f+0.004f*std::max(0.f,1.f-std::fabs(dx+0.002f)/0.026f)+0.003f*std::max(0.f,-dx/0.026f);
       float h=0.0085f*(1.f-std::pow(std::fabs(t),3.f))*(t>0?1.f-0.45f*t:1.f);float y0=yc+(rnd()-0.5f)*h;float x0=e.x+dx*sgn;
       float ang=78.f+(-8.f-78.f)*((t+1.f)*0.5f)+ (rnd()-0.5f)*18.f;float a=ang*3.14159265f/180.f;
       float len=0.011f+0.006f*rnd()+0.002f*(1.f-std::fabs(t));
       std::vector<V3> path(4),on(4);bool ok=true;
       for(int i=0;i<4;i++){float f=(float)i/3.f;float aa=a-0.45f*f*(a>0?1.f:0.f)-0.25f*f;float x=x0+sgn*std::cos(aa)*len*f;float y=y0+std::sin(aa)*len*f;float z;if(!surfZ(x,y,z)){ok=false;break;}path[i]=V3{x,y,z+0.0007f+0.0006f*f};on[i]=V3{0.f,0.f,1.f};}
       if(!ok)continue;buildCard(cardsB,tipB,path,on,0.0036f*(0.75f+0.5f*cd.browK),0.f,1.f,0.45f,0.95f,0.55f);}}}
  // strand texture: many fine strands per card, root-dark -> lighter tips, strongly varied brightness, tapering to points (alpha-cut)
  unsigned hairTex=0;
  {const int TW=512,TH=1024,S=26;std::vector<unsigned char> img((size_t)TW*TH*4);unsigned sd=99991u;auto rr=[&](){sd=sd*1664525u+1013904223u;return ((sd>>8)&0xffff)/65535.f;};
   struct St{float c,ph,fr,am,hw,len,br;};std::vector<St> st(S+2);
   for(int k=0;k<S+2;k++){st[k]={(k-0.5f)/S+0.012f*(rr()-0.5f),rr()*6.28f,2.f+4.f*rr(),0.008f+0.016f*rr(),0.34f/S*(0.8f+0.5f*rr()),0.60f+0.40f*rr(),0.45f+0.85f*rr()};}
   for(int y=0;y<TH;y++){float v=(y+0.5f)/TH;for(int x=0;x<TW;x++){float u=(x+0.5f)/TW;float a=0,br=0;
       int k0=(int)std::floor(u*S+0.5f);for(int k=std::max(0,k0-1);k<=std::min(S+1,k0+1);k++){const St& s=st[k];if(v>s.len)continue;float cx=s.c+s.am*std::sin(v*s.fr+s.ph);float tap=1.f-std::pow(v/s.len,2.2f)*0.92f;float hw=s.hw*tap*(v<0.03f?0.6f+v*13.f:1.f);float dd=std::fabs(u-cx);float cov=1.f-std::min(1.f,std::max(0.f,(dd-hw*0.50f)/(hw*0.50f+1e-5f)));
         if(cov>a){a=cov;br=s.br*(1.f-0.35f*dd/(hw+1e-5f)*0.5f);}}
       float root=0.42f+0.58f*sstep(v/0.40f);float tipL=1.f+0.18f*sstep((v-0.65f)/0.35f);float val=std::min(1.f,br*root*tipL);
       unsigned char* q=&img[((size_t)y*TW+x)*4];q[0]=q[1]=q[2]=(unsigned char)(val*255.f);q[3]=(unsigned char)(a>0.5f?255:0);}}
   hairTex=r.createTexture(img.data(),TW,TH);}
  unsigned stripTex=0;
  {const int W=32,H=256;std::vector<unsigned char> im((size_t)W*H*4);for(int y=0;y<H;y++){float v=(y+0.5f)/H;for(int x=0;x<W;x++){float u=(x+0.5f)/W;float c=std::fabs(2.f*u-1.f);float round_=1.f-0.30f*c*c;float root=0.50f+0.50f*sstep(v/0.45f);float tipL=1.f+0.15f*sstep((v-0.7f)/0.3f);float val=std::min(1.f,round_*root*tipL);unsigned char* q=&im[((size_t)y*W+x)*4];q[0]=q[1]=q[2]=(unsigned char)(val*255.f);q[3]=(unsigned char)(255.f*std::min(1.f,std::max(0.f,(0.94f-c)/0.28f)));}}stripTex=r.createTexture(im.data(),W,H);}
  // eyes: white ball + iris
  auto sphere=[&](Mb& m,Vec3 c,Vec3 rr,int jt){uint32_t base=(uint32_t)m.v.size();int seg=16,rings=10;for(int j=0;j<=rings;j++){float ph=3.14159265f*j/rings;for(int i=0;i<=seg;i++){float th=6.2831853f*i/seg;SkinVertex s{};Vec3 n{std::sin(ph)*std::cos(th),std::cos(ph),std::sin(ph)*std::sin(th)};s.p[0]=c.x+n.x*rr.x;s.p[1]=c.y+n.y*rr.y;s.p[2]=c.z+n.z*rr.z;s.n[0]=n.x;s.n[1]=n.y;s.n[2]=n.z;s.uv[0]=(float)i/seg;s.uv[1]=(float)j/rings;s.j[0]=(unsigned char)jt;s.w[0]=1;m.v.push_back(s);}}
    for(int j=0;j<rings;j++)for(int i=0;i<seg;i++){uint32_t a=base+j*(seg+1)+i,b=a+1,c2=a+seg+1,dd=c2+1;m.idx.push_back(a);m.idx.push_back(c2);m.idx.push_back(b);m.idx.push_back(b);m.idx.push_back(c2);m.idx.push_back(dd);}};
  (void)jEyeR;for(int sd=0;sd<2;sd++){Vec3 e=sd?eR:eL;sphere(eyeW,e,{0.0122f,0.0122f,0.0122f},jHead);sphere(iris,{e.x,e.y,e.z+0.0090f},{0.0066f,0.0066f,0.0042f},jHead);}
  // ---- mouth interior: dark cavity, upper/lower teeth, tongue (lower parts follow the jaw via the same morph deltas)
  Mb teethU,teethL,tongue,cavity;Vec3 lipC{0,0,0};float lipFront=0;Vec3 jawD{0,0,0};bool haveMouth=false;
  {auto itc=d.T.find("x/mouth-compression"),ito=d.T.find("x/mouth-open");
   if(itc!=d.T.end()&&ito!=d.T.end()){const Tgt& tc=itc->second;float mx=0;std::vector<float> mag(tc.i.size());
     for(size_t e=0;e<tc.i.size();e++){float a=tc.d[e*3],b2=tc.d[e*3+1],c2=tc.d[e*3+2];mag[e]=std::sqrt(a*a+b2*b2+c2*c2);mx=std::max(mx,mag[e]);}
     double sx=0,sy=0,sz=0;int n=0;float zmax=-1e9f;
     for(size_t e=0;e<tc.i.size();e++){if(mag[e]<0.55f*mx)continue;uint32_t v=tc.i[e];float x=pos[v*3],y=pos[v*3+1],z=pos[v*3+2];if(std::fabs(x)>0.05f)continue;sx+=x;sy+=y;sz+=z;n++;if(std::fabs(x)<0.008f)zmax=std::max(zmax,z);}
     if(n>6){lipC={(float)(sx/n),(float)(sy/n),(float)(sz/n)};lipFront=zmax>-1e8f?zmax:lipC.z;haveMouth=true;
       // jaw displacement = mean open-delta of vertices around the lower lip / chin front
       const Tgt& to=ito->second;float k=to.sc/32767.f;double dx=0,dy=0,dz=0;int m=0;
       for(size_t e=0;e<to.i.size();e++){uint32_t v=to.i[e];float x=pos[v*3],y=pos[v*3+1],z=pos[v*3+2];if(std::fabs(x)<0.012f&&y<lipC.y&&y>lipC.y-0.03f&&z>lipC.z-0.02f){dx+=to.d[e*3]*k;dy+=to.d[e*3+1]*k;dz+=to.d[e*3+2]*k;m++;}}
       if(m>0)jawD={(float)(dx/m)*0.1f,(float)(dy/m)*0.1f,(float)(dz/m)*0.1f};}}}
  if(std::getenv("SABAK_HDBG"))fprintf(stderr,"mouth ok=%d lip=(%.3f %.3f %.3f) front=%.3f eyeY=%.3f jawD=(%.4f %.4f %.4f)\n",haveMouth,lipC.x,lipC.y,lipC.z,lipFront,eyeY,jawD.x,jawD.y,jawD.z);
  if(haveMouth){
    float depth=std::max(0.02f,lipFront-lipC.z+0.022f);float zc=lipFront-0.013f;   // mouth centre plane just behind the lips
    auto ell=[&](Mb& m,Vec3 c,Vec3 rr){sphere(m,c,rr,jHead);};
    // cavity: big dark ellipsoid behind the lips (inside-facing look comes from dark matte colour)
    ell(cavity,{lipC.x,lipC.y,zc-0.040f},{0.034f,0.020f,0.040f});
    // teeth arch: ellipsoids along a curve
    const int NU=12,NL=12;
    for(int i=0;i<NU;i++){float u=(i+0.5f)/NU*2.f-1.f;float x=u*0.0285f;float w=(1.f-0.35f*std::fabs(u));float z=zc-0.0085f-0.020f*u*u;
      ell(teethU,{lipC.x+x,lipC.y+0.0022f,z},{0.0024f*w+0.0006f,0.0062f*w+0.0010f,0.0020f});}
    for(int i=0;i<NL;i++){float u=(i+0.5f)/NL*2.f-1.f;float x=u*0.0260f;float w=(1.f-0.30f*std::fabs(u));float z=zc-0.0075f-0.018f*u*u;
      ell(teethL,{lipC.x+x,lipC.y-0.0042f,z},{0.0020f*w+0.0006f,0.0052f*w+0.0010f,0.0018f});}
    // gums
    ell(teethU,{lipC.x,lipC.y+0.0105f,zc-0.0125f},{0.029f,0.0040f,0.0075f});ell(teethL,{lipC.x,lipC.y-0.0120f,zc-0.0115f},{0.026f,0.0040f,0.0070f});
    // tongue: flat ellipsoid on the lower jaw
    ell(tongue,{lipC.x,lipC.y-0.0095f,zc-0.0150f},{0.0185f,0.0058f,0.0195f});
  }
  // ---- facial hair (Hair Studio): stubble / short / full beard / moustache, grown from face triangles
  Mb beardS[2];std::vector<float> tipBd[2];
  if(haveMouth&&cd.beard>0){
    auto sm=[&](float a,float b,float x){float t=std::min(1.f,std::max(0.f,(x-a)/(b-a)));return t*t*(3-2*t);};
    int st=cd.beard;  // 1 stubble 2 short 3 full 4 moustache
    auto zoneW=[&](float x,float y,float z)->float{float ax=std::fabs(x),dy=y-lipC.y;if(z<lipC.z-0.085f)return 0.f;float w=0.f;
      float mous=(dy>0.003f&&dy<0.024f&&ax<0.031f)?(1.f-sm(0.018f,0.031f,ax))*sm(0.003f,0.008f,dy)*(1.f-sm(0.018f,0.024f,dy)):0.f;
      float chin=(dy<-0.010f&&dy>-0.074f&&ax<0.042f)?sm(-0.010f,-0.020f,dy)*(1.f-sm(-0.062f,-0.074f,dy))*(1.f-sm(0.026f,0.042f,ax)):0.f;
      float cheek=(dy>-0.070f&&dy<0.038f&&ax>0.022f&&ax<0.082f)?sm(0.020f,0.034f,ax)*(1.f-sm(0.060f,0.082f,ax))*(1.f-sm(0.010f,0.038f,dy))*sm(-0.070f,-0.040f,dy):0.f;
      float lipsClear=(std::fabs(dy)<0.008f&&ax<0.027f)?0.f:1.f;
      if(st==4)w=mous;else if(st==2)w=std::max(chin,std::max(mous,cheek*0.55f));else w=std::max(chin,std::max(mous,cheek));
      return w*lipsClear;};
    std::vector<float> cum;std::vector<int> tris;float tot=0;
    for(size_t i=0;i+2<body.idx.size();i+=3){const SkinVertex &a=body.v[body.idx[i]],&b=body.v[body.idx[i+1]],&c2=body.v[body.idx[i+2]];
      float cx=(a.p[0]+b.p[0]+c2.p[0])/3,cy=(a.p[1]+b.p[1]+c2.p[1])/3,cz=(a.p[2]+b.p[2]+c2.p[2])/3;float w=zoneW(cx,cy,cz);if(w<0.04f)continue;
      V3 e1{b.p[0]-a.p[0],b.p[1]-a.p[1],b.p[2]-a.p[2]},e2{c2.p[0]-a.p[0],c2.p[1]-a.p[1],c2.p[2]-a.p[2]};V3 cr=vcr(e1,e2);tot+=0.5f*std::sqrt(vdot(cr,cr))*w;cum.push_back(tot);tris.push_back((int)i);}
    int N=cum.empty()?0:(st==1?15000:st==2?12000:st==3?16000:4200);
    for(int n=0;n<N;n++){float r0=rnd()*tot;size_t lo=0,hi=cum.size()-1;while(lo<hi){size_t mid=(lo+hi)/2;if(cum[mid]<r0)lo=mid+1;else hi=mid;}
      int ti=tris[lo];const SkinVertex &A=body.v[body.idx[ti]],&B=body.v[body.idx[ti+1]],&Cc=body.v[body.idx[ti+2]];float u=rnd(),v=rnd();if(u+v>1){u=1-u;v=1-v;}float w=1-u-v;
      V3 P{A.p[0]*w+B.p[0]*u+Cc.p[0]*v,A.p[1]*w+B.p[1]*u+Cc.p[1]*v,A.p[2]*w+B.p[2]*u+Cc.p[2]*v};
      V3 Nn=vnorm(V3{A.n[0]*w+B.n[0]*u+Cc.n[0]*v,A.n[1]*w+B.n[1]*u+Cc.n[1]*v,A.n[2]*w+B.n[2]*u+Cc.n[2]*v});
      float zw=zoneW(P.x,P.y,P.z);if(rnd()>zw)continue;
      float dy=P.y-lipC.y;bool mous=dy>0.0f;
      float len=st==1?0.0013f+0.0008f*rnd():st==2?(0.009f+0.005f*rnd()):st==3?(mous?0.016f:(dy<-0.030f?0.032f:0.020f))*(0.8f+0.4f*rnd()):(0.011f+0.004f*rnd());
      V3 down{0.f,-1.f,0.f};V3 dir=vsub(down,vmul(Nn,vdot(down,Nn)));
      if(mous)dir=vadd(dir,V3{(P.x>0?1.f:-1.f)*0.55f,-0.2f,0.f});else dir=vadd(dir,V3{-P.x*5.f,0.f,0.f});
      dir=vnorm(vadd(vmul(vnorm(dir),0.8f),vmul(Nn,st==1?0.55f:0.30f)));
      if(st==3&&dy<-0.030f)dir=vnorm(vadd(dir,V3{0.f,-0.2f,0.25f}));
      const int KK=4;std::vector<V3> path(KK),on(KK,Nn);path[0]=vadd(P,vmul(Nn,0.0004f));V3 d=dir;float seg=len/(KK-1);
      for(int i=1;i<KK;i++){float f=(float)i/(KK-1);d=vnorm(vadd(d,V3{0.2f*(rnd()-0.5f),-0.15f*f*(st>=2?1.f:0.2f),0.2f*(rnd()-0.5f)}));path[i]=vadd(path[i-1],vmul(d,seg));}
      int g=rnd()<0.5f?0:1;buildCard(beardS[g],tipBd[g],path,on,st==1?0.0009f:0.0013f,0.f,1.f,0.6f,0.85f,0.45f);}
  }
  // assemble
  std::vector<unsigned char> white{255,255,255,255};unsigned wt=r.createTexture(white.data(),1,1);
  struct Part{Mb* m;unsigned col;};unsigned skin=cd.col[0];
  auto darker=[&](unsigned c,float k){return ((unsigned)(((c>>16)&255)*k)<<16)|((unsigned)(((c>>8)&255)*k)<<8)|(unsigned)((c&255)*k);};
  // ---- rig extension: twist bones for every human; with cd.hiRig also toes + a facial bone set (all skinned, exported with the model)
  std::vector<Vec3> allHp=hp;
  auto addBone=[&](const std::string& nm,int par,Vec3 head){int ti=(int)out.nodeName.size();out.nodeName.push_back(nm);out.parent.push_back(par);TRS tr;Vec3 pp=par>=0?allHp[par]:Vec3{0,0,0};tr.t={head.x-pp.x,head.y-pp.y,head.z-pp.z};out.rest.push_back(tr);out.joints.push_back(ti);out.ibm.push_back(Mat4::translate({-head.x,-head.y,-head.z}));allHp.push_back(head);return ti;};
  auto dl3=[](Vec3 a,Vec3 b){return Vec3{a.x-b.x,a.y-b.y,a.z-b.z};};auto ln3=[](Vec3 a){return std::sqrt(a.x*a.x+a.y*a.y+a.z*a.z);};auto dot3=[](Vec3 a,Vec3 b){return a.x*b.x+a.y*b.y+a.z*b.z;};
  // move part of a vertex's weight on parentJ to other bones: fr = (bone, fraction of that weight)
  auto transfer=[&](SkinVertex& v,int parentJ,std::vector<std::pair<int,float>> fr){int slot=-1;for(int k=0;k<4;k++)if(v.j[k]==parentJ&&v.w[k]>0.f)slot=k;if(slot<0)return;
    std::sort(fr.begin(),fr.end(),[](const std::pair<int,float>& x,const std::pair<int,float>& y){return x.second>y.second;});float w=v.w[slot];float given=0;
    std::vector<int> freeS;for(int k=0;k<4;k++)if(k!=slot&&v.w[k]<=0.f)freeS.push_back(k);size_t u=0;
    for(auto& f:fr){if(f.second<0.01f)continue;if(u>=freeS.size())break;int k=freeS[u++];v.j[k]=(unsigned char)f.first;v.w[k]=w*f.second;given+=f.second;}
    if(given>0.f)v.w[slot]=w*std::max(0.f,1.f-given);};
  std::vector<Mb*> skinMbs={&body,&shirt,&pants,&shoes,&jacket};
  struct Con{int bone;float c,hw;};
  auto distribute=[&](int parentJ,Vec3 A,Vec3 B,std::vector<Con> cons,float pc,float phw){Vec3 ax=dl3(B,A);float al=ln3(ax);if(al<1e-6f)return;ax=ax*(1/al);
    for(Mb* mb:skinMbs)for(auto& v:mb->v){float tt=dot3(Vec3{v.p[0]-A.x,v.p[1]-A.y,v.p[2]-A.z},ax)/al;if(tt<-0.15f||tt>1.15f)continue;float pw=std::max(0.f,1.f-std::fabs(tt-pc)/phw),sum=pw;std::vector<float> fw;for(auto& c:cons){float q=std::max(0.f,1.f-std::fabs(tt-c.c)/c.hw);fw.push_back(q);sum+=q;}
      if(sum<1e-4f)continue;std::vector<std::pair<int,float>> fr;for(size_t i=0;i<cons.size();i++)fr.push_back({cons[i].bone,fw[i]/sum});transfer(v,parentJ,fr);}};
  auto jb=[&](const char* n){for(size_t i=0;i<nb;i++)if(d.bones[i].name==n)return (int)i;return -1;};
  for(int sd=0;sd<2;sd++){const char* S=sd?".R":".L";std::string ua=std::string("upperarm01")+S,la=std::string("lowerarm01")+S,wr=std::string("wrist")+S,ul=std::string("upperleg01")+S,ll=std::string("lowerleg01")+S,ft=std::string("foot")+S;
    int iua=jb(ua.c_str()),ila=jb(la.c_str()),iwr=jb(wr.c_str()),iul=jb(ul.c_str()),ill=jb(ll.c_str()),ift=jb(ft.c_str());
    auto at=[&](int a,int b,float t){return allHp[a]+(allHp[b]-allHp[a])*t;};
    if(ila>=0&&iwr>=0){int t1=addBone(std::string("twist_fore")+S,ila,at(ila,iwr,0.5f));distribute(ila,hp[ila],hp[iwr],{{t1,0.6f,0.5f}},0.f,0.7f);}
    if(cd.hiRig){
      if(iua>=0&&ila>=0){int t1=addBone(std::string("twist_upa1")+S,iua,at(iua,ila,0.12f)),t2=addBone(std::string("twist_upa2")+S,iua,at(iua,ila,0.55f));distribute(iua,hp[iua],hp[ila],{{t1,0.12f,0.5f},{t2,0.55f,0.5f}},1.f,0.55f);}
      if(iul>=0&&ill>=0){int t1=addBone(std::string("twist_thi1")+S,iul,at(iul,ill,0.12f)),t2=addBone(std::string("twist_thi2")+S,iul,at(iul,ill,0.55f));distribute(iul,hp[iul],hp[ill],{{t1,0.12f,0.5f},{t2,0.55f,0.5f}},1.f,0.55f);}
      if(ill>=0&&ift>=0){int t1=addBone(std::string("twist_calf")+S,ill,at(ill,ift,0.5f));distribute(ill,hp[ill],hp[ift],{{t1,0.6f,0.5f}},0.f,0.7f);}
      // toes: five bones per foot spread across the forefoot, medial -> lateral
      if(ift>=0){Vec3 ankle=hp[ift],ball=joint(d.bones[ift].tail);Vec3 fd=dl3(ball,ankle);fd.y=0;float fl=ln3(fd);if(fl>1e-6f){fd=fd*(1/fl);float bp=dot3(Vec3{ball.x,0,ball.z},fd);float xmn=1e9f,xmx=-1e9f;
          for(Mb* mb:skinMbs)for(auto& v:mb->v){bool onFoot=false;for(int k=0;k<4;k++)if(v.j[k]==ift&&v.w[k]>0.3f)onFoot=true;if(!onFoot)continue;float pr=dot3(Vec3{v.p[0],0,v.p[2]},fd);if(pr>bp+0.01f*Hh&&v.p[1]<ankle.y+0.02f*Hh){xmn=std::min(xmn,v.p[0]);xmx=std::max(xmx,v.p[0]);}}
          if(xmx>xmn){float med=(ball.x>hp[0].x)?1.f:-1.f;int tb[5];float cxk[5];for(int k=0;k<5;k++){float u=(k+0.5f)/5.f;cxk[k]=med>0?xmn+(xmx-xmn)*(1.f-u):xmn+(xmx-xmn)*u;tb[k]=addBone(std::string("toe")+char('1'+k)+S,ift,Vec3{cxk[k],ball.y,ball.z});}
            float wk=(xmx-xmn)/5.f;
            for(Mb* mb:skinMbs)for(auto& v:mb->v){float pr=dot3(Vec3{v.p[0],0,v.p[2]},fd);float s=(pr-bp)/(0.035f*Hh);if(s<=0.f)continue;s=std::min(1.f,s);s=s*s*(3-2*s)*0.95f;
              std::vector<std::pair<int,float>> fr;for(int k=0;k<5;k++){float q=std::max(0.f,1.f-std::fabs(v.p[0]-cxk[k])/(wk*1.1f));if(q>0)fr.push_back({tb[k],q});}float sm=0;for(auto& f:fr)sm+=f.second;if(sm<=0)continue;for(auto& f:fr)f.second=f.second/sm*s;transfer(v,ift,fr);}}}}
    }
  }
  if(cd.hiRig){
    int jH=jHead,jJ=jb("jaw");float cxm=hp[0].x;
    auto lmark=[&](const char* tn,int sgn,float frac)->Vec3{auto it=d.T.find(tn);if(it==d.T.end()||it->second.i.empty())return Vec3{0,0,0};std::vector<std::pair<float,uint32_t>> c;const Tgt& t=it->second;
      for(size_t e=0;e<t.i.size();e++){uint32_t vi=t.i[e];float x=pos[vi*3]-cxm;if(sgn==1&&x<=0)continue;if(sgn==2&&x>=0)continue;if(sgn==3&&std::fabs(x)>0.03f*Hh)continue;float m=(float)(std::abs(t.d[e*3])+std::abs(t.d[e*3+1])+std::abs(t.d[e*3+2]));c.push_back({m,vi});}
      if(c.empty())return Vec3{0,0,0};std::sort(c.begin(),c.end(),[](const std::pair<float,uint32_t>& a,const std::pair<float,uint32_t>& b){return a.first>b.first;});size_t n=std::max<size_t>(3,(size_t)(c.size()*frac));n=std::min(n,c.size());Vec3 m{0,0,0};for(size_t i=0;i<n;i++){m.x+=pos[c[i].second*3];m.y+=pos[c[i].second*3+1];m.z+=pos[c[i].second*3+2];}return Vec3{m.x/n,m.y/n,m.z/n};};
    float eyeSide=(allHp[jEyeL].x>cxm)?1.f:-1.f;  // +1 when the character's left eye is on +x
    auto sideOf=[&](int sd){return sd==0?(eyeSide>0?1:2):(eyeSide>0?2:1);};   // sd 0 = L
    struct FB{std::string name;int par;Vec3 at;float r;float k;};std::vector<FB> fb;
    for(int sd=0;sd<2;sd++){const char* S=sd?".R":".L";const char* lr=sd?"right":"left";int se=sideOf(sd);int je=sd?jEyeR:jEyeL;Vec3 eh=allHp[je];
      fb.push_back({std::string("lid_up")+S,jH,Vec3{eh.x,eh.y+0.0075f*Hh,eh.z+0.0035f*Hh},0.006f*Hh,0.9f});fb.push_back({std::string("lid_lo")+S,jH,Vec3{eh.x,eh.y-0.0075f*Hh,eh.z+0.0035f*Hh},0.006f*Hh,0.9f});
      fb.push_back({std::string("brow_in")+S,jH,lmark((std::string("x/eyebrows-")+lr+"-inner-up").c_str(),0,0.1f),0.011f*Hh,0.85f});
      fb.push_back({std::string("brow_mid")+S,jH,lmark((std::string("x/eyebrows-")+lr+"-up").c_str(),0,0.1f),0.011f*Hh,0.85f});
      fb.push_back({std::string("brow_out")+S,jH,lmark((std::string("x/eyebrows-")+lr+"-extern-up").c_str(),0,0.1f),0.011f*Hh,0.85f});
      fb.push_back({std::string("cheek")+S,jH,lmark(sd==0?"cheek/l-cheek-volume-incr":"cheek/r-cheek-volume-incr",0,0.1f),0.02f*Hh,0.8f});
      fb.push_back({std::string("lip_corner")+S,jJ,lmark("x/mouth-corner-puller",se,0.08f),0.009f*Hh,0.9f});
      fb.push_back({std::string("nostril")+S,jH,lmark((std::string("x/nose-")+lr+"-dilatation").c_str(),0,0.1f),0.008f*Hh,0.85f});
      fb.push_back({std::string("ear")+S,jH,lmark(sd==0?"ears/l-ear-scale-incr":"ears/r-ear-scale-incr",0,0.1f),0.018f*Hh,0.85f});}
    Vec3 lu=lmark("x/mouth-upward-retraction",3,0.1f),ll2=lmark("x/mouth-depression-retraction",3,0.1f);
    fb.push_back({"lip_up",jH,lu,0.010f*Hh,0.9f});fb.push_back({"lip_lo",jJ,ll2,0.010f*Hh,0.9f});fb.push_back({"nose_tip",jH,lmark("nose/nose-volume-incr",3,0.08f),0.009f*Hh,0.85f});fb.push_back({"chin",jJ,lmark("chin/chin-prominent-incr",3,0.08f),0.014f*Hh,0.85f});
    for(auto& f:fb){if(f.at.x==0&&f.at.y==0&&f.at.z==0)continue;int bi=addBone(f.name,f.par,f.at);
      for(auto& v:body.v){bool has=false;for(int k=0;k<4;k++)if(v.j[k]==f.par&&v.w[k]>0.f)has=true;if(!has)continue;float dd=ln3(Vec3{v.p[0]-f.at.x,v.p[1]-f.at.y,v.p[2]-f.at.z})/f.r;if(dd>=1.f)continue;float g=1.f-dd;g=g*g*(3-2*g)*f.k;transfer(v,f.par,{{bi,g}});}}
    Vec3 M=(lu+ll2)*0.5f;if(M.x!=0||M.y!=0){int t1=addBone("tongue1",jJ,Vec3{M.x,M.y-0.004f*Hh,M.z-0.030f*Hh});int t2=addBone("tongue2",t1,Vec3{M.x,M.y-0.004f*Hh,M.z-0.016f*Hh});addBone("tongue3",t2,Vec3{M.x,M.y-0.003f*Hh,M.z-0.003f*Hh});}
    // per-vertex skin masks (vertex colour on the body mesh): R = stubble, G = eye-socket shading, B = redness / translucency (ears, nose, lips, flush)
    {Vec3 eL=allHp[jEyeL],eR=allHp[jEyeR];Vec3 mu=lu,ml=ll2;Vec3 chin=lmark("chin/chin-prominent-incr",3,0.08f);Vec3 nt=lmark("nose/nose-volume-incr",3,0.08f);
     Vec3 earL=lmark("ears/l-ear-scale-incr",0,0.1f),earR=lmark("ears/r-ear-scale-incr",0,0.1f);
     float eyeY=(eL.y+eR.y)*0.5f,mouthY=(mu.y+ml.y)*0.5f,earZ=(earL.z+earR.z)*0.5f;float topY=eyeY-(eyeY-mouthY)*0.42f,botY=chin.y-0.075f*Hh;
     auto sm=[](float a,float b,float x){float t=std::min(1.f,std::max(0.f,(x-a)/(b-a)));return t*t*(3-2*t);};
     auto bl=[&](const Vec3& c,const SkinVertex& v,float rx,float ry,float rz){float dx=(v.p[0]-c.x)/rx,dy=(v.p[1]-c.y)/ry,dz=(v.p[2]-c.z)/rz;float q=std::sqrt(dx*dx+dy*dy+dz*dz);return q>=1.f?0.f:sm(0.f,1.f,1.f-q);};
     for(auto& v:body.v){bool headish=false;for(int k=0;k<4;k++)if(v.w[k]>0.f&&(v.j[k]==jH||v.j[k]==jJ||v.j[k]==jb("neck01")))headish=true;if(!headish)continue;
       float x=std::fabs(v.p[0]-cxm),y=v.p[1],z=v.p[2];
       float st=sm(botY,botY+0.03f*Hh,y)*(1.f-sm(topY-0.03f*Hh,topY,y))*sm(earZ+0.00f*Hh,earZ+0.035f*Hh,z)*(1.f-sm(0.075f*Hh,0.095f*Hh,x));
       if(y<chin.y-0.012f*Hh)st*=sm(-0.02f*Hh,0.02f*Hh,z-(chin.z-0.045f*Hh));   // neck: only the front
       st*=1.f-0.95f*std::max(bl(mu,v,0.020f*Hh,0.010f*Hh,0.03f*Hh),bl(ml,v,0.020f*Hh,0.012f*Hh,0.03f*Hh));   // lips stay clean
       st*=1.f-0.9f*bl(nt,v,0.014f*Hh,0.014f*Hh,0.03f*Hh);
       float sk=std::max(bl(Vec3{eL.x,eL.y-0.011f*Hh,eL.z+0.003f*Hh},v,0.021f*Hh,0.013f*Hh,0.03f*Hh),bl(Vec3{eR.x,eR.y-0.011f*Hh,eR.z+0.003f*Hh},v,0.021f*Hh,0.013f*Hh,0.03f*Hh));
       sk=std::max(sk,0.55f*std::max(bl(Vec3{eL.x,eL.y+0.010f*Hh,eL.z+0.003f*Hh},v,0.021f*Hh,0.009f*Hh,0.03f*Hh),bl(Vec3{eR.x,eR.y+0.010f*Hh,eR.z+0.003f*Hh},v,0.021f*Hh,0.009f*Hh,0.03f*Hh)));
       float rd=std::max(std::max(bl(earL,v,0.030f*Hh,0.032f*Hh,0.03f*Hh),bl(earR,v,0.030f*Hh,0.032f*Hh,0.03f*Hh)),std::max(0.55f*bl(nt,v,0.014f*Hh,0.014f*Hh,0.025f*Hh),0.6f*std::max(bl(mu,v,0.022f*Hh,0.012f*Hh,0.03f*Hh),bl(ml,v,0.022f*Hh,0.014f*Hh,0.03f*Hh))));
       rd=std::max(rd,0.22f*std::max(bl(Vec3{eL.x*0.8f+cxm*0.2f,eL.y-0.035f*Hh,eL.z},v,0.04f*Hh,0.03f*Hh,0.04f*Hh),bl(Vec3{eR.x*0.8f+cxm*0.2f,eR.y-0.035f*Hh,eR.z},v,0.04f*Hh,0.03f*Hh,0.04f*Hh)));
       v.c[0]=(unsigned char)(255*std::min(1.f,st));v.c[1]=(unsigned char)(255*std::min(1.f,sk));v.c[2]=(unsigned char)(255*std::min(1.f,rd));}}
  }
  Part parts[10]={{&body,skin},{&shirt,cd.col[2]},{&pants,cd.col[3]},{&shoes,cd.col[4]},{&hair,darker(cd.col[1],0.45f)},{&brow,cd.col[1]},{&eyeW,0xe6e1d8},{&iris,cd.irisCol},{&jacket,cd.col[5]},{&hat,cd.col[6]}};
  for(int i=0;i<10;i++){Mb& m=*parts[i].m;if(m.idx.empty())continue;if((i>0&&i<6)||i==8)normals(m);ModelMat mm;mm.tex=wt;mm.kind=(i==0?1:(i<=3||i>=8)?2:i<=5?3:i==7?4:4);if(i==1||i==2||i==8){mm.c2[0]=i==8?1.f:(float)i;mm.c2[1]=i==1?waistY-0.10f:i==8?waistY-0.17f:waistY-0.04f;mm.c2[2]=(i==1||i==8)?std::fabs(hUA.x):Hh*0.06f;mm.c2[3]=i==1?0.9f:i==8?0.7f:0.8f;}unsigned c=parts[i].col;mm.col[0]=((c>>16)&255)/255.f;mm.col[1]=((c>>8)&255)/255.f;mm.col[2]=(c&255)/255.f;mm.col[3]=1;if(i==0){   // optional real skin scan: skin/skin_diffuse.png|jpg (MakeHuman UV layout) in the asset or project folder replaces the flat colour
      for(const std::string& dir:{g_skinTexDir,g_assetDir+"/skin"}){if(mm.tex!=wt)break;if(dir.empty())continue;for(const char* fn:{"skin_diffuse.png","skin_diffuse.jpg","skin_diffuse.jpeg"}){std::string p=dir+"/"+fn;std::ifstream t(p,std::ios::binary);if(std::getenv("SABAK_SKDBG"))std::fprintf(stderr,"try %s %d\n",p.c_str(),(int)(bool)t);if(!t)continue;int w=0,h=0,c=0;unsigned char* px=stbi_load(p.c_str(),&w,&h,&c,4);if(px){if(std::getenv("SABAK_SKDBG"))std::fprintf(stderr,"skin tex %s %dx%d\n",p.c_str(),w,h);mm.tex=r.createTexture(px,w,h);stbi_image_free(px);mm.col[0]=mm.col[1]=mm.col[2]=1.f;break;}}}}
    int mi=(int)out.mats.size();out.mats.push_back(mm);
    if(i==8)out.jacketPrim=(int)out.prims.size();ModelPrim mp;mp.mesh=r.uploadSkin(m.v,m.idx);mp.mat=mi;mp.cv=m.v;mp.ci=m.idx;out.prims.push_back(std::move(mp));}
  // expression morphs (on the body prim = prim 0)
  struct Mix{const char* name;std::vector<std::pair<const char*,float>> u;};
  std::vector<Mix> mixes={{"Smile",{{"mouth-corner-puller",1.f},{"mouth-elevation",0.25f}}},{"MouthOpen",{{"mouth-open",1.f}}},{"Blink",{{"eye-left-closure",1.f},{"eye-right-closure",1.f}}},
    {"BrowUp",{{"eyebrows-left-up",1.f},{"eyebrows-right-up",1.f}}},{"Angry",{{"eyebrows-left-down",1.f},{"eyebrows-right-down",1.f},{"mouth-compression",0.5f},{"eye-left-slit",0.3f},{"eye-right-slit",0.3f}}},
    {"Sad",{{"eyebrows-left-inner-up",1.f},{"eyebrows-right-inner-up",1.f},{"mouth-depression",0.7f}}},
    // lip-sync visemes (indices 6..11): driven live by the voice mouth track
    {"vOpen",{{"mouth-open",1.f}}},{"vPucker",{{"mouth-pursing",1.f},{"mouth-protusion",0.55f}}},{"vWide",{{"mouth-corner-puller",0.55f},{"mouth-retraction",0.7f}}},
    {"vPress",{{"mouth-compression",1.f}}},{"vUpTeeth",{{"mouth-upward-retraction",1.f}}},{"vLowLip",{{"mouth-depression-retraction",1.f}}},{"vTongue",{}},{"vSwayX",{}},{"vSwayZ",{}}};
  // ---- face rig v2: ARKit-style blendshapes built from the MakeHuman FACS units (left/right split by a smooth mask on the original x)
  struct FUnit{const char* t;float w;int side;bool x;};   // side 0 both, 1 = character L, 2 = character R ; x=true -> "x/" expression unit
  struct FMix{const char* name;std::vector<FUnit> u;};
  std::vector<FMix> fm={
   {"eyeBlinkL",{{"eye-left-closure",1.f,0,true}}},{"eyeBlinkR",{{"eye-right-closure",1.f,0,true}}},
   {"eyeWideL",{{"eye-left-opened-up",1.f,0,true}}},{"eyeWideR",{{"eye-right-opened-up",1.f,0,true}}},
   {"eyeSquintL",{{"eye-left-slit",1.f,0,true}}},{"eyeSquintR",{{"eye-right-slit",1.f,0,true}}},
   {"browDownL",{{"eyebrows-left-down",1.f,0,true}}},{"browDownR",{{"eyebrows-right-down",1.f,0,true}}},
   {"browInnerUp",{{"eyebrows-left-inner-up",1.f,0,true},{"eyebrows-right-inner-up",1.f,0,true}}},
   {"browOuterUpL",{{"eyebrows-left-extern-up",1.f,0,true}}},{"browOuterUpR",{{"eyebrows-right-extern-up",1.f,0,true}}},
   {"jawOpen",{{"mouth-open",1.f,0,true}}},{"jawForward",{{"mouth-protusion",0.35f,0,true},{"chin/chin-prominent-incr",0.6f,0,false}}},
   {"mouthSmileL",{{"mouth-corner-puller",1.f,1,true},{"mouth-elevation",0.25f,1,true}}},{"mouthSmileR",{{"mouth-corner-puller",1.f,2,true},{"mouth-elevation",0.25f,2,true}}},
   {"mouthFrownL",{{"mouth-depression",1.f,1,true}}},{"mouthFrownR",{{"mouth-depression",1.f,2,true}}},
   {"mouthPucker",{{"mouth-pursing",1.f,0,true}}},{"mouthFunnel",{{"mouth-protusion",0.8f,0,true},{"mouth-pursing",0.4f,0,true},{"mouth-open",0.3f,0,true}}},
   {"mouthClose",{{"mouth-compression",0.5f,0,true}}},
   {"mouthPressL",{{"mouth-compression",1.f,1,true}}},{"mouthPressR",{{"mouth-compression",1.f,2,true}}},
   {"mouthStretchL",{{"mouth-retraction",1.f,1,true}}},{"mouthStretchR",{{"mouth-retraction",1.f,2,true}}},
   {"mouthUpperUpL",{{"mouth-upward-retraction",1.f,1,true}}},{"mouthUpperUpR",{{"mouth-upward-retraction",1.f,2,true}}},
   {"mouthLowerDownL",{{"mouth-depression-retraction",1.f,1,true}}},{"mouthLowerDownR",{{"mouth-depression-retraction",1.f,2,true}}},
   {"noseSneerL",{{"nose-left-elevation",1.f,0,true},{"mouth-upward-retraction",0.3f,1,true}}},{"noseSneerR",{{"nose-right-elevation",1.f,0,true},{"mouth-upward-retraction",0.3f,2,true}}},
   {"noseDilateL",{{"nose-left-dilatation",1.f,0,true}}},{"noseDilateR",{{"nose-right-dilatation",1.f,0,true}}},
   {"cheekSquintL",{{"eye-left-slit",0.35f,0,true},{"mouth-elevation",0.35f,1,true}}},{"cheekSquintR",{{"eye-right-slit",0.35f,0,true},{"mouth-elevation",0.35f,2,true}}},
   {"cheekPuff",{{"cheek/l-cheek-volume-incr",1.f,0,false},{"cheek/r-cheek-volume-incr",1.f,0,false},{"mouth-compression",0.2f,0,true}}},
   {"neckTense",{{"neck-platysma",1.f,0,true}}}};
  size_t fmBase=mixes.size();for(auto& f:fm)mixes.push_back({f.name,{}});
  size_t jgBase=mixes.size();for(const char* n:{"jigChest","jigBelly","jigGlute","corrBicepL","corrBicepR"})mixes.push_back({n,{}});
  ModelPrim& bp=out.prims[0];bp.md.assign(mixes.size(),std::vector<float>(bp.cv.size()*3,0.f));out.morphNames.clear();
  for(size_t k=0;k<mixes.size();k++){out.morphNames.push_back(mixes[k].name);std::vector<float> dl(d.nV*3,0.f);for(auto& u:mixes[k].u)applyT(d,dl,std::string("x/")+u.first,u.second);
    for(size_t i=0;i<bp.cv.size();i++){uint32_t o=d.oOrig[i];for(int c=0;c<3;c++){float val=dl[o*3+c]*0.1f;if(flip&&c==0)val=-val;bp.md[k][i*3+c]=val;}}}
  {float sL=1.f,W=0.05f;auto itE=d.T.find("x/eye-left-closure");
   if(itE!=d.T.end()){double sx=0;for(size_t e=0;e<itE->second.i.size();e++)sx+=d.base[itE->second.i[e]*3];sL=sx<0?-1.f:1.f;}
   auto itM=d.T.find("x/mouth-corner-puller");if(itM!=d.T.end()){float mx=0;for(size_t e=0;e<itM->second.i.size();e++)mx=std::max(mx,std::fabs(d.base[itM->second.i[e]*3]));W=std::max(0.02f,mx*0.18f);}
   for(size_t k=0;k<fm.size();k++){std::vector<float>& md=bp.md[fmBase+k];
     for(auto& u:fm[k].u){std::vector<float> dl(d.nV*3,0.f);applyT(d,dl,u.x?std::string("x/")+u.t:std::string(u.t),u.w);
       for(size_t i=0;i<bp.cv.size();i++){uint32_t o=d.oOrig[i];float m=1.f;if(u.side){float t=std::min(1.f,std::max(0.f,0.5f+0.5f*(d.base[o*3]*sL)/W));t=t*t*(3-2*t);m=u.side==1?t:1.f-t;}
         for(int c=0;c<3;c++){float val=dl[o*3+c]*0.1f*m;if(flip&&c==0)val=-val;md[i*3+c]+=val;}}}}}
  // soft-tissue (chest/belly/glute bounce) and bicep-bulge corrective morphs: pure position blobs so body AND clothes get them
  {auto J=[&](const char* n){for(size_t i=0;i<nb;i++)if(d.bones[i].name==n)return hp[i];return Vec3{0,0,0};};
   Vec3 cC=(J("spine01")+J("spine03"))*0.5f,cB=J("spine05"),cG=J("root");float fz=0.05f*Hh;
   cC.z+=fz;cB.z+=0.045f*Hh;cB.y-=0.02f*Hh;cG.z-=0.065f*Hh;cG.y-=0.015f*Hh;
   auto blob=[](float dx,float dy,float dz,float r){float q=std::sqrt(dx*dx+dy*dy+dz*dz)/r;if(q>=1.f)return 0.f;float w=1.f-q;return w*w*(3.f-2.f*w);};
   Vec3 armH[2]={J("upperarm01.L"),J("upperarm01.R")},armT[2]={J("lowerarm01.L"),J("lowerarm01.R")};
   auto fillPrim=[&](ModelPrim& mp){size_t nv=mp.cv.size();mp.md.resize(mixes.size());
     for(int k=0;k<5;k++){std::vector<float>& m=mp.md[jgBase+k];m.assign(nv*3,0.f);}
     for(size_t i=0;i<nv;i++){float x=mp.cv[i].p[0],y=mp.cv[i].p[1],z=mp.cv[i].p[2];
       float wc=blob(x-cC.x,y-cC.y,z-cC.z,0.075f*Hh);float wb=blob(x-cB.x,y-cB.y,z-cB.z,0.075f*Hh);float wg=blob(x-cG.x,y-cG.y,z-cG.z,0.09f*Hh);
       // chest: split by side so it does not bridge through the sternum, still fine as one mass
       mp.md[jgBase][i*3+1]=0.010f*Hh*wc;mp.md[jgBase][i*3+2]=0.003f*Hh*wc;
       mp.md[jgBase+1][i*3+1]=0.009f*Hh*wb;mp.md[jgBase+1][i*3+2]=0.003f*Hh*wb;
       mp.md[jgBase+2][i*3+1]=0.010f*Hh*wg;mp.md[jgBase+2][i*3+2]=-0.002f*Hh*wg;
       for(int sd=0;sd<2;sd++){Vec3 A=armH[sd],B=armT[sd];Vec3 ax=B-A;float al=std::sqrt(ax.x*ax.x+ax.y*ax.y+ax.z*ax.z);if(al<1e-6f)continue;ax=ax*(1/al);
         float px=x-A.x,py=y-A.y,pz=z-A.z;float tt=(px*ax.x+py*ax.y+pz*ax.z)/al;Vec3 rv{px-ax.x*tt*al,py-ax.y*tt*al,pz-ax.z*tt*al};float rl=std::sqrt(rv.x*rv.x+rv.y*rv.y+rv.z*rv.z);
         if(tt<0.1f||tt>0.95f||rl<1e-6f||rl>0.07f*Hh)continue;float u=(tt-0.55f)/0.38f;float f=std::max(0.f,1.f-u*u);f=f*f;float amp=0.0045f*Hh*f;
         std::vector<float>& m=mp.md[jgBase+3+sd];m[i*3]+=rv.x/rl*amp;m[i*3+1]+=rv.y/rl*amp;m[i*3+2]+=rv.z/rl*amp;}}};
   for(auto& mp:out.prims){if(mp.cv.empty()||mp.mat<0||mp.mat>=(int)out.mats.size())continue;int kd=out.mats[mp.mat].kind;if(kd==1||kd==2)fillPrim(mp);}
  }
  // mouth-interior prims (after the body morphs so prim 0 stays the body)
  if(haveMouth){
    auto addExtra=[&](Mb& m,Vec3 col,int kind,std::vector<std::pair<int,Vec3>> mv){if(m.idx.empty())return;ModelMat mm;mm.tex=wt;mm.kind=kind;mm.col[0]=col.x;mm.col[1]=col.y;mm.col[2]=col.z;mm.col[3]=1;int mi=(int)out.mats.size();out.mats.push_back(mm);
      ModelPrim mp;mp.mesh=r.uploadSkin(m.v,m.idx);mp.mat=mi;mp.cv=m.v;mp.ci=m.idx;mp.md.assign(mixes.size(),std::vector<float>());
      for(auto& q:mv){if(q.first<0)continue;std::vector<float>& a=mp.md[q.first];a.assign(m.v.size()*3,0.f);for(size_t i=0;i<m.v.size();i++){a[i*3]=q.second.x;a[i*3+1]=q.second.y;a[i*3+2]=q.second.z;}}
      out.prims.push_back(std::move(mp));};
    Vec3 none{0,0,0};(void)none;
    int jo=-1;for(size_t k=0;k<fm.size();k++)if(std::string(fm[k].name)=="jawOpen")jo=(int)(fmBase+k);   // ARKit jaw morph (lip-sync / expressions) must move the mouth interior too
    addExtra(cavity,{0.09f,0.02f,0.03f},9,{{6,jawD*0.35f},{jo,jawD*0.35f}});
    addExtra(teethU,{0.90f,0.87f,0.78f},9,{});
    addExtra(teethL,{0.88f,0.85f,0.76f},9,{{6,jawD},{jo,jawD}});
    addExtra(tongue,{0.62f,0.24f,0.25f},1,{{6,jawD*0.7f},{jo,jawD*0.7f},{12,Vec3{0.f,0.0075f,0.006f}}});
  }
  {auto addCards=[&](Mb& m,std::vector<float>& tip,Vec3 col,float swayK,unsigned tx=0,int kd=16,Vec3 c2=Vec3{0,0,0},float c2w=-1.f){if(m.idx.empty())return;ModelMat mm;mm.tex=tx?tx:hairTex;mm.kind=kd;mm.mask=true;mm.col[0]=std::min(1.f,col.x);mm.col[1]=std::min(1.f,col.y);mm.col[2]=std::min(1.f,col.z);mm.col[3]=1;mm.c2[0]=c2.x;mm.c2[1]=c2.y;mm.c2[2]=c2.z;mm.c2[3]=c2w;int mi=(int)out.mats.size();out.mats.push_back(mm);
      ModelPrim mp;mp.mesh=r.uploadSkin(m.v,m.idx);mp.mat=mi;mp.cv=m.v;mp.ci=m.idx;mp.md.assign(mixes.size(),std::vector<float>());
      if(swayK>0&&false){float sw=(cd.hair==2?0.030f:0.010f)*swayK;std::vector<float>& ax=mp.md[13];std::vector<float>& az=mp.md[14];ax.assign(m.v.size()*3,0.f);az.assign(m.v.size()*3,0.f);
        for(size_t i=0;i<m.v.size();i++){float t=tip[i];ax[i*3]=sw*t;ax[i*3+1]=-sw*0.25f*t;az[i*3+2]=sw*t;az[i*3+1]=-sw*0.15f*t;}}
      out.prims.push_back(std::move(mp));};
   Vec3 hc0{((cd.col[1]>>16)&255)/255.f,((cd.col[1]>>8)&255)/255.f,(cd.col[1]&255)/255.f};
   static const float tm[3]={0.80f,1.0f,1.38f},am[3]={0.55f,0.85f,1.10f};
   for(int g=0;g<9;g++)addCards(strands[g],tipS[g],hc0*(tm[g%3]*am[g/3]),0.f,stripTex);
   for(int t=0;t<10;t++){unsigned cc=cd.hairCol[t]?cd.hairCol[t]:cd.col[1];Vec3 hp{((cc>>16)&255)/255.f,((cc>>8)&255)/255.f,(cc&255)/255.f};Vec3 h2=hp;bool hi=cd.hairCol2[t]!=0&&cd.hairMode[t]==0;bool gr=cd.hairCol2[t]!=0&&cd.hairMode[t]!=0;if(hi){unsigned c2=cd.hairCol2[t];h2=Vec3{((c2>>16)&255)/255.f,((c2>>8)&255)/255.f,(c2&255)/255.f};}
     for(int g=0;g<9;g++){int tn=g%3;Vec3 b=hi?(tn==0?hp:tn==1?hp*0.65f+h2*0.35f:hp*0.15f+h2*0.85f):hp;float lum=b.x*0.30f+b.y*0.59f+b.z*0.11f;float fk=tm[tn]*am[g/3];float fl2=0.62f+0.38f*(fk-0.44f)/1.08f;float k=fk+(fl2-fk)*std::min(1.f,std::max(0.f,(lum-0.35f)/0.4f));addCards(pst[t][g],pTip[t][g],b*k,0.f,stripTex,16,gr?h2:Vec3{0,0,0},gr?(cd.hairMode[t]==2?2.f:0.f)+cd.hairMix[t]:-1.f);}}
   addCards(cardsB,tipB,hc0*1.0f,0.f,0,17);addCards(beardS[0],tipBd[0],hc0*0.75f,0.f,stripTex,17);addCards(beardS[1],tipBd[1],hc0*1.05f,0.f,stripTex,17);}
  if(cd.hiRig){for(auto& mp:out.prims){if(mp.cv.empty()||mp.mat<0||mp.mat>=(int)out.mats.size())continue;int kd=out.mats[mp.mat].kind;if(kd==1||kd==2){subdividePrim(mp);mp.mesh=r.uploadSkin(mp.cv,mp.ci);}}}
  out.morphW.assign(mixes.size(),0.f);for(int k=0;k<6;k++)out.morphW[k]=cd.ex[k];out.applyMorphs(r);
  float rad=0.5f;out.fit=cd.height/Hh;out.foot=0;out.height=cd.height;out.radius=std::max(0.5f,rad*out.fit);out.autoRig=true;
  Anim lo;lo.name="Locomotion";lo.dur=1;out.anims.push_back(lo);out.builtin=(int)out.anims.size();return true;}
}
