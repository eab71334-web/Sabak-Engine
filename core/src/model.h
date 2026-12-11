// Sabak Core - glTF skinned models: loading (cgltf + stb_image), skeletal animation with cross-fade.
#pragma once
#include <string>
#include <vector>
#include <map>
#include <array>
#include <memory>
#include <functional>
#include "renderer.h"
namespace sk {
extern std::string g_assetDir;                       // folder holding hero.glb, horse.glb and tex/
struct ModelMat { unsigned tex=0; float col[4]={1,1,1,1}; float c2[4]={0,0,0,-1}; /*c2 = hair gradient colour + mode/amount, w<0 off*/ bool mask=false; int kind=0; std::vector<unsigned char> img; std::string mime; };
struct ModelPrim { int mesh=-1; int mat=0; std::vector<SkinVertex> cv; std::vector<uint32_t> ci; std::vector<std::vector<float>> md; int lodMesh[4]={-1,-1,-1,-1}; int lodTris[4]={0,0,0,0}; };   // md[k] = position deltas (3 per vertex) of morph target k, empty = no effect
struct TRS { Vec3 t; float r[4]={0,0,0,1}; Vec3 s{1,1,1}; };
struct AnimChannel { int node=0,path=0; bool step=false; std::vector<float> t,v; };   // path 0 translation, 1 rotation, 2 scale
struct Anim { std::string name; float dur=0; std::vector<AnimChannel> ch; };
struct ClipKey { float t=0; Vec3 rot,pos; int ease=1; float bz[4]={0.42f,0.f,0.58f,1.f}; };   // ease: 0 linear 1 smooth 2 ease-in 3 ease-out 4 step            // rot in degrees (added to the base pose), pos in cm
struct ClipDef { std::string name,base; float dur=1.5f; std::map<int,std::vector<ClipKey>> keys; bool raw=false,loop=true,inPlace=false,lib=false; std::string overlay; int mask=0; float weight=1.f; std::vector<std::pair<float,std::string>> events; std::vector<std::pair<int,Vec3>> pins; };   // overlay: second clip layered over base on a body mask (0 upper,1 lower,2 full)
float easeF(int e,float f); float easeBz(const float* b,float x);
void clipEval(const std::vector<ClipKey>& ks,float t,Vec3& rot,Vec3& pos);   // raw = baked/retargeted data kept as-is
struct SMState { std::string name,clip; };
struct SMTrans { int from=0,to=0,kind=0; float val=1.f; std::string trig; };   // from -1 = any state; kind 0 speed> 1 speed< 2 trigger 3 clip finished
struct BlendPoint { float v=0; std::string clip; };
struct BlendTree { std::string name; std::vector<BlendPoint> pts; };   // 1-D blend tree: clips placed along a parameter (speed); neighbours are mixed at the same normalised phase (foot-synced)
struct AddLayer { std::string clip; float t=0,speed=1,weight=1,fadeIn=0.10f,fadeOut=0.25f,age=0; bool loop=false; int mask=-1; };   // additive layer: (clip - its first frame) added on top of the base pose, optionally limited to one bone subtree
struct RagState;
struct FaceState;
struct Fx { bool gait=true,breath=true,secondary=true,foot=true; };
struct Model {
  float skinP[4]={0.f,0.f,1.f,0.5f};   // freckles, wrinkles, stubble, oil (kind-1 shader)
  float skinP2[4]={0.f,0.f,0.5f,0.f};   // acne, moles, pores (kind-1 shader)
  float sway[3]={0,0,0};   // hair sway (model space), applied in the vertex shader to kind-16 meshes
  std::string name; std::vector<ModelPrim> prims; std::vector<ModelMat> mats;
  std::vector<int> parent; std::vector<std::string> nodeName; std::vector<TRS> rest; std::vector<int> joints; std::vector<Mat4> ibm; std::vector<Anim> anims;
  std::vector<std::string> morphNames; mutable int flState=0,flHead=-1; mutable float flm[10]={0}; mutable Mat4 flInvRest; bool faceLandmarks() const; int lodMeshOf(Renderer& r,const ModelPrim& p,int lod) const; mutable std::vector<float> morphW; void applyMorphs(Renderer& r) const; int morphIndex(const std::string& n) const;
  int jacketPrim=-1;   // prim index of the jacket layer (real cloth sim), -1 = none
  float fit=1, foot=0, height=1.8f, radius=1.2f;       // fit scales the raw model to `height` metres, foot is the raw min Y
  int animIndex(const std::string& n) const { for(size_t i=0;i<anims.size();i++) if(anims[i].name==n) return (int)i; return -1; }
  void sample(int anim,float t,std::vector<TRS>& out) const;
  std::vector<SMState> smStates; std::vector<SMTrans> smTrans; bool saveSM(const std::string& dir,const std::string& id) const; void loadSM(const std::string& dir,const std::string& id);
  Fx fx; mutable std::vector<int> footNodes; mutable std::vector<float> footRestY; mutable bool footInit=false;
  std::vector<ClipDef> clips; std::vector<Anim> rawData; int builtin=0; bool autoRig=false;      // anims[builtin+i] is the baked clip i
  void bakeClip(int ci); void basePose(int ci,float t,std::vector<TRS>& p) const;
  std::string boneRole(int node) const; int mirrorNode(int node) const; bool isUpper(int node) const;
  void sampleLoco(float param,float phase,std::vector<TRS>& out) const; float locoCycle(float param) const;
  std::vector<BlendTree> trees; int treeIndex(const std::string& n) const; int addTree(const BlendTree& t);
  void sampleTree(int ti,float param,float phase,std::vector<TRS>& out) const; float treeCycle(int ti,float param) const;
  mutable int rootIdx=-2; int rootNode() const; int roleNodeIdx(const std::string& role) const;
  void makeMotionLibrary();   // default blend tree "Move" (idle/walk/run) + additive hit/flinch layers, built from whatever the rig has
  int addClip(const std::string& name,const std::string& base);
  // animation authoring from code (animscript.cpp)
  struct PoseFrame{float k[17][3];float p3[17][4];bool has3=false;};   // COCO-17 keypoints in pixels + confidence
  int clipFromPose2D(const std::string& name,const std::vector<PoseFrame>& fr,const std::vector<float>& pxPerM,float fps,float imgW,std::vector<float>* yawDeg=nullptr);   // video pose -> engine clip (videoscene.cpp)
  int clipFromScript(const std::string& src,std::string* err=nullptr); std::string clipToScript(int ci) const;
  int clipProcedural(const std::string& kind,const std::string& name,float dur=1.5f);   // wave nod shake breathe bow shrug point
  int clipMirror(int ci); int clipReverse(int ci); int clipRetime(int ci,float factor); int clipLoopify(int ci); int clipCrop(int ci,float t0,float t1);
  void removeClip(int ci);
  std::string uniqueClipName(const std::string& n) const;
  bool saveClips(const std::string& dir,const std::string& id) const;
  void loadClips(const std::string& dir,const std::string& id);
  void clearClips();
  int retargetFrom(const Model& src,int& mapped,bool lib=false);                          // returns number of clips added
};
struct ModelInst {
  const Model* m=nullptr; std::string cur; int a=-1,prev=-1; float t=0,pt=0,blend=1; bool loop=true,loco=false,prevLoco=false; float phase=0,param=0; std::vector<std::string> fired; std::vector<float> joints; std::vector<Mat4> world;
  bool lookOn=false; float lookYaw=0,lookPitch=0,lcY=0,lcP=0,lastDt=0.016f,clock=0; bool needStep=false; std::map<int,std::array<float,6>> sp;
  void post(std::vector<TRS>& p); bool fxOff=false; int smState=-1; std::string trigger; void smTick(float speed);
  void play(const std::string& name,float fade=0.2f);
  // ---- motion extras: blend trees, additive layers, root motion, ragdoll
  int treeI=-1; float treePh=0,snapK=1; std::vector<TRS> snap,lastPose; std::vector<AddLayer> layers; bool rootMotion=false; Vec3 rmAcc; std::shared_ptr<RagState> rag;
  std::vector<int> twIdx; std::vector<float> twF; bool twInit=false; float dbgWristTwist=0; std::shared_ptr<struct SoftState> soft; bool softUpdate(float dt,float fitScale); std::shared_ptr<FaceState> face; void setEmotion(const std::string& name,float k=1.f); bool faceUpdate(float dt); void lipSync(std::shared_ptr<std::vector<float>> pcm,int rate);
  int lipSyncCues(const std::string& rhubarbJson,bool fromFile=false); /* Rhubarb mouthCues JSON (A-H,X); returns cue count */
  void faceDrive(const std::vector<std::pair<std::string,float>>* w);   // per-frame ARKit weights from video (nullptr = off)
  void lipSyncStop(); bool lipSyncing() const; bool hasFaceRig() const;
  void playTree(const std::string& name); void playAny(const std::string& name);                       // playAny: blend tree if one has that name, else a clip
  void addLayer(const std::string& clip,float weight=1.f,const std::string& maskRole="",float fadeIn=0.10f,float fadeOut=0.25f,bool loop=false);
  void clearLayers(); Vec3 takeRootMotion();                                                              // metres in model-forward space, since last call
  void ragdollStart(Vec3 impulse=Vec3{0,0,0},const std::string& hitRole="hips"); void hitReact(Vec3 impulse,const std::string& role="spine2",float strength=0.30f,float recover=0.9f); void activeRagdoll(bool on,float stiffness=0.5f); void ragdollStop(); bool ragdollOn() const;
  void updateCore(float dt,float speed); void postBase(std::vector<TRS>& p);
  void update(float dt,float speed=1.f);
  std::shared_ptr<struct HairPhys> hairP; float hSway[3]={0,0,0}; float hCol[6][4]={{0,0,0,0},{0,0,0,0},{0,0,0,0},{0,0,0,0},{0,0,0,0},{0,0,0,0}}; float hClock=0; void hairStep(const Mat4& w,float dt,Vec3 wind={0,0,0});
  std::shared_ptr<struct JacketSim> jk; bool jacketStep(Renderer& r,const Mat4& w,float dt);   // real PBD cloth for the jacket layer
  std::shared_ptr<struct ClothPhys> clothP; float cS[3][3]={{0,0,0},{0,0,0},{0,0,0}}; float cT=0; void clothStep(const Mat4& w,float dt,Vec3 wind={0,0,0});   // secondary motion for shirts and trousers (GPU displacement driven by hip/knee motion)
  // ---- Motion Matching: mmBuild(prefix) indexes the clips, then call mmUpdate every frame with the desired velocity (character space, m/s) and apply mmTake() to the entity
  std::shared_ptr<struct MMState> mm; bool mmBuild(const std::string& clipPrefix="",float stepSec=0.067f); void mmUpdate(float dt,float desiredX,float desiredZ,float speedScale=1.f); Vec3 mmTake(float& yawDelta); void mmPose(std::vector<TRS>& p); bool mmOn() const;
  void evaluate();
  // ---- IK: feet follow the ground (model-space height query), arm reach, object grip with finger shaping
  std::shared_ptr<struct IKState> ik; void ikApply(std::vector<TRS>& p);
  void ikFeet(std::function<bool(float,float,float&,Vec3&)> ground,float w=1.f);
  void ikHand(int side,Vec3 target,float w=1.f); void ikGrab(int side,Vec3 center,float radius,float w=1.f); void ikRelease(int side); void ikLook(Vec3 target,float w=1.f); void ikHandPose(int side,float curl);
};
void quatToEuler(const float* q,Vec3& deg);
void ik2(const Model& m,std::vector<TRS>& p,int end,Vec3 target);   // 2-bone IK: moves `end` to target by rotating its parent and grandparent
std::string clipFilePath(const std::string& dir,const std::string& id,const std::string& name);
struct HumanSlider { const char* name; const char* pat; const char* neg; const char* pos; bool sym; };
extern const HumanSlider kHumanSliders[24];
bool humanAvailable();
struct CharDef { std::string name="Character"; bool human=true; float ex[6]={0,0,0,0,0,0}; float hv[40]={0.85f,0.12f,0.5f,0.5f,0.5f,0,0,1,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f,0.5f};   // hv[0..7]=gender,age,muscle,weight,-,african,asian,caucasian; hv[8+k]=detail sliders float ex[6]={0,0,0,0,0,0};   // expression sliders (not saved): smile, mouth, blink, brows up, angry, sad
  // Hair brush ("Painted" style): sparse density grid in model space (cell 4 mm). 0 = no hair, 1 = full density.
  unsigned char hairMode[10]={0,0,0,0,0,0,0,0,0,0}; float hairMix[10]={0.3f,0.3f,0.3f,0.3f,0.3f,0.3f,0.3f,0.3f,0.3f,0.3f};   // gradient mode: 0 streaks,1 ombre (tip),2 roots; amount
  unsigned hairCol[10]={0,0,0,0,0,0,0,0,0,0},hairCol2[10]={0,0,0,0,0,0,0,0,0,0};   // main + highlight colour per brush type;   // per brush type colour, 0 = character hair colour
  std::map<long long,float> hmap;   // value = 2*brushType + density(0..1)
  static long long hkey(int ix,int iy,int iz){return ((long long)(ix+512)<<20)|((long long)(iy+256)<<10)|(long long)(iz+512);}
  static void hdec(float v,int& t,float& d){t=(int)std::floor(v*0.5f);d=v-2.f*t;}
  float hairDensAt(float x,float y,float z,int* type=nullptr) const{ if(hmap.empty())return 0.f; int ix=(int)std::floor(x/0.004f),iy=(int)std::floor(y/0.004f),iz=(int)std::floor(z/0.004f); float best=0.f;int bt=0;
    for(int a=-1;a<=1;a++)for(int b=-1;b<=1;b++)for(int c=-1;c<=1;c++){auto it=hmap.find(hkey(ix+a,iy+b,iz+c));if(it!=hmap.end()){int t;float d;hdec(it->second,t,d);float w=d*((a==0&&b==0&&c==0)?1.f:((a*a+b*b+c*c)==1?0.85f:0.65f));if(w>best){best=w;bt=t;}}} if(type)*type=bt; return best;}
  void hairDab(float x,float y,float z,float amt,int type=0){ int ix=(int)std::floor(x/0.004f),iy=(int)std::floor(y/0.004f),iz=(int)std::floor(z/0.004f); long long k=hkey(ix,iy,iz);auto it=hmap.find(k);int t=type;float d=0.f;if(it!=hmap.end()){int t0;hdec(it->second,t0,d);t=amt>0?type:t0;}
    d=std::max(0.f,std::min(1.f,d+amt)); if(d<=0.001f){if(it!=hmap.end())hmap.erase(k);}else hmap[k]=2.f*t+d; }
  // grooming: flow map (comb), parting, ponytail/braid tie point
  std::map<long long,unsigned> fmap; float partX=-9.f; bool hasTie=false; float tie[3]={0,0,0};
  bool flowAt(float x,float y,float z,float* o) const{ if(fmap.empty())return false; int ix=(int)std::floor(x/0.004f),iy=(int)std::floor(y/0.004f),iz=(int)std::floor(z/0.004f); float sx=0,sy=0,sz=0,sw=0;
    for(int a=-1;a<=1;a++)for(int b=-1;b<=1;b++)for(int c=-1;c<=1;c++){auto it=fmap.find(hkey(ix+a,iy+b,iz+c));if(it!=fmap.end()){unsigned u=it->second;float w=(a==0&&b==0&&c==0)?1.f:0.6f;sx+=((int)(u&255)-127.f)/127.f*w;sy+=((int)((u>>8)&255)-127.f)/127.f*w;sz+=((int)((u>>16)&255)-127.f)/127.f*w;sw+=w;}}
    if(sw<=0.f)return false; float l=std::sqrt(sx*sx+sy*sy+sz*sz); if(l<1e-4f)return false; o[0]=sx/l;o[1]=sy/l;o[2]=sz/l; return true;}
  void flowDab(float x,float y,float z,const float* d,float amt){ long long k=hkey((int)std::floor(x/0.004f),(int)std::floor(y/0.004f),(int)std::floor(z/0.004f)); float cx=0,cy=0,cz=0; auto it=fmap.find(k); if(it!=fmap.end()){unsigned u=it->second;cx=((int)(u&255)-127.f)/127.f;cy=((int)((u>>8)&255)-127.f)/127.f;cz=((int)((u>>16)&255)-127.f)/127.f;}
    cx+=(d[0]-cx)*amt;cy+=(d[1]-cy)*amt;cz+=(d[2]-cz)*amt; auto q=[](float v){int i=(int)std::lround(v*127.f+127.f);return (unsigned)std::max(0,std::min(254,i));}; fmap[k]=q(cx)|(q(cy)<<8)|(q(cz)<<16);}
  bool hiRig=false; unsigned irisCol=0x4a2f1c; float xs[48]; float skinP[8]={0.f,0.f,1.f,0.5f,0.f,0.f,0.5f,0.f}; int layers=0; /* bit0 jacket, bit1 hat; skinP[4..6]=acne,moles,pores */ CharDef(){for(float& v:xs)v=0.5f;}  /*xs=face-detail sliders; skinP=freckles,wrinkles,stubble,oil*/ std::vector<std::pair<std::string,float>> xt; float hairLen=1.f,hairDens=1.f,hairCurl=0.f,hairClump=0.3f,hairFrizz=1.f,browK=1.f; int beard=0;   // Hair Studio (not saved)
  float height=1.8f,build=0.5f,muscle=0.4f,head=0.5f,shoulder=0.5f; int hair=1,outfit=0; unsigned col[7]={0xd9a07a,0x3a2418,0x3b6fb6,0x2d3340,0x1c1c1c,0x2b3a4a,0x1c1c1c};   // colors: skin, hair, shirt, pants, shoes
  bool save(const std::string& path) const; bool load(const std::string& path); bool saveJson(const std::string& path) const; bool loadJson(const std::string& path); };
struct FaceSl{const char* name;const char* incr;const char* decr;};   // '%' in a target name = l/r side
extern const FaceSl kFaceSl[]; extern const int kFaceSlN;
extern std::string g_skinTexDir;
bool buildCharacter(Renderer& r,const CharDef& cd,Model& out);
bool charFromSpec(Renderer& r,const std::string& specText,CharDef& cd,std::string& report);   // measurement sheet -> fitted CharDef (charspec.cpp)
bool buildHuman(Renderer& r,const CharDef& cd,Model& out);
bool buildCar(Renderer& r,const std::string& spec,Model& out);
bool buildHorse(Renderer& r,const std::string& spec,Model& out);
bool buildProp(Renderer& r,const std::string& kind,Model& out);   // gen:prop:<desk|books|bag|pens|tshirt|clothes|study>
struct RigPrim { std::vector<SkinVertex> v; std::vector<uint32_t> idx; int mat=0; };
bool rigStatic(Renderer& r,std::vector<RigPrim>& ps,Model& out,float targetHeight);   // humanoid auto-rig of unskinned geometry (raw model space, +Y up, facing +Z)
bool exportGlb(const Model& m,const std::string& path,std::string& err);
bool loadModel(Renderer& r,const std::string& path,float targetHeight,Model& out);
}
