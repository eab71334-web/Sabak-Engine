// Sabak Core - Character Creator screen: sliders, hair/outfit, colors, then animate or export as GLB.
#include <algorithm>
#include <cstdio>
#include <cmath>
#include <fstream>
#include <filesystem>
#include "app.h"
#include "theme.h"
#include "icons.h"
namespace sk {
using namespace sk::th;
namespace fs=std::filesystem;
static const Col WHITE=Col::hex(0xffffff);
static const unsigned SKIN_P[12]={0xf1c8a5,0xe0ac82,0xc68863,0xa8714c,0x8a5a3a,0x6b4128,0x4a2c1b,0xffe0cc,0xd9a07a,0xb07a52,0x7a4a2e,0x3b2417};
static const unsigned HAIR_P[12]={0x1c1410,0x3a2418,0x6b4423,0xa0682d,0xd2a05a,0xf0d9a0,0x8e8e93,0xffffff,0xc0392b,0x3498db,0x9b59b6,0xe84393};
static const unsigned GEN_P[12]={0xffffff,0x1c1c1c,0x8e8e93,0xc0392b,0xe67e22,0xf1c40f,0x2ecc71,0x1abc9c,0x3498db,0x3b6fb6,0x9b59b6,0xe84393};
static const char* HAIR_N[7]={"Bald","Short","Ponytail","Side locks","Bun","Buzz cut","Painted"};
static const char* OUT_N[3]={"Shirt + pants","Tank + shorts","No clothes"};
static const char* PART_N[7]={"Skin","Hair","Top","Pant","Shoe","Coat","Hat"};
struct Slider{const char* name;float CharDef::*p;float lo,hi;};
static const Slider SL[5]={{"Height",&CharDef::height,1.5f,2.1f},{"Build",&CharDef::build,0,1},{"Muscle",&CharDef::muscle,0,1},{"Head size",&CharDef::head,0,1},{"Shoulders",&CharDef::shoulder,0,1}};
static const float SLY0=126,SLH=25;
static const int NPG=19;
struct PS{const char* n;int slot;};   // slot -1 = height, -2 = unused, else CharDef::hv index
static const PS SLT[NPG][5]={{{"Height",-1},{"Gender",0},{"Age",1},{"Muscle",2},{"Weight",3}},
 {{"African",5},{"Asian",6},{"European",7},{"Chest",29},{"V-shape",30}},
 {{"Head width",8},{"Head depth",9},{"Chin width",11},{"Chin forward",12},{"Forehead",27}},
 {{"Nose size",14},{"Nose width",15},{"Nose length",16},{"Nose bridge",17},{"Eye size",18}},
 {{"Eye height",19},{"Eye distance",20},{"Upper lip",21},{"Lower lip",22},{"Mouth width",23}},
 {{"Ear size",24},{"Cheek bones",25},{"Cheek volume",26},{"Chin height",13},{"Neck width",28}},
 {{"Belly",31},{"Head height",10},{"",-2},{"",-2},{"",-2}},
 {{"Brow ridge",100},{"Forehead height",101},{"Temples",102},{"Forehead tilt",103},{"Face shape (rect/round)",104}},
 {{"Face leanness",105},{"Face age",106},{"Face length",107},{"Eye depth (deep-set)",108},{"Eye bags",109}},
 {{"Eyelid fold",110},{"Eye size",111},{"Eye corner tilt",112},{"Eye opening",113},{"Eye spacing",114}},
 {{"Nose hump",115},{"Nose straightness (Greek)",116},{"Nose tip",117},{"Nose width",118},{"Nostril width",119}},
 {{"Nose base",120},{"Nose length",121},{"Nose depth",122},{"Upper lip volume",123},{"Lower lip volume",124}},
 {{"Mouth width",125},{"Mouth corners",126},{"Cupid's bow",127},{"Philtrum",128},{"Mouth height",129}},
 {{"Chin bone",130},{"Chin cleft",131},{"Chin prominence",132},{"Jaw drop",133},{"Chin width",134}},
 {{"Cheekbones",135},{"Cheek hollows",136},{"Inner cheeks",137},{"Ear size",138},{"Ear flare",139}},
 {{"Ear lobes",140},{"Neck thickness",141},{"Neck length",142},{"Double chin",143},{"Head width",144}},
 {{"Freckles",200},{"Wrinkles",201},{"Stubble",202},{"Skin oil",203},{"",-2}},
 {{"Acne",204},{"Moles",205},{"Pores",206},{"Jacket (on/off)",210},{"Cap (on/off)",211}},
 {{"Glasses (on/off)",212},{"Scarf (on/off)",213},{"",-2},{"",-2},{"",-2}}};
static const char* PG_N[NPG]={"Body","Ethnicity","Face","Nose & eyes","Mouth","Details","More","Match: Brow & Head","Match: Head & Eyes","Match: Eyes","Match: Nose","Match: Nose & Mouth","Match: Mouth","Match: Chin","Match: Cheeks & Ears","Match: Ears & Neck","Skin paint","Skin detail & layers","Accessories"};
static float slotGet(const CharDef& d,int s){if(s>=210&&s<=213)return (d.layers>>(s-210))&1?1.f:0.f;if(s>=200)return d.skinP[s-200];if(s>=100)return d.xs[s-100];return s==-1?(d.height-1.5f)/0.6f:d.hv[s];}
static void slotSet(CharDef& d,int s,float t){if(s>=210&&s<=213){int b=1<<(s-210);d.layers=t>0.5f?(d.layers|b):(d.layers&~b);return;}if(s>=200){d.skinP[s-200]=t;return;}if(s>=100){d.xs[s-100]=t;return;}if(s==-1)d.height=1.5f+0.6f*t;else d.hv[s]=t;}

static void hsv2rgb(float h,float s,float v,float& r,float& g,float& b){h=h-std::floor(h);float c=v*s,x=c*(1.f-std::fabs(std::fmod(h*6.f,2.f)-1.f)),m=v-c;int k=(int)(h*6.f)%6;float R=0,G=0,B=0;switch(k){case 0:R=c;G=x;break;case 1:R=x;G=c;break;case 2:G=c;B=x;break;case 3:G=x;B=c;break;case 4:R=x;B=c;break;default:R=c;B=x;}r=R+m;g=G+m;b=B+m;}
static unsigned hsvPack(float h,float s,float v){float r,g,b;hsv2rgb(h,s,v,r,g,b);unsigned R=(unsigned)(std::min(1.f,r)*255.f+.5f),G=(unsigned)(std::min(1.f,g)*255.f+.5f),B=(unsigned)(std::min(1.f,b)*255.f+.5f);unsigned u=(R<<16)|(G<<8)|B;return u?u:0x010101u;}
static void rgb2hsv(unsigned c,float* o){float r=((c>>16)&255)/255.f,g=((c>>8)&255)/255.f,b=(c&255)/255.f;float mx=std::max(r,std::max(g,b)),mn=std::min(r,std::min(g,b)),d=mx-mn;float h=0;if(d>1e-5f){if(mx==r)h=std::fmod((g-b)/d,6.f);else if(mx==g)h=(b-r)/d+2.f;else h=(r-g)/d+4.f;h/=6.f;if(h<0)h+=1.f;}o[0]=h;o[1]=mx<1e-5f?0.f:d/mx;o[2]=mx;}
static const char* EX_N[6]={"Smile","Mouth open","Blink","Brows up","Angry","Sad"};

static std::string charDir(const std::string& proj){return proj+"/characters";}
static std::vector<std::string> charNames(const std::string& proj){std::vector<std::string> v;std::error_code ec;if(!fs::is_directory(charDir(proj),ec))return v;for(auto& e:fs::directory_iterator(charDir(proj),ec))if(e.path().extension()==".char")v.push_back(e.path().stem().string());std::sort(v.begin(),v.end());return v;}

Entity* App::crEntity(){for(auto& e:scene_.ents)if(e.prim==P_MODEL&&e.asset.rfind("char:",0)==0)return &e;return nullptr;}

void App::openCreator(){if(cur_<0||cur_>=(int)projects_.size())return;Entity* e=crEntity();std::string dir=projects_[cur_].dir;
  if(!e){CharDef d;d.name="C1";d.save(charDir(dir)+"/C1.char");Entity& ne=scene_.add(P_MODEL,"Character");ne.asset="char:C1";ne.pos={0,0.08f,0};e=scene_.get(ne.id);rebuildRows();}
  select(e->id);cr_=CharDef();cr_.name=e->asset.substr(5);cr_.load(charDir(dir)+"/"+cr_.name+".char");crEd_=true;crSel_=0;crDrag_=-1;crDirty_=false;crT_=0;animEd_=false;
  Model* m=modelFor(e->asset);Vec3 p=scene_.worldPos(e->id);float h=m?m->height:1.8f;ecTarget_={p.x,p.y+h*0.5f,p.z};ecDist_=std::max(5.0f,h*2.8f);ecPitch_=0.1f;ecYaw_=0.4f;}

void App::closeCreator(){if(cur_>=0&&cur_<(int)projects_.size())cr_.save(charDir(projects_[cur_].dir)+"/"+cr_.name+".char");crEd_=false;crDrag_=-1;}

void App::crRebuild(){Entity* e=crEntity();if(!e||cur_<0||cur_>=(int)projects_.size())return;std::string dir=projects_[cur_].dir;cr_.save(charDir(dir)+"/"+cr_.name+".char");
  auto it=models_.find(e->asset);if(it!=models_.end()){if(it->second&&!it->second->clips.empty())it->second->saveClips(dir+"/anims",e->asset);models_.erase(it);}
  for(auto i2=minst_.begin();i2!=minst_.end();){if(i2->first.first==&scene_&&i2->first.second==e->id)i2=minst_.erase(i2);else ++i2;}
  Model* m=modelFor(e->asset);if(m){Vec3 p=scene_.worldPos(e->id);ecTarget_={p.x,p.y+m->height*0.5f,p.z};}crDirty_=false;}

void App::crSwitch(const std::string& name){Entity* e=crEntity();if(!e||cur_<0)return;std::string dir=projects_[cur_].dir;cr_.save(charDir(dir)+"/"+cr_.name+".char");
  auto it=models_.find(e->asset);if(it!=models_.end()){if(it->second&&!it->second->clips.empty())it->second->saveClips(dir+"/anims",e->asset);models_.erase(it);}
  for(auto i2=minst_.begin();i2!=minst_.end();){if(i2->first.first==&scene_&&i2->first.second==e->id)i2=minst_.erase(i2);else ++i2;}
  e->asset="char:"+name;cr_=CharDef();cr_.name=name;cr_.load(charDir(dir)+"/"+name+".char");crDirty_=false;modelFor(e->asset);}

void App::crUpdate(float dt){if(!crEd_)return;crT_+=dt;if(crDirty_&&crT_>0.12f){crT_=0;crRebuild();}}

bool App::crPointer(int type,int id,float px,float py){if(!crEd_)return false;float s=ui.s();float x=px/s,y=py/s;
  auto setFrom=[&](int i){int sl=SLT[crPage_][i].slot;if(sl==-2)return;float t=std::max(0.f,std::min(1.f,(x-18)/208.f));slotSet(cr_,sl,t);crDirty_=true;};
  if(crBrush_){float by0=H_/s-58;auto colSet=[&](int i){float sx0=256+104+i*98.f;float t=std::max(0.f,std::min(1.f,(x-sx0)/84.f));crHSV_[i]=t;unsigned u=hsvPack(crHSV_[0],crHSV_[1],crHSV_[2]);(crHi_?cr_.hairCol2:cr_.hairCol)[crBrushT_]=u;};
    if(crColOpen_&&type==0&&crColDrag_<0)for(int i=0;i<3;i++){float sx0=256+104+i*98.f;if(x>=sx0-6&&x<=sx0+90&&y>=by0-142&&y<=by0-118){crColDrag_=i;crColId_=id;colSet(i);return true;}}
    if(crColOpen_&&type==0&&crColDrag_<0&&x>=256+196&&x<=256+316&&y>=by0-170&&y<=by0-146){crColDrag_=3;crColId_=id;}
    if((type==0||type==1)&&id==crColId_&&crColDrag_==3){cr_.hairMix[crBrushT_]=std::max(0.f,std::min(1.f,(x-(256+204))/100.f));return true;}
    if(type==1&&id==crColId_&&crColDrag_>=0){colSet(crColDrag_);return true;}
    if(type==2&&id==crColId_&&crColDrag_>=0){crColDrag_=-1;crColId_=-1;crDirty_=true;crT_=1;return true;}
    float vx=W_/s;bool inView=x>250&&x<vx-176&&y>44&&y<H_/s-(crColOpen_?244.f:140.f);
    if(type==0&&inView&&crBrushId_<0){crBrushId_=id;crLX_=-1;crPaint(px,py);return true;}
    if(type==1&&id==crBrushId_){crPaint(px,py);return true;}
    if(type==2&&id==crBrushId_){crBrushId_=-1;crLX_=-1;if(crPainted_){crPainted_=false;crDirty_=true;crT_=1;}return true;}}
  float ex0=W_-92.f,exw=74.f;
  auto setEx=[&](int i){float t=std::max(0.f,std::min(1.f,(x-ex0)/exw));cr_.ex[i]=t;if(Entity* e=crEntity()){if(Model* m=modelFor(e->asset)){m->morphW.assign(cr_.ex,cr_.ex+6);m->applyMorphs(*r_);}}};
  if(type==0){for(int i=0;i<6;i++){float ry=243+i*20;if(x>=ex0-72&&x<=ex0+exw+8&&y>=ry&&y<=ry+20){crDrag_=10+i;crDragId_=id;setEx(i);return true;}}}
  if(type==1&&crDrag_>=10&&id==crDragId_){setEx(crDrag_-10);return true;}
  if(type==2&&crDrag_>=10&&id==crDragId_){crDrag_=-1;crDragId_=-1;if(cur_>=0&&cur_<(int)projects_.size())cr_.save(charDir(projects_[cur_].dir)+"/"+cr_.name+".char");return true;}
  if(type==0){for(int i=0;i<5;i++){float ry=SLY0+i*SLH;if(x>=10&&x<=238&&y>=ry&&y<=ry+SLH&&SLT[crPage_%NPG][i].slot!=-2){crDrag_=i;crDragId_=id;setFrom(i);return true;}}return false;}
  if(id!=crDragId_||crDrag_<0)return false;
  if(type==1){setFrom(crDrag_);return true;}
  if(type==2){crDrag_=-1;crDragId_=-1;crT_=1;return true;}return false;}

void App::crTap(int id){Entity* e=crEntity();if(!e)return;std::string dir=cur_>=0&&cur_<(int)projects_.size()?projects_[cur_].dir:"";
  auto names=charNames(dir);int ci=0;for(size_t i=0;i<names.size();i++)if(names[i]==cr_.name)ci=(int)i;
  if(id==702||id==703){if(names.size()>1){ci=(ci+(id==703?1:(int)names.size()-1))%(int)names.size();crSwitch(names[ci]);}return;}
  if(id==704){cr_.save(charDir(dir)+"/"+cr_.name+".char");int n=1;while(fs::exists(charDir(dir)+"/C"+std::to_string(n)+".char"))n++;CharDef d;d.name="C"+std::to_string(n);d.save(charDir(dir)+"/"+d.name+".char");crSwitch(d.name);toast("New character created");return;}
  if(id==705){if(names.size()>1){std::error_code ec;fs::remove(charDir(dir)+"/"+cr_.name+".char",ec);std::string old=cr_.name;names=charNames(dir);crSwitch(names[0]);toast("Deleted "+old);}else toast("Keep at least one character");return;}
  if(id==760){crBrush_=!crBrush_;if(crBrush_&&cr_.hair!=6){cr_.hair=6;crDirty_=true;crT_=1;}if(crBrush_&&ecDist_>=2.f){Model* m=modelFor(e->asset);Vec3 p=scene_.worldPos(e->id);float h=m?m->height:1.8f;ecTarget_={p.x,p.y+h*0.925f,p.z};ecDist_=0.75f;ecYaw_=0.f;ecPitch_=0.02f;}return;}
  if(id==800){crComb_=!crComb_;if(crComb_)crTie_=false;return;}
  if(id==801){crTie_=!crTie_;if(crTie_)crComb_=false;return;}
  if(id==802){crColOpen_=!crColOpen_;return;}
  if(id>=810&&id<=813){static const float PX[4]={-0.03f,0.f,0.03f,-9.f};cr_.partX=PX[id-810];crDirty_=true;crT_=1;return;}
  if(id>=796&&id<=798){cr_.hairMode[crBrushT_]=(unsigned char)(id-796);crDirty_=true;crT_=1;return;}
  if(id==794||id==795){crHi_=id==795;unsigned cc=(crHi_?cr_.hairCol2:cr_.hairCol)[crBrushT_];rgb2hsv(cc?cc:cr_.col[1],crHSV_);return;}
  if(id>=780&&id<793){unsigned nc=id==780?0u:HAIR_P[id-781];(crHi_?cr_.hairCol2:cr_.hairCol)[crBrushT_]=nc;rgb2hsv(nc?nc:cr_.col[1],crHSV_);crDirty_=true;crT_=1;return;}
  if(id>=770&&id<780){crBrushT_=id-770;{unsigned cc=(crHi_?cr_.hairCol2:cr_.hairCol)[crBrushT_];rgb2hsv(cc?cc:cr_.col[1],crHSV_);}if(!crBrush_)crBrush_=true;return;}
  if(id==761||id==762){crBrushR_=clampf(crBrushR_*(id==762?1.25f:0.8f),0.008f,0.07f);return;}
  if(id==763||id==764){cr_.hairLen=clampf(cr_.hairLen*(id==764?1.3f:0.77f),0.3f,3.f);crDirty_=true;crT_=1;return;}
  if(id==765){crErase_=!crErase_;return;}
  if(id==766){cr_.hmap.clear();crDirty_=true;crT_=1;return;}
  if(id==706||id==707){crPage_=(crPage_+(id==707?1:NPG-1))%NPG;return;}
  if(id==710||id==711){cr_.hair=(cr_.hair+(id==711?1:5))%7;crDirty_=true;crT_=1;return;}
  if(id==712||id==713){cr_.outfit=(cr_.outfit+(id==713?1:2))%3;crDirty_=true;crT_=1;return;}
  if(id>=720&&id<727){crSel_=id-720;return;}
  if(id>=730&&id<742){const unsigned* pal=crSel_==0?SKIN_P:crSel_==1?HAIR_P:GEN_P;cr_.col[crSel_]=pal[id-730];crDirty_=true;crT_=1;return;}
  if(id==754){Model* m=modelFor(e->asset);Vec3 p=scene_.worldPos(e->id);float h=m?m->height:1.8f;if(ecDist_<2.f){ecTarget_={p.x,p.y+h*0.5f,p.z};ecDist_=std::max(5.0f,h*2.8f);}else{ecTarget_={p.x,p.y+h*0.925f,p.z};ecDist_=0.75f;ecYaw_=0.f;ecPitch_=0.02f;}return;}
  if(id==750){closeCreator();select(e->id);openAnimator();return;}
  if(id==751){Model* m=modelFor(e->asset);if(!m){toast("No model");return;}std::string err,out=data_+"/Models/Exports/"+cr_.name+".glb";if(exportGlb(*m,out,err))toast("Exported: Files > SabakEngine > Models > Exports");else toast("Export failed: "+err);return;}
  if(id==752){cr_.save(charDir(dir)+"/"+cr_.name+".char");cr_.saveJson(charDir(dir)+"/"+cr_.name+".json");saveScene(true);toast("Character saved");return;}
  if(id==753){   // smart randomizer: coherent gender / age / ethnicity / skin / hair, face sliders kept in a pleasant range (no monsters)
    CharDef d=cr_;static unsigned seed=0;seed=seed*1664525u+(unsigned)(t_*1000)+d.hair*7+12345u;auto rnd=[&](){seed=seed*1664525u+1013904223u;return (seed>>8&0xffff)/65535.f;};
    auto nrm=[&](float mu,float sd,float lo,float hi){float s=(rnd()+rnd()+rnd()-1.5f)*2.f;return std::min(hi,std::max(lo,mu+s*sd));};
    bool male=rnd()<0.55f;float age=rnd();age=age<0.18f?0.12f+rnd()*0.12f:age<0.72f?0.28f+rnd()*0.30f:0.6f+rnd()*0.35f;   // young / adult / older
    int eth=rnd()<0.34f?0:rnd()<0.5f?1:2;float ew[3]={0.08f,0.08f,0.08f};ew[eth]=0.76f;ew[(eth+1+(int)(rnd()*1.99f))%3]+=0.1f*rnd();
    d.hv[0]=male?nrm(0.9f,0.06f,0.75f,1.f):nrm(0.1f,0.06f,0.f,0.25f);d.hv[1]=age;d.hv[2]=male?nrm(0.55f,0.18f,0.2f,0.9f):nrm(0.35f,0.15f,0.1f,0.7f);d.hv[3]=nrm(0.5f,0.18f,0.15f,0.85f);d.hv[5]=ew[0];d.hv[6]=ew[1];d.hv[7]=ew[2];
    for(int k=8;k<32;k++)d.hv[k]=nrm(0.5f,0.14f,0.22f,0.78f);for(int k=32;k<40;k++)d.hv[k]=nrm(0.5f,0.12f,0.25f,0.75f);for(int k=0;k<48;k++)d.xs[k]=nrm(0.5f,0.10f,0.3f,0.7f);
    d.height=male?nrm(1.76f,0.07f,1.60f,1.95f):nrm(1.64f,0.06f,1.50f,1.80f);d.build=d.hv[3];d.muscle=d.hv[2];d.head=nrm(0.5f,0.1f,0.3f,0.7f);d.shoulder=male?nrm(0.6f,0.12f,0.35f,0.85f):nrm(0.4f,0.1f,0.2f,0.65f);
    static const int tone[3][4]={{4,5,9,10},{1,2,8,9},{0,7,1,8}};d.col[0]=SKIN_P[tone[eth][(int)(rnd()*3.99f)]];
    if(age>0.78f){d.col[1]=rnd()<0.6f?HAIR_P[6]:HAIR_P[7];}else{int hc[6]={0,0,1,1,2,3};d.col[1]=HAIR_P[hc[(int)(rnd()*5.99f)]];if(eth<2&&rnd()<0.2f)d.col[1]=HAIR_P[0];}
    if(male){int st[5]={1,1,5,3,(age>0.8f?0:1)};d.hair=st[(int)(rnd()*4.99f)];}else{int st[4]={2,3,4,3};d.hair=st[(int)(rnd()*3.99f)];}
    d.outfit=(int)(rnd()*2.99f);d.col[2]=GEN_P[(int)(rnd()*11.99f)];d.col[3]=GEN_P[(int)(rnd()*11.99f)];d.col[4]=GEN_P[(int)(rnd()*11.99f)];
    d.skinP[0]=eth==2?rnd()*0.5f:rnd()*0.2f;d.skinP[1]=std::max(0.f,(age-0.45f)*1.6f);d.skinP[2]=male&&age>0.25f&&d.hair!=0?rnd()*0.4f:0.f;d.skinP[3]=rnd()*0.4f;d.skinP[4]=age<0.5f&&rnd()<0.3f?rnd()*0.6f:0.f;d.skinP[5]=rnd()<0.5f?0.2f+rnd()*0.5f:0.f;d.skinP[6]=0.3f+rnd()*0.4f;d.layers=(rnd()<0.3f?1:0)|(rnd()<0.2f?2:0);d.col[5]=GEN_P[(int)(rnd()*11.99f)];d.col[6]=GEN_P[(int)(rnd()*11.99f)];
    cr_=d;crDirty_=true;crT_=1;return;}
}

void App::drawCreator(float W,float H){
  ui.rrect(0,0,W,40,0,BG1.with(0.97f),BG1.with(0.97f));ui.rrect(0,39,W,1,0,LINE,LINE);
  fbtn(5,10,7,100,26,"",0);ui.text("Done",60,12,12,WHITE,F_BOLD,1);ui.text("CHARACTER CREATOR",122,8,12,TXT,F_BOLD);ui.text("Drag to orbit  |  pinch to zoom",122,24,10,TXT3);
  // ---- left: character + sliders
  { float x=6,y=46,w=238,h=H-46-28;ui.shadow(x,y+2,w,h,5,10,Col::hex(0,0.35f));ui.rrect(x,y,w,h,5,BG1.with(0.96f),BG1.with(0.96f));ui.ring(x,y,w,h,5,1,LINE);ui.rrect(x+1,y+1,w-2,22,4,BG2,BG2);ui.text("BODY",x+12,y+7,10.5f,TXT2,F_BOLD);
    auto names=charNames(cur_>=0&&cur_<(int)projects_.size()?projects_[cur_].dir:"");
    drawToolBtn(702,x+8,y+28,20,22,"<");ui.rrect(x+30,y+28,98,22,3,BG3,BG3);ui.text(cr_.name,x+79,y+33,11,ORG,F_BOLD,1);drawToolBtn(703,x+130,y+28,20,22,">");drawToolBtn(704,x+154,y+28,40,22,"+ New");drawToolBtn(705,x+196,y+28,34,22,"Del");
    drawToolBtn(706,x+8,y+55,20,20,"<");ui.rrect(x+30,y+55,170,20,3,BG3,BG3);ui.text(PG_N[crPage_%NPG],x+115,y+59,10.5f,TXT,F_BOLD,1);drawToolBtn(707,x+202,y+55,20,20,">");
    for(int i=0;i<5;i++){const PS& sl=SLT[crPage_%NPG][i];if(sl.slot==-2)continue;float ry=SLY0+i*SLH;float t=std::max(0.f,std::min(1.f,slotGet(cr_,sl.slot)));ui.text(sl.n,x+14,ry+1,10.5f,TXT2,F_BOLD);char b[24];if(sl.slot==-1)std::snprintf(b,sizeof b,"%.2f m",cr_.height);else std::snprintf(b,sizeof b,"%d%%",(int)(t*100));ui.text(b,x+w-12,ry+1,10.5f,TXT,F_REG,2);
      ui.rrect(18,ry+14,208,5,2,BG0,BG0);ui.rrect(18,ry+14,208*t,5,2,ACC,ACC);ui.circle(18+208*t,ry+16.5f,6,WHITE,WHITE);}
    float y2=SLY0+5*SLH+4;ui.text("Hair",x+14,y2+5,10.5f,TXT2,F_BOLD);drawToolBtn(710,x+58,y2,20,20,"<");ui.rrect(x+80,y2,100,20,3,BG3,BG3);ui.text(HAIR_N[cr_.hair%7],x+130,y2+4,10.5f,TXT,F_BOLD,1);drawToolBtn(711,x+182,y2,20,20,">");
    y2+=26;ui.text("Outfit",x+14,y2+5,10.5f,TXT2,F_BOLD);drawToolBtn(712,x+58,y2,20,20,"<");ui.rrect(x+80,y2,100,20,3,BG3,BG3);ui.text(OUT_N[cr_.outfit%3],x+130,y2+4,10.5f,TXT,F_BOLD,1);drawToolBtn(713,x+182,y2,20,20,">");
    y2+=28;for(int i=0;i<7;i++)drawToolBtn(720+i,x+8+i*32,y2,30,20,PART_N[i],crSel_==i);
    y2+=26;const unsigned* pal=crSel_==0?SKIN_P:crSel_==1?HAIR_P:GEN_P;for(int i=0;i<12;i++){float sx=x+8+i*18.5f,sy=y2;btn(730+i,sx,sy,17,30);bool on=cr_.col[crSel_]==pal[i];ui.rrect(sx,sy,17,30,3,Col::hex(pal[i]),Col::hex(pal[i]));ui.ring(sx,sy,17,30,3,on?2.f:1.f,on?WHITE:LINE);}}
  // ---- right: actions
  { float w=164,x=W-w-6,y=46,h=170;ui.shadow(x,y+2,w,h,5,10,Col::hex(0,0.35f));ui.rrect(x,y,w,h,5,BG1.with(0.96f),BG1.with(0.96f));ui.ring(x,y,w,h,5,1,LINE);ui.rrect(x+1,y+1,w-2,22,4,BG2,BG2);ui.text("CHARACTER",x+12,y+7,10.5f,TXT2,F_BOLD);
    fbtn(750,x+10,y+30,w-20,30,"",0);ui.text("Animate this character",x+w/2,y+39,11.5f,WHITE,F_BOLD,1);
    drawToolBtn(751,x+10,y+68,w-20,26,"Export GLB");drawToolBtn(752,x+10,y+98,w-20,26,"Save");drawToolBtn(753,x+10,y+128,w-20,26,"Randomize");}
  { float w=164,x=W-w-6,y=222,h=H-222-28;ui.shadow(x,y+2,w,h,5,10,Col::hex(0,0.35f));ui.rrect(x,y,w,h,5,BG1.with(0.96f),BG1.with(0.96f));ui.ring(x,y,w,h,5,1,LINE);ui.rrect(x+1,y+1,w-2,18,4,BG2,BG2);ui.text("EXPRESSION",x+12,y+5,10,TXT2,F_BOLD);drawToolBtn(754,x+w-58,y+2,54,16,ecDist_<2.f?"Body cam":"Face cam");
    for(int i=0;i<6;i++){float ry=243+i*20;ui.text(EX_N[i],x+10,ry+2,9.5f,TXT2,F_BOLD);float t=cr_.ex[i];ui.rrect(x+78,ry+7,w-90,5,2,BG0,BG0);ui.rrect(x+78,ry+7,(w-90)*t,5,2,ACC,ACC);ui.circle(x+78+(w-90)*t,ry+9.5f,6,WHITE,WHITE);}}
  { static const char* BN[10]={"Short","Thick","Long","Woman","Curly","Dots","Spiky","Afro","Pony","Braid"};float bx=256,by=H-58;
    float top=crColOpen_?by-176:by-100;ui.rrect(bx-6,top,W-bx-182,by+30-top,5,BG1.with(0.94f),BG1.with(0.94f));ui.ring(bx-6,top,W-bx-182,by+30-top,5,1,LINE);
    if(crColOpen_){
      {static const char* MN[3]={"Streaks","Ombre","Roots"};for(int i=0;i<3;i++)drawToolBtn(796+i,bx+i*62,by-172,60,22,MN[i],cr_.hairMode[crBrushT_]==i);ui.text("Amount",bx+196,by-166,9.5f,TXT2,F_BOLD);float ax=bx+248,aw=100;ui.rrect(ax,by-163,aw,5,2,BG0,BG0);ui.rrect(ax,by-163,aw*cr_.hairMix[crBrushT_],5,2,ACC,ACC);ui.circle(ax+aw*cr_.hairMix[crBrushT_],by-160.5f,6,WHITE,WHITE);}
      drawToolBtn(794,bx,by-140,48,22,"Main",!crHi_);drawToolBtn(795,bx+50,by-140,48,22,"Light",crHi_);
      {static const char* HL[3]={"H","S","V"};for(int i=0;i<3;i++){float sx0=bx+104+i*98.f;ui.text(HL[i],sx0-9,by-136,9.5f,TXT2,F_BOLD);
          for(int k=0;k<14;k++){float t0=k/14.f;float r,g,b;if(i==0)hsv2rgb(t0,1.f,1.f,r,g,b);else if(i==1)hsv2rgb(crHSV_[0],t0,std::max(0.35f,crHSV_[2]),r,g,b);else hsv2rgb(crHSV_[0],crHSV_[1],t0,r,g,b);Col cc{r,g,b,1.f};ui.rrect(sx0+k*6.f,by-132,6.2f,9,0,cc,cc);}
          float tv=crHSV_[i];ui.circle(sx0+84*tv,by-127.5f,6,WHITE,WHITE);}}
      {unsigned cur=(crHi_?cr_.hairCol2:cr_.hairCol)[crBrushT_];ui.text(crHi_?"Light":"Colour",bx,by-100,9.5f,TXT2,F_BOLD);for(int i=0;i<13;i++){float sx=bx+46+i*24.f,sy=by-104;btn(780+i,sx,sy,22,22);unsigned cc=i==0?(crHi_?0x555555u:cr_.col[1]):HAIR_P[i-1];bool on=i==0?cur==0:cur==HAIR_P[i-1];ui.rrect(sx,sy,22,22,3,Col::hex(cc),Col::hex(cc));ui.ring(sx,sy,22,22,3,on?2.f:1.f,on?WHITE:LINE);if(i==0)ui.text("A",sx+11,sy+5,10,WHITE,F_BOLD,1);}}
    }
    // style row: parting + colours toggle
    ui.text("Part",bx,by-60,9.5f,TXT2,F_BOLD);{static const char* PN[4]={"L","C","R","Off"};int cur=cr_.partX<-5.f?3:cr_.partX<-0.01f?0:cr_.partX<0.01f?1:2;for(int i=0;i<4;i++)drawToolBtn(810+i,bx+32+i*42,by-66,40,24,PN[i],cur==i);}
    drawToolBtn(802,bx+212,by-66,86,24,crColOpen_?"Colours  -":"Colours  +",crColOpen_);
    for(int i=0;i<10;i++)drawToolBtn(770+i,bx+i*41,by-34,39,26,BN[i],crBrushT_==i);
    drawToolBtn(760,bx,by,82,26,crBrush_?"Brush: ON":"Hair brush",crBrush_);drawToolBtn(761,bx+86,by,30,26,"Sz-");drawToolBtn(762,bx+118,by,30,26,"Sz+");drawToolBtn(763,bx+152,by,30,26,"Ln-");drawToolBtn(764,bx+184,by,30,26,"Ln+");drawToolBtn(765,bx+218,by,46,26,"Erase",crErase_);drawToolBtn(766,bx+268,by,40,26,"Clear");drawToolBtn(800,bx+312,by,46,26,"Comb",crComb_);drawToolBtn(801,bx+362,by,40,26,"Tie",crTie_);
    if(crBrush_)ui.text(crTie_?"Tap where the pony/braid is tied.":crComb_?"Drag to comb the hair direction.":"Drag on the head to grow hair; repeat = thicker.",bx+300,by-58,9.f,TXT3);}
  if(crBrush_||!cr_.hmap.empty())crBrushOverlay(W,H);
  ui.rrect(0,H-22,W,22,0,BG1.with(0.97f),BG1.with(0.97f));ui.rrect(0,H-22,W,1,0,LINE,LINE);ui.text("Auto-rigged on every change. Animate uses the hero library; export keeps all animations.",10,H-16,10,TXT3);
}

// ---- hair brush: pick the head surface under the finger (front-most projected vertex), add density in a radius
static const std::vector<int>& headVerts(const Model* m,float& maxY){static const Model* lm=nullptr;static size_t ln=0;static std::vector<int> hv;static float my=0;
  if(lm!=m||ln!=m->prims[0].cv.size()){lm=m;ln=m->prims[0].cv.size();hv.clear();my=-1e9f;for(auto& v:m->prims[0].cv)my=std::max(my,v.p[1]);for(size_t i=0;i<ln;i++)if(m->prims[0].cv[i].p[1]>my-0.26f)hv.push_back((int)i);}
  maxY=my;return hv;}
bool App::crDab(float px,float py,float ddx,float ddy,float stepPx){Entity* e=crEntity();if(!e)return false;Model* m=modelFor(e->asset);if(!m||m->prims.empty())return false;
  float my;const auto& hv=headVerts(m,my);const auto& cv=m->prims[0].cv;Mat4 w=scene_.world(e->id)*Mat4::scale({m->fit,m->fit,m->fit})*Mat4::translate({0,-m->foot,0});Vec3 cam=r_->cameraPos();
  float s=ui.s(),bestD=1e9f;int best=-1;
  for(int i:hv){const SkinVertex& v=cv[i];Vec3 P{w.m[0]*v.p[0]+w.m[4]*v.p[1]+w.m[8]*v.p[2]+w.m[12],w.m[1]*v.p[0]+w.m[5]*v.p[1]+w.m[9]*v.p[2]+w.m[13],w.m[2]*v.p[0]+w.m[6]*v.p[1]+w.m[10]*v.p[2]+w.m[14]};
    Vec3 N{w.m[0]*v.n[0]+w.m[4]*v.n[1]+w.m[8]*v.n[2],w.m[1]*v.n[0]+w.m[5]*v.n[1]+w.m[9]*v.n[2],w.m[2]*v.n[0]+w.m[6]*v.n[1]+w.m[10]*v.n[2]};
    if(dot(N,cam-P)<=0)continue;float sx,sy;if(!r_->project(P,sx,sy))continue;float d2=(sx-px)*(sx-px)+(sy-py)*(sy-py);if(d2>(14*s)*(14*s))continue;float dist=len(cam-P);float score=dist+d2*1e-6f;if(score<bestD){bestD=score;best=i;}}
  if(best<0)return false;const SkinVertex& H=cv[best];float R=crBrushR_/std::max(0.5f,m->fit);bool any=false;
  {Vec3 Hw{w.m[0]*H.p[0]+w.m[4]*H.p[1]+w.m[8]*H.p[2]+w.m[12],w.m[1]*H.p[0]+w.m[5]*H.p[1]+w.m[9]*H.p[2]+w.m[13],w.m[2]*H.p[0]+w.m[6]*H.p[1]+w.m[10]*H.p[2]+w.m[14]};float ax,ay,bx2,by2,cx2,cy2,dx2,dy2;
   if(r_->project(Hw,ax,ay)){float rp=0;if(r_->project(Hw+Vec3{crBrushR_,0,0},bx2,by2))rp=std::max(rp,std::fabs(bx2-ax)+std::fabs(by2-ay));if(r_->project(Hw+Vec3{0,0,crBrushR_},cx2,cy2))rp=std::max(rp,std::fabs(cx2-ax)+std::fabs(cy2-ay));if(r_->project(Hw+Vec3{0,crBrushR_,0},dx2,dy2))rp=std::max(rp,std::fabs(dx2-ax)+std::fabs(dy2-ay));if(rp>4.f)crRpx_=rp;}}
  if(crTie_){cr_.hasTie=true;cr_.tie[0]=H.p[0]+H.n[0]*0.004f;cr_.tie[1]=H.p[1]+H.n[1]*0.004f;cr_.tie[2]=H.p[2]+H.n[2]*0.004f;crPainted_=true;return true;}
  float amtBase=stepPx<=0.f?0.14f:0.5f*std::min(1.f,stepPx/std::max(4.f,crRpx_));
  float cdir[3]={0,0,0};bool combOk=false;
  if(crComb_&&stepPx>0.f){   // model-space tangent that best follows the finger direction on screen
    float hx,hy;if(r_->project(Vec3{w.m[0]*H.p[0]+w.m[4]*H.p[1]+w.m[8]*H.p[2]+w.m[12],w.m[1]*H.p[0]+w.m[5]*H.p[1]+w.m[9]*H.p[2]+w.m[13],w.m[2]*H.p[0]+w.m[6]*H.p[1]+w.m[10]*H.p[2]+w.m[14]},hx,hy)){
      float sx=0,sy=0,sz=0;for(int i:hv){const SkinVertex& v=cv[i];float dx=v.p[0]-H.p[0],dy=v.p[1]-H.p[1],dz=v.p[2]-H.p[2];if(dx*dx+dy*dy+dz*dz>R*R||dx*dx+dy*dy+dz*dz<1e-8f)continue;
        Vec3 P{w.m[0]*v.p[0]+w.m[4]*v.p[1]+w.m[8]*v.p[2]+w.m[12],w.m[1]*v.p[0]+w.m[5]*v.p[1]+w.m[9]*v.p[2]+w.m[13],w.m[2]*v.p[0]+w.m[6]*v.p[1]+w.m[10]*v.p[2]+w.m[14]};float vx,vy;if(!r_->project(P,vx,vy))continue;float ex=vx-hx,ey=vy-hy;float el=std::sqrt(ex*ex+ey*ey);if(el<1e-3f)continue;float al=(ex*ddx+ey*ddy)/el;if(al<=0)continue;al*=al;float ml=std::sqrt(dx*dx+dy*dy+dz*dz);sx+=al*dx/ml;sy+=al*dy/ml;sz+=al*dz/ml;}
      float tn=sx*H.n[0]+sy*H.n[1]+sz*H.n[2];sx-=tn*H.n[0];sy-=tn*H.n[1];sz-=tn*H.n[2];float l=std::sqrt(sx*sx+sy*sy+sz*sz);if(l>1e-4f){cdir[0]=sx/l;cdir[1]=sy/l;cdir[2]=sz/l;combOk=true;}}}
  for(int i:hv){const SkinVertex& v=cv[i];float dx=v.p[0]-H.p[0],dy=v.p[1]-H.p[1],dz=v.p[2]-H.p[2];float d=std::sqrt(dx*dx+dy*dy+dz*dz);if(d>R)continue;
    if(v.n[0]*H.n[0]+v.n[1]*H.n[1]+v.n[2]*H.n[2]<0.2f)continue;
    float fall=1.f-d/R;fall=fall*fall*(3.f-2.f*fall);
    if(crComb_){if(combOk){cr_.flowDab(v.p[0],v.p[1],v.p[2],cdir,0.45f*fall);any=true;}continue;}
    cr_.hairDab(v.p[0],v.p[1],v.p[2],(crErase_?-1.f:1.f)*amtBase*fall,crBrushT_);any=true;}
  if(any){crPainted_=true;if(!crErase_&&!crComb_)cr_.hair=6;}return any;}
bool App::crPaint(float px,float py){float s=ui.s();bool any=false;
  if(crLX_<0){any=crDab(px,py,0,0,0);crLX_=px;crLY_=py;return any;}
  float dx=px-crLX_,dy=py-crLY_;float dist=std::sqrt(dx*dx+dy*dy);float stp=std::max(4.f*s,0.3f*crRpx_);if(dist<stp*0.6f)return false;
  int n=std::max(1,(int)std::ceil(dist/stp));for(int i=1;i<=n;i++){float f=(float)i/n;any|=crDab(crLX_+dx*f,crLY_+dy*f,dx/dist,dy/dist,dist/n);}
  crLX_=px;crLY_=py;return any;}
void App::crBrushOverlay(float W,float H){(void)W;(void)H;Entity* e=crEntity();if(!e)return;Model* m=modelFor(e->asset);if(!m||m->prims.empty())return;
  float my;const auto& hv=headVerts(m,my);const auto& cv=m->prims[0].cv;Mat4 w=scene_.world(e->id)*Mat4::scale({m->fit,m->fit,m->fit})*Mat4::translate({0,-m->foot,0});Vec3 cam=r_->cameraPos();float s=ui.s();
  for(size_t k=0;k<hv.size();k+=2){const SkinVertex& v=cv[hv[k]];float d=cr_.hairDensAt(v.p[0],v.p[1],v.p[2]);if(d<0.02f)continue;
    Vec3 P{w.m[0]*v.p[0]+w.m[4]*v.p[1]+w.m[8]*v.p[2]+w.m[12],w.m[1]*v.p[0]+w.m[5]*v.p[1]+w.m[9]*v.p[2]+w.m[13],w.m[2]*v.p[0]+w.m[6]*v.p[1]+w.m[10]*v.p[2]+w.m[14]};
    Vec3 N{w.m[0]*v.n[0]+w.m[4]*v.n[1]+w.m[8]*v.n[2],w.m[1]*v.n[0]+w.m[5]*v.n[1]+w.m[9]*v.n[2],w.m[2]*v.n[0]+w.m[6]*v.n[1]+w.m[10]*v.n[2]};
    if(dot(N,cam-P)<=0)continue;float sx,sy;if(!r_->project(P,sx,sy))continue;{static const unsigned pc[10]={0x2a7fff,0xff9f1c,0x2ecc71,0xff4d8d,0xb36bff,0xffffff,0xff5533,0x20d0d0,0xffe066,0x9be15d};int tt=0;cr_.hairDensAt(v.p[0],v.p[1],v.p[2],&tt);Col cc=Col::hex(pc[std::min(9,tt)],0.25f+0.5f*d);ui.circle(sx/s,sy/s,1.6f,cc,cc);}}}
}
