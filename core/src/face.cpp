// Sabak Core - face animation: emotions (FACS-style presets), natural blinking, micro-expressions. Drives the ARKit-style morphs built in human.cpp.
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <cstring>
#include <cstdint>
#include <algorithm>
#include <map>
#include <memory>
#include "model.h"
namespace sk {
struct FaceState{
  std::vector<int> idx;                      // morph index per kFaceNames entry (-1 if missing)
  std::vector<float> cur,tgtv,out;           // smoothed emotion weights / current emotion target / last written
  std::string emo="neutral";float emoK=0;
  std::shared_ptr<std::vector<float>> pcm;int rate=24000;float ls=-1,env=0,jawS=0,rndS=0,wideS=0,fricS=0,clsS=0;
  struct Cue{float s,e;char v;};std::vector<Cue> cues;float cs=-1;std::vector<float> drv;bool drvOn=false;
  float t=0,nextBlink=1.5f,blinkT=-1,blinkLen=0.2f;bool dbl=false;float lid=0;uint32_t rng=12345;
  float rnd(){rng=rng*1664525u+1013904223u;return (rng>>8)/16777216.f;}
};
static const char* kFN[]={"eyeBlinkL","eyeBlinkR","eyeWideL","eyeWideR","eyeSquintL","eyeSquintR","browDownL","browDownR","browInnerUp","browOuterUpL","browOuterUpR","jawOpen","jawForward",
 "mouthSmileL","mouthSmileR","mouthFrownL","mouthFrownR","mouthPucker","mouthFunnel","mouthClose","mouthPressL","mouthPressR","mouthStretchL","mouthStretchR","mouthUpperUpL","mouthUpperUpR",
 "mouthLowerDownL","mouthLowerDownR","noseSneerL","noseSneerR","noseDilateL","noseDilateR","cheekSquintL","cheekSquintR","cheekPuff","neckTense"};
static const int NF=(int)(sizeof(kFN)/sizeof(kFN[0]));
static int fi(const char* n){for(int i=0;i<NF;i++)if(!std::strcmp(kFN[i],n))return i;return -1;}
using W=std::vector<std::pair<const char*,float>>;
static const std::map<std::string,W>& presets(){static std::map<std::string,W> P={
 {"neutral",{}},
 {"happy",{{"mouthSmileL",.8f},{"mouthSmileR",.8f},{"cheekSquintL",.6f},{"cheekSquintR",.6f},{"eyeSquintL",.3f},{"eyeSquintR",.3f},{"browOuterUpL",.1f},{"browOuterUpR",.1f}}},
 {"fakesmile",{{"mouthSmileL",.75f},{"mouthSmileR",.7f},{"mouthStretchL",.25f},{"mouthStretchR",.25f}}},
 {"sad",{{"browInnerUp",.8f},{"mouthFrownL",.6f},{"mouthFrownR",.6f},{"browDownL",.15f},{"browDownR",.15f},{"mouthPressL",.15f},{"mouthPressR",.15f},{"eyeBlinkL",.18f},{"eyeBlinkR",.18f}}},
 {"fear",{{"eyeWideL",1.f},{"eyeWideR",1.f},{"browInnerUp",.9f},{"browOuterUpL",.5f},{"browOuterUpR",.5f},{"mouthStretchL",.6f},{"mouthStretchR",.6f},{"jawOpen",.2f},{"neckTense",.8f}}},
 {"anger",{{"browDownL",1.f},{"browDownR",1.f},{"eyeSquintL",.5f},{"eyeSquintR",.5f},{"noseSneerL",.4f},{"noseSneerR",.4f},{"mouthPressL",.6f},{"mouthPressR",.6f},{"mouthUpperUpL",.3f},{"mouthUpperUpR",.3f},{"jawForward",.3f},{"neckTense",.3f}}},
 {"surprise",{{"eyeWideL",.9f},{"eyeWideR",.9f},{"browInnerUp",.8f},{"browOuterUpL",.9f},{"browOuterUpR",.9f},{"jawOpen",.55f}}},
 {"disgust",{{"noseSneerL",.9f},{"noseSneerR",.9f},{"mouthUpperUpL",.7f},{"mouthUpperUpR",.7f},{"browDownL",.5f},{"browDownR",.5f},{"eyeSquintL",.4f},{"eyeSquintR",.4f},{"mouthFrownL",.3f},{"mouthFrownR",.3f}}},
 {"contempt",{{"mouthSmileR",.6f},{"cheekSquintR",.2f},{"mouthPressL",.4f},{"browDownL",.2f}}},
 {"pain",{{"eyeSquintL",.9f},{"eyeSquintR",.9f},{"browInnerUp",.5f},{"browDownL",.5f},{"browDownR",.5f},{"mouthStretchL",.6f},{"mouthStretchR",.6f},{"noseSneerL",.4f},{"noseSneerR",.4f},{"jawOpen",.15f}}},
 {"tired",{{"eyeBlinkL",.4f},{"eyeBlinkR",.4f},{"browInnerUp",.15f},{"mouthFrownL",.1f},{"mouthFrownR",.1f}}},
 {"terrified",{{"eyeWideL",1.f},{"eyeWideR",1.f},{"browInnerUp",1.f},{"browOuterUpL",.7f},{"browOuterUpR",.7f},{"mouthStretchL",.8f},{"mouthStretchR",.8f},{"jawOpen",.5f},{"neckTense",1.f},{"noseDilateL",.6f},{"noseDilateR",.6f}}}};return P;}
bool ModelInst::hasFaceRig() const{return m&&m->morphIndex("eyeBlinkL")>=0;}
void ModelInst::faceDrive(const std::vector<std::pair<std::string,float>>* w){if(!face)face=std::make_shared<FaceState>();FaceState& F=*face;if(!w){F.drvOn=false;return;}F.drv.assign(NF,0.f);for(auto& p:*w)for(int i=0;i<NF;i++)if(p.first==kFN[i])F.drv[i]=std::min(1.f,p.second*1.15f);F.drvOn=true;}
void ModelInst::setEmotion(const std::string& name,float k){if(!face)face=std::make_shared<FaceState>();if(face->emo==name&&std::fabs(face->emoK-k)<1e-3f)return;face->emo=name;face->emoK=k;}
void ModelInst::lipSync(std::shared_ptr<std::vector<float>> pcm,int rate){if(!face){face=std::make_shared<FaceState>();face->rng=(uint32_t)(uintptr_t)this*2654435761u+7;face->nextBlink=1.f+face->rnd()*3.f;}face->pcm=pcm;face->rate=rate>0?rate:24000;face->ls=pcm?0.f:-1.f;}
int ModelInst::lipSyncCues(const std::string& src,bool fromFile){
  std::string js=src;if(fromFile){FILE* fp=std::fopen(src.c_str(),"rb");if(!fp)return 0;js.clear();char b[4096];size_t n;while((n=std::fread(b,1,sizeof b,fp))>0)js.append(b,n);std::fclose(fp);}
  if(!face){face=std::make_shared<FaceState>();face->rng=(uint32_t)(uintptr_t)this*2654435761u+7;face->nextBlink=1.f+face->rnd()*3.f;}
  face->cues.clear();size_t p=0;
  auto num=[&](const char* key,size_t from,float& o)->bool{size_t k=js.find(key,from);if(k==std::string::npos)return false;k=js.find(':',k);if(k==std::string::npos)return false;o=(float)std::atof(js.c_str()+k+1);return true;};
  while((p=js.find("\"start\"",p))!=std::string::npos){
    FaceState::Cue c{0,0,'X'};if(!num("\"start\"",p,c.s)||!num("\"end\"",p,c.e))break;
    size_t kv=js.find("\"value\"",p);if(kv==std::string::npos)break;size_t q=js.find('"',js.find(':',kv)+1);if(q==std::string::npos||q+1>=js.size())break;c.v=js[q+1];
    face->cues.push_back(c);p=kv+7;}
  face->cs=face->cues.empty()?-1.f:0.f;return (int)face->cues.size();}
void ModelInst::lipSyncStop(){if(face){face->pcm.reset();face->ls=-1;face->cues.clear();face->cs=-1;}}
bool ModelInst::lipSyncing() const{return face&&((face->pcm&&face->ls>=0)||face->cs>=0);}
bool ModelInst::faceUpdate(float dt){
  if(!m||m->morphNames.empty())return false;
  if(!face){face=std::make_shared<FaceState>();face->rng=(uint32_t)(uintptr_t)this*2654435761u+7;face->nextBlink=1.f+face->rnd()*3.f;}
  FaceState& F=*face;
  if(F.idx.empty()){F.idx.resize(NF);for(int i=0;i<NF;i++)F.idx[i]=m->morphIndex(kFN[i]);F.cur.assign(NF,0.f);F.out.assign(NF,-1.f);if(F.idx[0]<0)return false;}
  dt=std::min(dt,0.1f);F.t+=dt;
  // emotion target
  std::vector<float> tg(NF,0.f);auto it=presets().find(F.emo);if(it!=presets().end())for(auto& p:it->second){int k=fi(p.first);if(k>=0)tg[k]=std::min(1.f,p.second*F.emoK);}
  // micro-expressions: slow noise so the face never freezes
  float n1=std::sin(F.t*0.7f)*std::sin(F.t*1.9f+1.f),n2=std::sin(F.t*0.5f+2.f)*std::sin(F.t*1.3f);
  tg[fi("browInnerUp")]=std::min(1.f,tg[fi("browInnerUp")]+std::max(0.f,n1)*0.06f);
  tg[fi("browOuterUpL")]=std::min(1.f,tg[fi("browOuterUpL")]+std::max(0.f,n2)*0.05f);tg[fi("browOuterUpR")]=std::min(1.f,tg[fi("browOuterUpR")]+std::max(0.f,-n2)*0.05f);
  float br=0.5f+0.5f*std::sin(F.t*1.9f);tg[fi("noseDilateL")]=std::min(1.f,tg[fi("noseDilateL")]+br*0.05f);tg[fi("noseDilateR")]=std::min(1.f,tg[fi("noseDilateR")]+br*0.05f);
  tg[fi("mouthSmileL")]=std::min(1.f,tg[fi("mouthSmileL")]+std::max(0.f,n1)*0.04f);
  float a=1.f-std::exp(-dt*7.f);for(int i=0;i<NF;i++)F.cur[i]+=(tg[i]-F.cur[i])*a;
  // in-engine lip-sync: read the audio being played around "now" and shape the mouth from it (works on any character with the face rig)
  if(F.pcm&&F.ls>=0){
    F.ls+=dt;long n=(long)F.pcm->size();long c=(long)(F.ls*F.rate);
    if(c>=n){F.pcm.reset();F.ls=-1;}
    else{
      long w=std::max(64L,(long)(F.rate*0.024f)),s0=std::max(0L,c-w/2),s1=std::min(n,c+w/2);
      double e2=0,lo=0,hi=0,lp=0;int zc=0;float pv=0;const float* p=F.pcm->data();
      for(long i=s0;i<s1;i++){float x=p[i];e2+=x*x;lp+=(x-lp)*0.12;lo+=lp*lp;double h=x-lp;hi+=h*h;if(i>s0&&((x>=0)!=(pv>=0)))zc++;pv=x;}
      float cnt=(float)std::max(1L,s1-s0),rms=(float)std::sqrt(e2/cnt);
      float zr=zc/(cnt/F.rate)*0.5f;                       // approx dominant frequency in Hz
      float en=std::min(1.f,rms*5.5f);en=en<0.06f?0.f:(en-0.06f)/0.94f;
      float hf=(float)(hi/(lo+hi+1e-9));                   // high-frequency share: s, f, sh
      float fric=std::min(1.f,std::max(0.f,(hf-0.35f)*3.f))*en;
      float voiced=en*(1.f-fric);
      float round=voiced*std::min(1.f,std::max(0.f,(1100.f-zr)/700.f));   // low formants: oo / oh
      float wide=voiced*std::min(1.f,std::max(0.f,(zr-1500.f)/1200.f));   // high formants: ee / eh
      float jaw=std::pow(en,0.75f)*(1.f-0.55f*fric)*(1.f-0.35f*wide);
      float k=1.f-std::exp(-dt*26.f);
      F.jawS+=(jaw-F.jawS)*k;F.rndS+=(round-F.rndS)*k;F.wideS+=(wide-F.wideS)*k;F.fricS+=(fric-F.fricS)*k;F.clsS+=((en<0.02f?1.f:0.f)-F.clsS)*(1.f-std::exp(-dt*18.f));
    }
  }
  if(F.cs>=0&&!F.pcm){
    F.cs+=dt;char v='X';bool done=true;for(auto& c:F.cues){if(F.cs<c.e)done=false;if(F.cs>=c.s&&F.cs<c.e)v=c.v;}
    if(done){F.cues.clear();F.cs=-1;v='X';}
    float jaw=0,rd=0,wd=0,fr=0,cl=0;   // Rhubarb shapes -> same smoothed channels as audio lip-sync
    switch(v){case 'A':cl=1.f;break;case 'B':jaw=0.12f;wd=0.55f;break;case 'C':jaw=0.55f;wd=0.3f;break;case 'D':jaw=1.f;wd=0.15f;break;
      case 'E':jaw=0.4f;rd=0.55f;break;case 'F':jaw=0.12f;rd=1.f;break;case 'G':jaw=0.18f;fr=1.f;break;case 'H':jaw=0.4f;wd=0.15f;break;default:break;}
    float k=1.f-std::exp(-dt*26.f);F.jawS+=(jaw-F.jawS)*k;F.rndS+=(rd-F.rndS)*k;F.wideS+=(wd-F.wideS)*k;F.fricS+=(fr-F.fricS)*k;F.clsS+=(cl-F.clsS)*k;
  }
  if(!F.pcm&&F.cs<0){float k=1.f-std::exp(-dt*14.f);F.jawS-=F.jawS*k;F.rndS-=F.rndS*k;F.wideS-=F.wideS*k;F.fricS-=F.fricS*k;F.clsS-=F.clsS*k;}
  if(F.jawS>0.004f||F.rndS>0.004f||F.wideS>0.004f||F.fricS>0.004f||F.clsS>0.004f){
    auto add=[&](const char* nm,float v){int q=fi(nm);if(q>=0)F.cur[q]=std::min(1.f,std::max(F.cur[q],v));};
    add("jawOpen",F.jawS*0.85f);add("mouthFunnel",F.rndS*0.8f);add("mouthPucker",F.rndS*0.55f);
    add("mouthStretchL",F.wideS*0.6f+F.fricS*0.4f);add("mouthStretchR",F.wideS*0.6f+F.fricS*0.4f);
    add("mouthUpperUpL",F.fricS*0.4f+F.jawS*0.15f);add("mouthUpperUpR",F.fricS*0.4f+F.jawS*0.15f);
    add("mouthLowerDownL",F.jawS*0.3f);add("mouthLowerDownR",F.jawS*0.3f);
    if(F.pcm||F.cs>=0)add("mouthClose",F.clsS*0.7f*(1.f-F.jawS));
  }
  // blink: fast close, slower open; heavy emotions blink less, tired more
  float blink=0;
  if(F.blinkT<0){F.nextBlink-=dt;if(F.nextBlink<=0){F.blinkT=0;F.blinkLen=0.2f+F.rnd()*0.05f;F.dbl=F.rnd()<0.18f;}}
  else{F.blinkT+=dt;float c=0.065f,L=F.blinkLen;float x=F.blinkT;
    blink=x<c?x/c:(x<L?1.f-(x-c)/(L-c):0.f);blink=blink*blink*(3-2*blink);
    if(x>=L){if(F.dbl){F.dbl=false;F.blinkT=0;}else{F.blinkT=-1;float base=(F.emo=="anger"||F.emo=="fear"||F.emo=="terrified")?5.5f:F.emo=="tired"?2.0f:3.2f;F.nextBlink=base*(0.6f+F.rnd()*0.9f);}}}
  if(F.drvOn&&(int)F.drv.size()==NF){for(int i=0;i<NF;i++)F.cur[i]=F.drv[i];blink=0;}
  bool dirty=false;for(int i=0;i<NF;i++){float v=F.cur[i];if(i<2)v=std::max(v,blink*(1.f-F.cur[i+2]*0.9f));v=std::min(1.f,std::max(0.f,v));int k=F.idx[i];if(k<0)continue;if(std::fabs(v-F.out[i])>0.003f){F.out[i]=v;m->morphW[k]=v;dirty=true;}}
  return dirty;
}
}
