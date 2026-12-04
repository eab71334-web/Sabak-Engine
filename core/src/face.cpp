// Sabak Core - face animation: emotions (FACS-style presets), natural blinking, micro-expressions. Drives the ARKit-style morphs built in human.cpp.
#include <cmath>
#include <cstring>
#include <cstdint>
#include <algorithm>
#include <map>
#include "model.h"
namespace sk {
struct FaceState{
  std::vector<int> idx;                      // morph index per kFaceNames entry (-1 if missing)
  std::vector<float> cur,tgtv,out;           // smoothed emotion weights / current emotion target / last written
  std::string emo="neutral";float emoK=0;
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
void ModelInst::setEmotion(const std::string& name,float k){if(!face)face=std::make_shared<FaceState>();if(face->emo==name&&std::fabs(face->emoK-k)<1e-3f)return;face->emo=name;face->emoK=k;}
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
  // blink: fast close, slower open; heavy emotions blink less, tired more
  float blink=0;
  if(F.blinkT<0){F.nextBlink-=dt;if(F.nextBlink<=0){F.blinkT=0;F.blinkLen=0.2f+F.rnd()*0.05f;F.dbl=F.rnd()<0.18f;}}
  else{F.blinkT+=dt;float c=0.065f,L=F.blinkLen;float x=F.blinkT;
    blink=x<c?x/c:(x<L?1.f-(x-c)/(L-c):0.f);blink=blink*blink*(3-2*blink);
    if(x>=L){if(F.dbl){F.dbl=false;F.blinkT=0;}else{F.blinkT=-1;float base=(F.emo=="anger"||F.emo=="fear"||F.emo=="terrified")?5.5f:F.emo=="tired"?2.0f:3.2f;F.nextBlink=base*(0.6f+F.rnd()*0.9f);}}}
  bool dirty=false;for(int i=0;i<NF;i++){float v=F.cur[i];if(i<2)v=std::max(v,blink*(1.f-F.cur[i+2]*0.9f));v=std::min(1.f,std::max(0.f,v));int k=F.idx[i];if(k<0)continue;if(std::fabs(v-F.out[i])>0.003f){F.out[i]=v;m->morphW[k]=v;dirty=true;}}
  return dirty;
}
}
