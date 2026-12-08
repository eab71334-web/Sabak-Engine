// Character from a measurement sheet: real-world numbers in (height, weight, chest/waist/hip, shoulders, age ...) -> a CharDef
// that is built, then MEASURED on the generated mesh and corrected until the measurements match.
//   height_cm: 178      weight_kg: 82       age: 34         sex: male | female | 0..1
//   shoulder_cm: 46     chest_cm: 100       waist_cm: 86    hip_cm: 98     neck_cm: 39    head_cm: 57   inseam_cm: 82
//   muscle: 0..1        ethnicity: african|asian|caucasian|mix a b c
//   bones: 65 | 100+    (65 = body + twist bones, 100+ = adds toes and a facial rig, subdivided skin)
//   wrinkles skin_oil freckles stubble acne moles pores: 0..1      hair: 0..n   outfit: 0..2   skin/hair/shirt/pants/shoes: #rrggbb
#include <fstream>
#include "model.h"
#include "renderer.h"
#include <sstream>
#include <algorithm>
#include <cmath>
#include <map>
namespace sk {
struct BodyMeasure{float height=0,shoulder=0,chest=0,waist=0,hip=0,neck=0,head=0,inseam=0,arm=0;int bones=0;};
static float hullPerimeter(std::vector<std::pair<float,float>>& p){if(p.size()<3)return 0;std::sort(p.begin(),p.end());std::vector<std::pair<float,float>> h(2*p.size());size_t k=0;
  auto cr=[](const std::pair<float,float>&o,const std::pair<float,float>&a,const std::pair<float,float>&b){return (a.first-o.first)*(b.second-o.second)-(a.second-o.second)*(b.first-o.first);};
  for(size_t i=0;i<p.size();i++){while(k>=2&&cr(h[k-2],h[k-1],p[i])<=0)k--;h[k++]=p[i];}for(size_t i=p.size()-1,t=k+1;i>0;i--){while(k>=t&&cr(h[k-2],h[k-1],p[i-1])<=0)k--;h[k++]=p[i-1];}
  float L=0;for(size_t i=0;i+1<k;i++)L+=std::hypot(h[i+1].first-h[i].first,h[i+1].second-h[i].second);return L;}
static bool measureBody(const Model& m,BodyMeasure& out){
  if(m.prims.empty())return false;const ModelPrim* bp=nullptr;for(auto& p:m.prims)if(p.mat>=0&&p.mat<(int)m.mats.size()&&m.mats[p.mat].kind==1&&!p.cv.empty()){bp=&p;break;}if(!bp)return false;
  std::vector<std::string> jr(m.joints.size());for(size_t i=0;i<m.joints.size();i++){int n=m.joints[i];jr[i]=n>=0&&n<(int)m.nodeName.size()?m.nodeName[n]:"";}
  auto isArm=[&](int j){if(j<0||j>=(int)jr.size())return false;const std::string& s=jr[j];return s.find("arm")!=std::string::npos||s.find("hand")!=std::string::npos||s.find("finger")!=std::string::npos||s.find("thumb")!=std::string::npos||s.find("clavicle")!=std::string::npos||s.find("shoulder")!=std::string::npos||s.find("twist_upa")!=std::string::npos||s.find("wrist")!=std::string::npos||s.find("metacarpal")!=std::string::npos||s.find("twist_fore")!=std::string::npos||s.find("twist_wri")!=std::string::npos;};
  auto isHead=[&](int j){if(j<0||j>=(int)jr.size())return false;const std::string& s=jr[j];return s.find("head")!=std::string::npos||s.find("jaw")!=std::string::npos||s.find("eye")!=std::string::npos||s.find("tongue")!=std::string::npos||s.find("brow")!=std::string::npos||s.find("lid")!=std::string::npos;};
  auto isNeck=[&](int j){return j>=0&&j<(int)jr.size()&&jr[j].find("neck")!=std::string::npos;};
  float yMin=1e9f,yMax=-1e9f;for(auto& v:bp->cv){yMin=std::min(yMin,v.p[1]);yMax=std::max(yMax,v.p[1]);}float F=m.fit;float H=(yMax-yMin);out.height=H*F*100.f;
  auto ring=[&](float y,float tol,int mode)->float{std::vector<std::pair<float,float>> pts;for(auto& v:bp->cv){if(std::fabs(v.p[1]-y)>tol)continue;int j=v.j[0];float bw=v.w[0];for(int k=1;k<4;k++)if(v.w[k]>bw){bw=v.w[k];j=v.j[k];}
      if((mode==0||mode==2)&&(isArm(j)||isHead(j)))continue;if(mode==1&&!isHead(j))continue;pts.push_back({v.p[0],v.p[2]});}return hullPerimeter(pts)*F*100.f;};
  auto scan=[&](float a,float b,bool wantMax,int mode)->float{float best=wantMax?0:1e9f;for(int i=0;i<=16;i++){float f=a+(b-a)*i/16.f;float r=ring(yMin+H*f,H*0.006f,mode);if(r<=0)continue;best=wantMax?std::max(best,r):std::min(best,r);}return best>1e8f?0:best;};
  if(std::getenv("SABAK_MDBG")){std::map<std::string,int> cnt;float y=yMin+H*0.72f;float xmin=1e9f,xmax=-1e9f;for(auto& v:bp->cv){if(std::fabs(v.p[1]-y)>H*0.006f)continue;int j=v.j[0];float bw=v.w[0];for(int k=1;k<4;k++)if(v.w[k]>bw){bw=v.w[k];j=v.j[k];}cnt[j>=0&&j<(int)jr.size()?jr[j]:"?"]++;xmin=std::min(xmin,v.p[0]);xmax=std::max(xmax,v.p[0]);}
    std::printf("chest ring x[%.2f,%.2f] F=%.3f H=%.3f\n",xmin,xmax,F,H);for(auto& kv:cnt)std::printf("  %s %d\n",kv.first.c_str(),kv.second);}
  out.chest=scan(0.68f,0.76f,true,0);out.waist=scan(0.575f,0.68f,false,0);out.hip=scan(0.46f,0.56f,true,0);out.head=scan(0.935f,0.965f,true,1);out.neck=scan(0.855f,0.878f,false,2);
  int l=m.roleNodeIdx("uparmL"),r=m.roleNodeIdx("uparmR");if(l>=0&&r>=0){float dx=0;{std::vector<Mat4> W;(void)W;}
    // rest world x of the two shoulder joints (walk parents)
    auto wx=[&](int n){float x=0;for(int k=n;k>=0;k=m.parent[k])x+=m.rest[k].t.x*(k==n?1.f:1.f);return x;};dx=std::fabs(wx(l)-wx(r));out.shoulder=(dx*F+0.075f)*100.f;
    int h=m.roleNodeIdx("handL");if(h>=0){auto wp=[&](int n){float x=0,y=0,z=0;for(int k=n;k>=0;k=m.parent[k]){x+=m.rest[k].t.x;y+=m.rest[k].t.y;z+=m.rest[k].t.z;}return std::array<float,3>{x,y,z};};auto a=wp(l),b=wp(h);out.arm=std::sqrt(std::pow(a[0]-b[0],2)+std::pow(a[1]-b[1],2)+std::pow(a[2]-b[2],2))*F*100.f;}}
  {float y0=yMin+H*0.30f,y1=yMin+H*0.62f;float cr=y0;for(float y=y0;y<y1;y+=H*0.004f){bool any=false;for(auto& v:bp->cv)if(std::fabs(v.p[1]-y)<H*0.004f&&std::fabs(v.p[0])<0.012f){any=true;break;}if(any){cr=y;break;}}out.inseam=(cr-yMin)*F*100.f;}
  out.bones=(int)m.nodeName.size();return true;}

struct Spec{std::map<std::string,float> n;std::map<std::string,unsigned> col;std::string name="Spec character";std::string face;float eth[3]={0,0,1};bool hasEth=false;};
static bool parseSpec(const std::string& txt,Spec& sp,std::string* err){std::istringstream in(txt);std::string ln;int no=0;while(std::getline(in,ln)){no++;size_t h=ln.find('#');if(h!=std::string::npos)ln.resize(h);size_t c=ln.find(':');if(c==std::string::npos){if(ln.find_first_not_of(" \t\r")!=std::string::npos){if(err)*err="line "+std::to_string(no)+": expected key: value";return false;}continue;}
    std::string k=ln.substr(0,c),v=ln.substr(c+1);auto trim=[](std::string& s){size_t a=s.find_first_not_of(" \t\r"),b=s.find_last_not_of(" \t\r");s=a==std::string::npos?"":s.substr(a,b-a+1);};trim(k);trim(v);for(char& ch:k)ch=(char)std::tolower(ch);if(v.empty())continue;
    if(k=="name"){sp.name=v;continue;}
    if(k=="face_file"){sp.face=v;continue;}
    if(k=="sex"||k=="gender"){std::string l=v;for(char& ch:l)ch=(char)std::tolower(ch);sp.n["sex"]=(l=="male"||l=="m")?1.f:(l=="female"||l=="f")?0.f:(float)std::atof(v.c_str());continue;}
    if(k=="ethnicity"){std::istringstream s(v);std::string a;s>>a;for(char& ch:a)ch=(char)std::tolower(ch);if(a=="african")sp.eth[0]=1,sp.eth[1]=0,sp.eth[2]=0;else if(a=="asian")sp.eth[0]=0,sp.eth[1]=1,sp.eth[2]=0;else if(a=="caucasian"||a=="european")sp.eth[0]=0,sp.eth[1]=0,sp.eth[2]=1;else if(a=="mix"){s>>sp.eth[0]>>sp.eth[1]>>sp.eth[2];}sp.hasEth=true;continue;}
    if(!v.empty()&&v[0]=='#'){continue;}
    if(k=="skin"||k=="hair_color"||k=="shirt"||k=="pants"||k=="shoes"||k=="eyes"){std::string hx=v;if(hx[0]=='#')hx=hx.substr(1);sp.col[k]=(unsigned)std::strtoul(hx.c_str(),nullptr,16);continue;}
    sp.n[k]=(float)std::atof(v.c_str());}return true;}
// colours: "#d9a07a" would be cut by the comment rule above, so also accept "0x" / bare hex
bool charFromSpec(Renderer& r,const std::string& specText,CharDef& cd,std::string& report){
  std::string pre=specText;for(size_t i=0;i+1<pre.size();i++)if(pre[i]==':'&&pre.find('#',i)!=std::string::npos){size_t e=pre.find('\n',i);if(e==std::string::npos)e=pre.size();size_t h=pre.find('#',i);if(h<e&&pre.find_first_not_of(" \t",i+1)==h)pre.erase(h,1);}
  Spec sp;std::string err;if(!parseSpec(pre,sp,&err)){report="error: "+err;return false;}auto has=[&](const char* k){return sp.n.count(k)>0;};auto get=[&](const char* k,float d){auto it=sp.n.find(k);return it==sp.n.end()?d:it->second;};
  cd=CharDef();cd.name=sp.name;cd.human=true;cd.hv[0]=std::min(1.f,std::max(0.f,get("sex",1.f)));cd.hv[1]=std::min(1.f,std::max(0.f,(get("age",28.f)-25.f)/65.f));
  float H=has("height_cm")?get("height_cm",178)/100.f:1.78f;cd.height=std::min(2.3f,std::max(0.5f,H));
  float bmi=has("weight_kg")?get("weight_kg",75)/(H*H):22.f;cd.hv[3]=std::min(1.f,std::max(0.f,(bmi-16.f)/24.f));cd.hv[2]=has("muscle")?get("muscle",0.4f):0.4f;
  if(sp.hasEth){cd.hv[5]=sp.eth[0];cd.hv[6]=sp.eth[1];cd.hv[7]=sp.eth[2];}
  cd.hiRig=get("bones",65)>=100;
  cd.skinP[1]=get("wrinkles",0);cd.skinP[0]=get("freckles",0);cd.skinP[2]=get("stubble",1);cd.skinP[3]=get("skin_oil",0.5f);cd.skinP[4]=get("acne",0);cd.skinP[5]=get("moles",0);cd.skinP[6]=get("pores",0.5f);
  if(!sp.face.empty()){std::ifstream ff(sp.face);int sl=0;float vv=0;int nset=0;while(ff>>sl>>vv){vv=std::min(1.f,std::max(0.f,vv));if(sl>=100&&sl<148)cd.xs[sl-100]=vv,nset++;else if(sl>=8&&sl<32)cd.hv[sl]=vv,nset++;}(void)nset;}
  if(has("hair"))cd.hair=(int)get("hair",1);if(has("outfit"))cd.outfit=(int)get("outfit",0);
  if(sp.col.count("skin"))cd.col[0]=sp.col["skin"];if(sp.col.count("hair_color"))cd.col[1]=sp.col["hair_color"];if(sp.col.count("shirt"))cd.col[2]=sp.col["shirt"];if(sp.col.count("pants"))cd.col[3]=sp.col["pants"];if(sp.col.count("shoes"))cd.col[4]=sp.col["shoes"];if(sp.col.count("eyes"))cd.irisCol=sp.col["eyes"];
  // extra mesh targets that control the measurements directly: (name,value) pairs in cd.xt
  auto setXt=[&](const char* inc,const char* dec,float v){cd.xt.erase(std::remove_if(cd.xt.begin(),cd.xt.end(),[&](const std::pair<std::string,float>& p){return p.first==inc||p.first==dec;}),cd.xt.end());if(v>0.002f)cd.xt.push_back({inc,v});else if(v<-0.002f)cd.xt.push_back({dec,-v});};
  struct Knob{float v=0;};float kTorsoH=0,kTorsoD=0,kHipH=0,kHipD=0,kNeck=0,kBelly=0,kShoulder=0,kTorsoV=0,kArm=0,kLeg=0;
  auto apply=[&](){setXt("torso/torso-scale-horiz-incr","torso/torso-scale-horiz-decr",kTorsoH);setXt("torso/torso-scale-depth-incr","torso/torso-scale-depth-decr",kTorsoD);setXt("hip/hip-scale-horiz-incr","hip/hip-scale-horiz-decr",kHipH);setXt("hip/hip-scale-depth-incr","hip/hip-scale-depth-decr",kHipD);
    setXt("neck/neck-scale-horiz-incr","neck/neck-scale-horiz-decr",kNeck);setXt("stomach/stomach-pregnant-incr","stomach/stomach-pregnant-decr",kBelly);setXt("torso/torso-vshape-incr","torso/torso-vshape-decr",kShoulder);setXt("torso/torso-scale-vert-incr","torso/torso-scale-vert-decr",kTorsoV);
    setXt("armslegs/%-upperarm-scale-vert-incr","armslegs/%-upperarm-scale-vert-decr",kArm);setXt("armslegs/%-lowerarm-scale-vert-incr","armslegs/%-lowerarm-scale-vert-decr",kArm);
    setXt("armslegs/%-upperleg-scale-vert-incr","armslegs/%-upperleg-scale-vert-decr",kLeg);setXt("armslegs/%-lowerleg-scale-vert-incr","armslegs/%-lowerleg-scale-vert-decr",kLeg);
    setXt("armslegs/%-hand-scale-incr","armslegs/%-hand-scale-decr",get("hand_scale",0));setXt("armslegs/%-hand-fingers-length-incr","armslegs/%-hand-fingers-length-decr",get("finger_length",0));setXt("armslegs/%-foot-scale-incr","armslegs/%-foot-scale-decr",get("foot_scale",0));};
  BodyMeasure bm;Model tmp;std::ostringstream rp;
  auto build=[&](){tmp=Model();apply();if(!buildCharacter(r,cd,tmp))return false;return measureBody(tmp,bm);};
  if(!build()){report="error: could not build the character";return false;}
  // coordinate-wise proportional correction (each target is nudged by the relative error of its own measurement)
  struct T{const char* label;float want;float* cur;float* knob;float gain;float lo,hi;};
  for(int it=0;it<12;it++){
    T ts[]={{"chest",get("chest_cm",0),&bm.chest,&kTorsoD,0.9f,-1,1},{"chest",0,nullptr,nullptr,0,0,0},{"waist",get("waist_cm",0),&bm.waist,&kBelly,1.0f,-1,1.8f},{"hip",get("hip_cm",0),&bm.hip,&kHipH,0.9f,-1,1},
      {"neck",get("neck_cm",0),&bm.neck,&kNeck,1.0f,-1,1},{"shoulder",get("shoulder_cm",0),&bm.shoulder,&kShoulder,1.2f,-1,1},{"inseam",get("inseam_cm",0),&bm.inseam,&kLeg,1.0f,-1,1},{"arm",get("arm_cm",0),&bm.arm,&kArm,1.0f,-1,1}};
    bool any=false;for(auto& t:ts){if(!t.cur||t.want<=1.f||*t.cur<=1.f)continue;float e=(t.want-*t.cur)/ *t.cur;if(std::fabs(e)<0.004f)continue;any=true;*t.knob=std::min(t.hi,std::max(t.lo,*t.knob+e*t.gain*5.f));}
    if(has("chest_cm")&&bm.chest>1.f){float e=(get("chest_cm",0)-bm.chest)/bm.chest;if(std::fabs(e)>0.004f){any=true;kTorsoH=std::min(1.f,std::max(-1.f,kTorsoH+e*5.f));}}
    if(has("waist_cm")&&bm.waist>1.f){float e=(get("waist_cm",0)-bm.waist)/bm.waist;if(std::fabs(e)>0.004f){kTorsoD=std::min(1.f,std::max(-1.f,kTorsoD+e*1.5f));}}
    if(has("hip_cm")&&bm.hip>1.f){float e=(get("hip_cm",0)-bm.hip)/bm.hip;if(std::fabs(e)>0.004f)kHipD=std::min(1.f,std::max(-1.f,kHipD+e*5.f));}
    if(std::getenv("SABAK_MDBG"))std::printf("it%d chest %.1f waist %.1f hip %.1f neck %.1f sh %.1f ins %.1f | kTH %.2f kTD %.2f kHH %.2f kHD %.2f kN %.2f kB %.2f kS %.2f kV %.2f\n",it,bm.chest,bm.waist,bm.hip,bm.neck,bm.shoulder,bm.inseam,kTorsoH,kTorsoD,kHipH,kHipD,kNeck,kBelly,kShoulder,kTorsoV);
    if(!any)break;if(!build()){report="error: rebuild failed";return false;}}
  // report
  auto line=[&](const char* nm,float want,float got){if(want>0)rp<<nm<<": wanted "<<want<<"  got "<<got<<"  ("<<(got-want>=0?"+":"")<<(got-want)<<")\n";else rp<<nm<<": "<<got<<" (not specified)\n";};
  line("height_cm",has("height_cm")?get("height_cm",0):0,bm.height);line("chest_cm",get("chest_cm",0),bm.chest);line("waist_cm",get("waist_cm",0),bm.waist);line("hip_cm",get("hip_cm",0),bm.hip);line("shoulder_cm",get("shoulder_cm",0),bm.shoulder);
  line("neck_cm",get("neck_cm",0),bm.neck);line("inseam_cm",get("inseam_cm",0),bm.inseam);line("head_cm",get("head_cm",0),bm.head);line("arm_cm",get("arm_cm",0),bm.arm);rp<<"bones: "<<bm.bones<<"\nbmi: "<<(has("weight_kg")?get("weight_kg",0)/(H*H):0)<<"\n";
  report=rp.str();return true;}
}
