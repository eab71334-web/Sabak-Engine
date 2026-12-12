// Sabak Core - in-app scene editor: hierarchy, inspector, gizmo, add\/delete\/duplicate, save, and a Play mode that runs C++ scripts.
#include <chrono>
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include "app.h"
#include "theme.h"
#include "icons.h"
namespace sk {
static const Col WHITE=Col::hex(0xffffff);
using namespace sk::th;
static const unsigned AXC[3]={0xe5534b,0x5fb35f,0x4b92e6};
static const unsigned SWATCH[8]={0xcfc6b4,0x7a2f2f,0xd0a07c,0x3f6b3a,0x5fb8cc,0x4b6fa8,0xc9a23a,0x8c7fb0};
static void squishE(float p,float&x,float&y,float&w,float&h){float k=1-0.05f*p;x+=w*(1-k)/2;y+=h*(1-k)/2;w*=k;h*=k;}

int App::meshFor(int prim){int& m=meshIds_[prim];if(m>=0)return m;Vec3 w{1,1,1};MeshData d;
  switch(prim){case P_BOX:d=makeBox(1,1,1,w);break;case P_SPHERE:d=makeSphere(0.5f,20,14,w);break;case P_CYL:d=makeCylinder(0.5f,0.5f,1,20,w);break;case P_CONE:d=makeCone(0.5f,1,16,w);break;
    case P_PLANE:d=makeBox(1,0.02f,1,w);break;case P_PYRAMID:d=makeCylinder(0.7071f,0.01f,1,4,w);break;
    case P_TERRAIN:d=makeTerrain(260,200,[&](float x,float z){return scene_.height(x,z);},[&](float x,float y,float z){
      float n=scene_.noise(x*0.07f+11,z*0.07f+5),n2=scene_.noise(x*0.31f,z*0.31f);float slope=std::fabs(scene_.height(x+1.6f,z)-y)+std::fabs(scene_.height(x,z+1.6f)-y);
      Vec3 grassA{0.24f,0.40f,0.16f},grassB{0.36f,0.52f,0.20f},dirt{0.52f,0.45f,0.33f},sand{0.64f,0.59f,0.46f},rock{0.46f,0.45f,0.43f};
      Vec3 g=grassA*(1-n)+grassB*n;g=g*(0.9f+0.2f*n2);float d=std::sqrt(x*x+z*z);float flat=clampf(1-(d-14)/16,0,1);g=g*(1-flat*0.35f)+dirt*(flat*0.35f);
      if(y<-3.0f)g=sand;float rk=clampf((slope-1.5f)/2.0f,0,1);if(y>9)rk=std::max(rk,clampf((y-9)/3,0,1));return g*(1-rk)+rock*rk;});break;
    default:d=makeBox(0.01f,0.01f,0.01f,w);}
  m=r_->upload(d);return m;}

Model* App::modelFor(const std::string& name){auto it=models_.find(name);if(it!=models_.end())return it->second.get();
  float h=name=="horse"?2.1f:1.8f;std::string path=name.rfind("models/",0)==0&&cur_>=0&&cur_<(int)projects_.size()?projects_[cur_].dir+"/"+name:g_assetDir+"/"+name+".glb";auto m=std::make_unique<Model>();bool okLoad;if(name=="gen:teacher"){okLoad=buildCharacter(*r_,teacherDef(),*m);}else if(name=="gen:hero"){CharDef cd=teacherDef();cd.name="Hero";cd.height=1.84f;cd.hv[1]=0.22f;cd.hv[2]=0.78f;cd.hv[3]=0.45f;cd.hiRig=true;cd.col[0]=0xd7a88f;cd.col[1]=0x5a4632;cd.col[2]=0x3a3d44;cd.irisCol=0x6c7a6a;cd.hair=5;cd.hairLen=1.f;cd.hairDens=1.f;cd.browK=0.8f;if(const char* cf=std::getenv("SABAK_CHARFILE"))cd.load(cf);if(const char* ly=std::getenv("SABAK_LAYERS"))cd.layers=std::atoi(ly);if(const char* bl=std::getenv("SABAK_BLEM")){float a=0,mo=0,p=0;std::sscanf(bl,"%f,%f,%f",&a,&mo,&p);cd.skinP[4]=a;cd.skinP[5]=mo;cd.skinP[6]=p;}if(std::getenv("SABAK_DBGPAINT")){cd.hair=6;cd.hairLen=1.5f;cd.hairCol[3]=0xf2f2f2;cd.hairCol2[3]=0x6a6a72;cd.hairMode[3]=1;cd.hairMix[3]=0.55f;cd.hairCol[3]=0xffffff;cd.hairCol[4]=0x2a1a10;cd.hairCol2[4]=0xd8a050;cd.hairMode[4]=0;cd.hairMix[4]=0.35f;cd.hairCol[1]=0x1c1410;for(float x=-0.10f;x<0.10f;x+=0.004f)for(float y=1.56f;y<1.90f;y+=0.004f)for(float z=-0.12f;z<0.17f;z+=0.004f){float v=y>1.675f?(x>0.0f?0.5f:1.f):0.f;if(x>0.03f&&y<1.60f)v=0;if(v>0)cd.hairDab(x,y,z,v>0.9f?1.f:v,x<-0.04f?3:x<0.f?1:x<0.04f?4:5);}}cd.hv[1]=0.30f;cd.hv[2]=0.62f;cd.hv[3]=0.34f;
    {float f[24]={0.40f,0.56f,0.60f,0.55f,0.62f,0.52f,0.50f,0.38f,0.60f,0.62f,0.56f,0.50f,0.50f,0.36f,0.55f,0.56f,0.38f,0.70f,0.28f,0.56f,0.62f,0.62f,0.68f,0.28f};for(int k=0;k<24;k++)cd.hv[8+k]=f[k];}
    cd.xt={{"head/head-rectangular",0.45f},{"head/head-fat-decr",0.5f},{"forehead/forehead-nubian-incr",0.7f},{"nose/nose-hump-incr",0.35f},{"nose/nose-greek-incr",0.3f},{"nose/nose-point-down",0.0f},{"chin/chin-bones-incr",0.55f},{"chin/chin-cleft-incr",0.25f},
      {"eyes/%-eye-push1-in",0.5f},{"eyes/%-eye-bag-incr",0.3f},{"ears/%-ear-wing-decr",0.5f},{"ears/%-ear-scale-decr",0.25f},{"neck/neck-double-decr",0.6f},{"mouth/mouth-lowerlip-volume-incr",0.2f}};okLoad=buildCharacter(*r_,cd,*m);}else if(name.rfind("gen:student",0)==0){int si=name.size()>12?atoi(name.c_str()+12):0;CharDef cd=studentDef(si);okLoad=buildCharacter(*r_,cd,*m);}else if(name.rfind("gen:car",0)==0){okLoad=buildCar(*r_,name.size()>8?name.substr(8):"",*m);}else if(name.rfind("gen:prop",0)==0){okLoad=buildProp(*r_,name.size()>9?name.substr(9):"study",*m);}else if(name.rfind("gen:horse",0)==0){okLoad=buildHorse(*r_,name.size()>10?name.substr(10):"",*m);}else if(name.rfind("sculpt:",0)==0){okLoad=scModel(*m);}else if(name.rfind("pmodel:",0)==0){if(const char* pp=getenv("SABAK_PROP"))okLoad=buildProp(*r_,pp,*m);else okLoad=pmModel(*m);}else if(name.rfind("pmcut:",0)==0){if(getenv("SABAK_PROP")){m->name="none";m->nodeName={"root"};m->parent={-1};m->rest.assign(1,TRS());m->joints={0};m->ibm={Mat4::identity()};okLoad=true;}else okLoad=pmCutModel(*m);}else if(name.rfind("pmref:",0)==0){okLoad=pmRefModel(name.substr(6),*m);}else if(name.rfind("char:",0)==0){CharDef cd;cd.name=name.substr(5);if(cur_>=0&&cur_<(int)projects_.size())cd.load(projects_[cur_].dir+"/characters/"+cd.name+".char");okLoad=buildCharacter(*r_,cd,*m);}else okLoad=loadModel(*r_,path,h,*m);if(!okLoad)m.reset();else{if(m->autoRig&&name!="hero"){Model* hero=modelFor("hero");int mp=0;if(hero)m->retargetFrom(*hero,mp,true);}if(cur_>=0&&cur_<(int)projects_.size()){m->loadClips(projects_[cur_].dir+"/anims",name);m->loadSM(projects_[cur_].dir+"/anims",name);}m->makeMotionLibrary();}Model* p=m.get();models_[name]=std::move(m);return p;}

void App::emitModel(std::vector<SkinDraw>& skin,Model* m,ModelInst& mi,const Mat4& w,Vec3 tint,float hairFrac,bool noShadow,int lod){
  static int hideP=std::getenv("SABAK_HIDE")?std::atoi(std::getenv("SABAK_HIDE")):-1;
  for(auto& mp:m->prims){if(hideP>=0&&(int)(&mp-&m->prims[0])==hideP)continue;SkinDraw sd;sd.mesh=mp.mesh;sd.model=w;const ModelMat& mm=m->mats[std::min<size_t>(mp.mat,m->mats.size()-1)];
    if(lod>0){if(mm.kind==1||mm.kind==2)sd.mesh=m->lodMeshOf(*r_,mp,lod);else if(lod>=2&&(mm.kind==9||mm.kind==3||mm.kind==4||mm.kind==5||mm.kind==15))continue;else if(lod>=3&&mm.kind>=16)continue;}
    sd.tex=mm.tex;for(int k=0;k<4;k++)sd.col[k]=mm.col[k];sd.mask=mm.mask;sd.kind=mm.kind;sd.sway[0]=m->sway[0];sd.sway[1]=m->sway[1];sd.sway[2]=m->sway[2];for(int k=0;k<4;k++){sd.skp[k]=m->skinP[k];sd.skp2[k]=m->skinP2[k];}if(mm.kind>=16){for(int k=0;k<4;k++)sd.skp[k]=mm.c2[k];for(int q=0;q<3;q++)sd.sway[q]=mi.hSway[q]+m->sway[q];for(int q=0;q<6;q++)for(int k=0;k<4;k++)sd.hc[q][k]=mi.hCol[q][k];sd.hairT=mi.hClock;}if(mm.kind==2&&mm.c2[3]>0){for(int k=0;k<4;k++)sd.cl[k]=mm.c2[k];for(int q=0;q<3;q++){sd.cs[q][0]=mi.cS[q][0];sd.cs[q][1]=mi.cS[q][1];sd.cs[q][2]=mi.cS[q][2];}sd.cs[0][3]=mi.cT;}
        sd.tint=tint;sd.noShadow=noShadow;
    if(mm.kind==1&&m->faceLandmarks()&&m->morphW.size()==m->morphNames.size()){auto mw=[&](const char* nm){int q=m->morphIndex(nm);return q>=0?m->morphW[q]:0.f;};
      float fo=std::max(mw("browInnerUp"),0.7f*std::max(mw("browOuterUpL"),mw("browOuterUpR"))),gl=std::max(mw("browDownL"),mw("browDownR")),cr=std::max(std::max(mw("eyeSquintL"),mw("eyeSquintR")),std::max(mw("cheekSquintL"),mw("cheekSquintR")))*0.9f,na=std::max(mw("mouthSmileL"),mw("mouthSmileR"))*0.85f,sn=std::max(mw("noseSneerL"),mw("noseSneerR"));
      cr=std::max(cr,na*0.6f);na=std::max(na,sn*0.5f);if(std::getenv("SABAK_WRTEST")){fo=gl=cr=na=sn=1.f;}float tot=fo+gl+cr+na+sn;
      if(tot>0.03f&&m->flHead>=0&&m->flHead<(int)mi.world.size()){Mat4 M2=w*mi.world[m->flHead]*m->flInvRest;Mat4 inv;
        {const float* a=M2.m;float A[3][3]={{a[0],a[4],a[8]},{a[1],a[5],a[9]},{a[2],a[6],a[10]}};float det=A[0][0]*(A[1][1]*A[2][2]-A[1][2]*A[2][1])-A[0][1]*(A[1][0]*A[2][2]-A[1][2]*A[2][0])+A[0][2]*(A[1][0]*A[2][1]-A[1][1]*A[2][0]);
         if(std::fabs(det)>1e-12f){float id=1.f/det;float R[3][3];R[0][0]=(A[1][1]*A[2][2]-A[1][2]*A[2][1])*id;R[0][1]=(A[0][2]*A[2][1]-A[0][1]*A[2][2])*id;R[0][2]=(A[0][1]*A[1][2]-A[0][2]*A[1][1])*id;R[1][0]=(A[1][2]*A[2][0]-A[1][0]*A[2][2])*id;R[1][1]=(A[0][0]*A[2][2]-A[0][2]*A[2][0])*id;R[1][2]=(A[0][2]*A[1][0]-A[0][0]*A[1][2])*id;R[2][0]=(A[1][0]*A[2][1]-A[1][1]*A[2][0])*id;R[2][1]=(A[0][1]*A[2][0]-A[0][0]*A[2][1])*id;R[2][2]=(A[0][0]*A[1][1]-A[0][1]*A[1][0])*id;
           float t[3]={a[12],a[13],a[14]};for(int i=0;i<16;i++)inv.m[i]=(i%5==0)?1.f:0.f;for(int r=0;r<3;r++)for(int c=0;c<3;c++)inv.m[c*4+r]=R[r][c];for(int r=0;r<3;r++)inv.m[12+r]=-(R[r][0]*t[0]+R[r][1]*t[1]+R[r][2]*t[2]);
           for(int i=0;i<16;i++)sd.hm[i]=inv.m[i];sd.wr[0]=std::min(1.f,fo);sd.wr[1]=std::min(1.f,cr);sd.wr[2]=std::min(1.f,na);sd.wr[3]=std::min(1.f,gl);sd.wr2[0]=std::min(1.f,sn);sd.wr2[3]=1.f;
           sd.wl0[0]=m->flm[0];sd.wl0[1]=m->flm[1];sd.wl0[2]=m->flm[2];sd.wl0[3]=m->flm[3];sd.wl1[0]=m->flm[4];sd.wl1[1]=m->flm[5];sd.wl1[2]=m->flm[6];sd.wl1[3]=m->flm[7];}}}}
if(mm.kind>=16)sd.frac=hairFrac;sd.joints=mi.joints.data();sd.nj=(int)m->joints.size();skin.push_back(sd);}
}
void App::renderScene(const Scene& sc,Vec3 cam,Vec3 target,float fov){std::vector<DrawItem> items;items.reserve(sc.ents.size());std::vector<SkinDraw> skin;bool studio=false;for(auto& e:sc.ents)if(e.name=="StudioFloor")studio=true;r_->setStudio(studio);
  for(auto& e:sc.ents){if(e.prim==P_MODEL&&e.asset.rfind("crowd:",0)==0){crowdFrame(sc,e,cam,skin);continue;}if(e.prim==P_MODEL){if(((animEd_&&e.id!=sel_)||(crEd_&&e.asset.rfind("char:",0)!=0)||(scEd_&&e.asset.rfind("sculpt:",0)!=0)||(pmEd_&&e.asset.rfind("pmodel:",0)!=0&&e.asset.rfind("pmref:",0)!=0&&e.asset.rfind("pmcut:",0)!=0))&&&sc==&scene_)continue;Model* m=modelFor(e.asset);if(!m)continue;ModelInst& mi=minst_[{&sc,e.id}];if(mi.m!=m){mi=ModelInst();mi.m=m;}
      mi.param=e.animParam;mi.playAny(e.anim.empty()?"idle":e.anim);if(mi.a<0&&mi.treeI<0)mi.play("idle");Mat4 w=sc.world(e.id)*Mat4::scale({m->fit,m->fit,m->fit})*Mat4::translate({0,-m->foot,0});
      if(m->boneRole(0).size()>=0&&e.footIK&&m->roleNodeIdx("footL")>=0&&&sc!=&vcScene_){sc.prepareGround();if(sc.hasTerrain||!sc.steps.empty()){const Scene* sp=&sc;Mat4 W=w;float base=sc.world(e.id).m[13];float fs=m->fit>0?m->fit:1.f;
          mi.ikFeet([sp,W,base,fs](float x,float z,float& y,Vec3& n){const float* q=W.m;float wx=q[0]*x+q[8]*z+q[12],wz=q[2]*x+q[10]*z+q[14];float gy;Vec3 gn;if(!sp->groundAt(wx,wz,base+0.45f,0.45f,gy,gn)){y=0;n=Vec3{0,1,0};return true;}
              y=(gy-base)/fs;float l0=std::sqrt(q[0]*q[0]+q[1]*q[1]+q[2]*q[2]);if(l0<1e-6f)l0=1;n=Vec3{(q[0]*gn.x+q[1]*gn.y+q[2]*gn.z)/l0,(q[4]*gn.x+q[5]*gn.y+q[6]*gn.z)/l0,(q[8]*gn.x+q[9]*gn.y+q[10]*gn.z)/l0};float nl=std::sqrt(n.x*n.x+n.y*n.y+n.z*n.z);if(nl>1e-6f)n=n*(1/nl);return true;});}else mi.ikFeet(nullptr,0);}
      mi.evaluate();mi.hairStep(w,mi.lastDt);mi.clothStep(w,mi.lastDt);if(!std::getenv("SABAK_NOJKT"))mi.jacketStep(*r_,w,mi.lastDt);
      {Vec3 wp=sc.worldPos(e.id);float dd=std::sqrt((wp.x-cam.x)*(wp.x-cam.x)+(wp.y-cam.y)*(wp.y-cam.y)+(wp.z-cam.z)*(wp.z-cam.z));float hf=std::max(0.2f,std::min(1.f,1.f-(dd-5.f)/35.f))*std::max(0.45f,perfQ_);int lodv=0;{float dn=dd/std::max(0.45f,perfQ_);lodv=dn<9.f?0:dn<18.f?1:dn<32.f?2:dn<50.f?3:4;}emitModel(skin,m,mi,w,{e.color.r,e.color.g,e.color.b},hf,false,lodv);}
      continue;}
    if(e.prim==P_EMPTY)continue;DrawItem it;it.mesh=meshFor(e.prim);it.model=sc.world(e.id);it.tint={e.color.r,e.color.g,e.color.b};it.castShadow=e.prim!=P_TERRAIN&&e.prim!=P_PLANE;items.push_back(it);}
  r_->setCamera(cam,target,fov);r_->setSun({0.55f,0.52f,0.42f},{target.x,target.y,target.z},shadowR_);r_->render(items,skin);}

void App::saveScene(bool quiet){if(cur_<0||cur_>=(int)projects_.size())return;bool ok=scene_.save(projects_[cur_].dir+"/scenes/main.scene");for(auto& kv:models_)if(kv.second&&!kv.second->clips.empty()){kv.second->saveClips(projects_[cur_].dir+"/anims",kv.first);kv.second->saveSM(projects_[cur_].dir+"/anims",kv.first);}thumbDirty_=true;if(!quiet)toast(ok?"Scene saved":"Save failed");}
void App::select(int id){sel_=id;}
void App::rebuildRows(){rows_.clear();std::vector<int> roots;for(auto&e:scene_.ents)if(e.parent<0||!scene_.get(e.parent))roots.push_back(e.id);
  std::function<void(int,int)> walk=[&](int id,int d){rows_.push_back({id,d});if(expanded_.count(id))for(int c:scene_.childrenOf(id))walk(c,d+1);};for(int r:roots)walk(r,0);}

void App::startPlay(){if(play_)return;scene_.buildSolids();snap_=scene_;play_=true;addMenu_=false;scripts_.clear();playT_=0;sctx_.time=0;in_=Input();
  for(auto& e:scene_.ents){if(e.script.empty())continue;auto it=scriptRegistry().find(e.script);if(it==scriptRegistry().end())continue;Script* s=it->second();s->self=&e;s->ctx=&sctx_;scripts_[e.id].reset(s);}
  // scripts hold pointers into the entity vector, so start them only after it is final
  for(auto& kv:scripts_){kv.second->self=scene_.get(kv.first);kv.second->onStart();}
  { // level / mission / LAN files live in the project folder: level.sabakmission, level.sabaknet ("host" | "join auto" | "join <ip>")
    hasMission_=false;net_.close();if(cur_>=0&&cur_<(int)projects_.size()){std::string d=projects_[cur_].dir;hasMission_=mission_.load(d+"/level.sabakmission");if(hasMission_)mission_.loadProgress(d+"/progress.sabak");
      Entity* pl=scene_.find("Hero");if(!pl)for(auto& en:scene_.ents)if(en.script=="Behavior"&&!en.blocks.empty()&&en.blocks[0].type==0){pl=&en;break;}
      Entity* sp=scene_.find("spawn:start");if(pl&&sp){pl->pos=sp->pos;pl->rot.y=sp->rot.y;}
      std::ifstream nf(d+"/level.sabaknet");std::string m,arg;if(nf>>m){nf>>arg;if(m=="host"){if(net_.host())toast("LAN: hosting");}else if(m=="join"){std::string ip=arg;if(arg=="auto"||arg.empty()){if(!net_.discover(ip,1.5f))ip="";}if(!ip.empty()&&net_.join(ip))toast("LAN: joined "+ip);else toast("LAN: host not found");}
        if(net_.active()&&pl)net_.own(pl->name);}}}
  pYaw_=0;pPitch_=0.3f;stickId_=lookId_=-1;}
void App::stopPlay(){if(!play_)return;if(hasMission_&&cur_>=0&&cur_<(int)projects_.size())mission_.saveProgress(projects_[cur_].dir+"/progress.sabak");net_.close();scripts_.clear();scene_=snap_;play_=false;in_=Input();rebuildRows();}

void App::editorUpdate(float dt){animUpdate(dt);crUpdate(dt);cbT_+=((cbOpen_?1.0f:0.0f)-cbT_)*std::min(1.0f,dt*12);
  if(play_){playT_+=dt;sctx_.time=playT_;float kx=(keyDown_[3]?1:0)-(keyDown_[1]?1:0),ky=(keyDown_[2]?1:0)-(keyDown_[0]?1:0);
    in_.moveX=std::max(-1.f,std::min(1.f,stickX_+kx));in_.moveY=std::max(-1.f,std::min(1.f,stickY_+ky));in_.camYaw=pYaw_;
    for(auto& kv:scripts_){kv.second->self=scene_.get(kv.first);if(kv.second->self)kv.second->onUpdate(dt);}
    if(net_.active())net_.update(scene_,dt);
    if(hasMission_){const Entity* pl=nullptr;for(auto&kv:scripts_){const Entity* en=scene_.get(kv.first);if(en&&(en->script=="PlayerController"||(en->script=="Behavior"&&!en->blocks.empty()&&en->blocks[0].type==0))){pl=en;break;}}if(!pl)pl=scene_.find("Hero");
      if(pl){Entity copy=*pl;mission_.update(scene_,copy,dt);}}}
  // hold-to-repeat on inspector steppers
  if((heldId_>=300&&heldId_<318)||(heldId_>=320&&heldId_<330)){repeatT_+=dt;if(repeatT_>0.45f){repeatT_-=0.07f;editorTap(heldId_);}}else repeatT_=0;}

bool App::nearPanel(float x,float y) const{float W=W_/ui.s();if(bhOpen_&&x>=196&&x<=W-246&&y>=44&&y<=330)return true;if(pmEd_)return y<42||x<212||y>H_/ui.s()-24||(x>W-58&&y>44&&y<320);if(scEd_)return y<42||x<212||y>H_/ui.s()-24||((sc_.tool==9||sc_.tool==10)&&x>W_/ui.s()-132&&y<270);if(crEd_)return y<42||x<246||x>W-172||y>H_/ui.s()-24;if(animEd_){if(aeCam_)return y<36||y>H_/ui.s()-36;return y<42||x>W-240||(x<244&&y<218)||y>H_/ui.s()-182||(aeTab_>0&&x>250&&x<W-244&&y<212);}float ph=24+108*cbT_;return y<42||x<190||y>H_/ui.s()-24||(sel_>=0&&x>W-210)||y>=H_/ui.s()-22-ph;}

void App::gizmoUpdate(){gOk_=false;const Entity* e=scene_.get(sel_);if(!e||e->prim==P_TERRAIN||play_||animEd_)return;Vec3 o=scene_.worldPos(sel_);Vec3 c=r_->cameraPos();gL_=len(o-c)*0.14f;
  float sx,sy;if(!r_->project(o,sx,sy))return;gO_[0]=sx;gO_[1]=sy;Vec3 ax[3]={{1,0,0},{0,1,0},{0,0,1}};
  for(int a=0;a<3;a++){float tx,ty;if(!r_->project(o+ax[a]*gL_,tx,ty))return;gT_[a][0]=tx;gT_[a][1]=ty;}gOk_=true;}

bool App::pickAt(float px,float py){Vec3 o,d;r_->ray(px,py,o,d);int best=-1;float bt=1e9f;
  for(auto& e:scene_.ents){if(e.prim==P_TERRAIN)continue;Mat4 m=scene_.world(e.id);Vec3 c{m.m[12],m.m[13],m.m[14]};float sx=len({m.m[0],m.m[1],m.m[2]}),sy=len({m.m[4],m.m[5],m.m[6]}),sz=len({m.m[8],m.m[9],m.m[10]});
    float rad;if(e.prim==P_EMPTY){c=c+Vec3{0,1,0}*sy;rad=1.3f*std::max(sx,std::max(sy,sz));}
    else if(e.prim==P_MODEL){Model* mm=modelFor(e.asset);float h=mm?mm->height:1.8f,r=mm?mm->radius:1;c=c+Vec3{m.m[4],m.m[5],m.m[6]}*(h*0.5f);rad=std::max(h*0.55f,r*0.7f)*std::max(sx,std::max(sy,sz));}
    else{if(e.prim==P_CYL||e.prim==P_CONE||e.prim==P_PYRAMID)c=c+Vec3{m.m[4],m.m[5],m.m[6]}*0.5f;rad=0.5f*std::max(sx,std::max(sy,sz))*1.05f;}
    Vec3 oc=c-o;float tca=dot(oc,d);if(tca<0)continue;float d2=dot(oc,oc)-tca*tca;if(d2>rad*rad)continue;float t=tca-std::sqrt(rad*rad-d2);if(e.prim==P_EMPTY)t+=2.0f;   // prefer real meshes over group handles
    if(t<bt){bt=t;best=e.id;}}
  if(best<0)return false;
  // select the group root (the top-most Empty ancestor), so a whole tree or house moves together
  int sel=best;const Entity* e=scene_.get(sel);while(e&&e->parent>=0){const Entity* p=scene_.get(e->parent);if(!p||p->prim!=P_EMPTY)break;sel=p->id;e=p;}
  select(sel);return true;}

void App::editorPointer(int type,int id,float px,float py){float s=ui.s();float x=px/s,y=py/s;
  auto slot=[&](int pid,bool create)->int{for(int i=0;i<8;i++)if(ptId_[i]==pid)return i;if(create)for(int i=0;i<8;i++)if(ptId_[i]<0){ptId_[i]=pid;return i;}return -1;};
  if(play_){
    if(type==0){float W=W_/s;if(x<W*0.5f&&stickId_<0){stickId_=id;sx0_=px;sy0_=py;}else if(lookId_<0){lookId_=id;lx_=px;ly_=py;}}
    else if(type==1){if(id==stickId_){float dx=(px-sx0_)/(48*s),dy=(py-sy0_)/(48*s);float l=std::sqrt(dx*dx+dy*dy);if(l>1){dx/=l;dy/=l;}stickX_=dx;stickY_=dy;}
      else if(id==lookId_){pYaw_-=(px-lx_)*0.006f/s;pPitch_=clampf(pPitch_+(py-ly_)*0.005f/s,-0.2f,1.2f);lx_=px;ly_=py;}}
    else{if(id==stickId_){stickId_=-1;stickX_=stickY_=0;}if(id==lookId_)lookId_=-1;}
    return;}
  if(crEd_&&crPointer(type,id,px,py))return;
  if(scEd_&&scPointer(type,id,px,py))return;
  if(pmEd_&&pmPointer(type,id,px,py))return;
  if(animEd_&&aePointer(type,id,px,py))return;
  if(type==0){
    if(addMenu_){addMenu_=false;}
    int sl=slot(id,true);if(sl>=0){ptX_[sl]=px;ptY_[sl]=py;}
    // gizmo handle?
    if(gOk_&&sel_>=0){for(int a=0;a<3;a++){float dx=px-gT_[a][0],dy=py-gT_[a][1];if(dx*dx+dy*dy<26*26*s*s){dragAxis_=a;dragId_=id;lastX_=px;lastY_=py;return;}}}
    if(!animEd_&&!crEd_&&!scEd_&&!pmEd_&&x>=6&&x<=184&&y>=46&&y<=H_/s-26){hierId_=id;lastY_=py;moved_=false;downX_=px;downY_=py;return;}
    if(nearPanel(x,y))return;
    // viewport: orbit / pinch / tap-to-pick
    if(orbitId_<0){orbitId_=id;lastX_=px;lastY_=py;downX_=px;downY_=py;moved_=false;}
    else if(pinchA_<0){pinchA_=orbitId_;pinchB_=id;int a=slot(pinchA_,false),b=slot(pinchB_,false);if(a>=0&&b>=0)pinchD_=std::hypot(ptX_[a]-ptX_[b],ptY_[a]-ptY_[b]);moved_=true;}
  }else if(type==1){
    int sl=slot(id,false);if(sl>=0){ptX_[sl]=px;ptY_[sl]=py;}
    if(id==dragId_&&dragAxis_>=0){Entity* e=scene_.get(sel_);if(e){float dx=px-lastX_,dy=py-lastY_;int a=dragAxis_;float vx=gT_[a][0]-gO_[0],vy=gT_[a][1]-gO_[1];float vl=std::sqrt(vx*vx+vy*vy);
        if(vl>4){float proj=(dx*vx+dy*vy)/vl;float amt=proj/vl*gL_;float* P=a==0?&e->pos.x:a==1?&e->pos.y:&e->pos.z;float* R=a==0?&e->rot.x:a==1?&e->rot.y:&e->rot.z;float* S=a==0?&e->scale.x:a==1?&e->scale.y:&e->scale.z;
          if(mode_==0)*P+=amt;else if(mode_==1)*R+=proj*0.6f;else *S=std::max(0.05f,*S+amt*0.5f);}}
      lastX_=px;lastY_=py;return;}
    if(id==hierId_){float d=py-lastY_;if(std::fabs(py-downY_)>8*s)moved_=true;if(moved_){hierScroll_=std::max(0.0f,hierScroll_-d/(22*s));}lastY_=py;return;}
    if(pinchA_>=0&&(id==pinchA_||id==pinchB_)){int a=slot(pinchA_,false),b=slot(pinchB_,false);if(a>=0&&b>=0){float nd=std::hypot(ptX_[a]-ptX_[b],ptY_[a]-ptY_[b]);if(pinchD_>1&&nd>1)ecDist_=clampf(ecDist_*pinchD_/nd,4,120);pinchD_=nd;}return;}
    if(id==orbitId_&&pinchA_<0){float dx=px-lastX_,dy=py-lastY_;if(std::hypot(px-downX_,py-downY_)>8*s)moved_=true;if(moved_){ecYaw_-=dx*0.008f/s;ecPitch_=clampf(ecPitch_+dy*0.006f/s,0.05f,1.5f);}lastX_=px;lastY_=py;}
  }else{
    int sl=slot(id,false);if(sl>=0)ptId_[sl]=-1;
    if(id==dragId_){dragId_=-1;dragAxis_=-1;return;}
    if(id==hierId_){hierId_=-1;if(!moved_){rebuildRows();int row=(int)((y-(46+30))/22+hierScroll_);float rx=x-6;if(row>=0&&row<(int)rows_.size()){int eid=rows_[row].first;int d=rows_[row].second;
          if(rx<18+d*12+12&&!scene_.childrenOf(eid).empty()&&rx>d*12){if(expanded_.count(eid))expanded_.erase(eid);else expanded_.insert(eid);rebuildRows();}
          else{select(eid);if(const Entity* e=scene_.get(eid))if(e->prim!=P_TERRAIN)ecTarget_=scene_.worldPos(eid);}}}return;}
    if(pinchA_>=0&&(id==pinchA_||id==pinchB_)){pinchA_=pinchB_=-1;orbitId_=-1;return;}
    if(id==orbitId_){orbitId_=-1;if(!moved_){if(!pickAt(px,py))select(-1);}}
  }
}

void App::editorTap(int id){
  Entity* e=scene_.get(sel_);
  if(id>=110&&id<=112)mode_=id-110;
  else if(id==113)addMenu_=!addMenu_;
  else if(id==119)openAnimator();
  else if((id>=120&&id<150)||(id>=320&&id<330)||(id>=600&&id<660)||(id>=200&&id<300))animTap(id);
  else if(id>=700&&id<800)crTap(id);
  else if(id>=900&&id<940)scTap(id);
  else if(id>=940&&id<990)pmTap(id);
  else if(id>=800&&id<900)bhTap(id);
  else if(id==114){if(e&&e->prim!=P_TERRAIN){scene_.remove(sel_);sel_=-1;rebuildRows();toast("Deleted");}}
  else if(id==115){if(e&&e->prim!=P_TERRAIN){int n=scene_.duplicate(sel_);select(n);rebuildRows();toast("Duplicated");}}
  else if(id==116)saveScene();
  else if(id==117)startPlay();
  else if(id==118)stopPlay();
  else if(id>=150&&id<158){if(e)e->color=Col::hex(SWATCH[id-150]);}
  else if(id==161||id==162){if(e&&e->prim==P_MODEL){Model* m=modelFor(e->asset);if(m&&!m->anims.empty()){std::vector<std::string> nm;for(auto& a:m->anims)nm.push_back(a.name);if(!m->smStates.empty())nm.push_back("StateMachine");int n=(int)nm.size(),i=0;for(int k=0;k<n;k++)if(nm[k]==e->anim)i=k;i=(i+(id==162?1:n-1))%n;e->anim=nm[i];}}}
  else if(id==160){if(e){std::vector<std::string> names{""};for(auto&kv:scriptRegistry())names.push_back(kv.first);size_t i=0;for(;i<names.size();i++)if(names[i]==e->script)break;e->script=names[(i+1)%names.size()];}}
  else if(id>=300&&id<318){if(e){int k=id-300,idx=k/2,sign=(k%2)?1:-1,grp=idx/3,ax=idx%3;Vec3* v=grp==0?&e->pos:grp==1?&e->rot:&e->scale;float st=grp==0?0.5f:grp==1?5.0f:0.1f;
      float* f=ax==0?&v->x:ax==1?&v->y:&v->z;*f+=sign*st;if(grp==2&&*f<0.05f)*f=0.05f;}}
  else if(id>=400&&id<408){int prim=id-400;if(prim!=P_TERRAIN){Entity& n=scene_.add(prim,std::string(PRIM_NAME[prim]));n.pos=ecTarget_;n.pos.y=scene_.height(n.pos.x,n.pos.z)+(prim==P_BOX?0.5f:prim==P_SPHERE?0.5f:0.0f);n.color=Col::hex(0xcfc6b4);select(n.id);rebuildRows();addMenu_=false;}}
  else if(id>=450&&id<480)cbTap(id);
}

void App::refreshModels(){mdlList_={"hero","horse","crowd:40","crowd:120","gen:car","gen:car:m4","gen:horse","gen:prop:study","gen:prop:desk","gen:prop:books","gen:prop:bag","gen:prop:pens","gen:prop:tshirt","gen:prop:clothes"};namespace fs=std::filesystem;std::error_code ec;
  if(cur_>=0&&cur_<(int)projects_.size()){std::string d=projects_[cur_].dir+"/models";if(fs::is_directory(d,ec))for(auto& f:fs::directory_iterator(d,ec)){std::string x=f.path().extension().string();for(char& c:x)c=(char)tolower(c);if(x==".glb"||x==".gltf"||x==".fbx"||x==".bvh")mdlList_.push_back("models/"+f.path().filename().string());}}
  std::string d=data_+"/Models";if(fs::is_directory(d,ec))for(auto& f:fs::directory_iterator(d,ec)){std::string x=f.path().extension().string();for(char& c:x)c=(char)tolower(c);if(x==".glb"||x==".gltf"||x==".fbx"||x==".bvh")mdlList_.push_back("ext:"+f.path().filename().string());}}
void App::placeModel(const std::string& id){namespace fs=std::filesystem;std::error_code ec;std::string asset=id,name;
  if(id.rfind("ext:",0)==0){if(cur_<0||cur_>=(int)projects_.size())return;std::string fn=id.substr(4);std::string src=data_+"/Models/"+fn,dst=projects_[cur_].dir+"/models/"+fn;fs::create_directories(projects_[cur_].dir+"/models",ec);fs::copy_file(src,dst,fs::copy_options::overwrite_existing,ec);
    if(fn.size()>5&&(fn.substr(fn.size()-5)==".gltf")){std::ifstream f(src);std::string js((std::istreambuf_iterator<char>(f)),std::istreambuf_iterator<char>());size_t p=0;while((p=js.find("\"uri\"",p))!=std::string::npos){p=js.find('"',js.find(':',p)+1);size_t q=js.find('"',p+1);if(q==std::string::npos)break;std::string u=js.substr(p+1,q-p-1);p=q;if(u.rfind("data:",0)==0||u.empty())continue;
        fs::create_directories(fs::path(projects_[cur_].dir+"/models/"+u).parent_path(),ec);fs::copy_file(data_+"/Models/"+u,projects_[cur_].dir+"/models/"+u,fs::copy_options::overwrite_existing,ec);}}
    asset="models/"+fn;}
  if(!modelFor(asset)){toast("Could not load model");return;}
  name=asset.rfind("crowd:",0)==0?"Crowd ("+asset.substr(6)+" people)":asset=="hero"?"Hero":asset=="horse"?"Horse":asset=="gen:car"?"Car (generated)":asset=="gen:car:m4"?"M4 Coupe (generated)":asset=="gen:horse"?"Horse (generated)":asset.rfind("gen:prop:",0)==0?"Prop: "+asset.substr(9):fs::path(asset).stem().string();
  Entity& n=scene_.add(P_MODEL,name);n.asset=asset;n.color=Col{1,1,1,1};n.pos=ecTarget_;n.pos.y=scene_.height(n.pos.x,n.pos.z);select(n.id);rebuildRows();toast("Added "+name);}
void App::cbTap(int id){
  if(id==450)cbOpen_=!cbOpen_;else if(id>=451&&id<=453){cbTab_=id-451;if(cbTab_==1)refreshModels();}
  else if(id>=460){int i=id-460;if(cbTab_==0){int order[7]={P_EMPTY,P_BOX,P_SPHERE,P_CYL,P_CONE,P_PYRAMID,P_PLANE};if(i<7)editorTap(400+order[i]);}
    else if(cbTab_==1){if(i<(int)mdlList_.size())placeModel(mdlList_[i]);}
    else{std::vector<std::string> names;for(auto&kv:scriptRegistry())names.push_back(kv.first);Entity* e=scene_.get(sel_);if(e&&i<(int)names.size()){e->script=names[i];toast("Attached "+names[i]);}else if(!e)toast("Select an object first");}}}

void App::drawContent(float x0,float x1){float H=H_/ui.s();float ph=24+108*cbT_,y=H-22-ph,w=x1-x0;
  ui.shadow(x0,y+2,w,ph,5,10,Col::hex(0,0.35f));ui.rrect(x0,y,w,ph,5,BG1.with(0.96f),BG1.with(0.96f));ui.ring(x0,y,w,ph,5,1,LINE);
  ui.rrect(x0+1,y+1,w-2,22,4,BG2,BG2);ui.rrect(x0+1,y+12,w-2,11,0,BG2,BG2);
  fbtn(450,x0+w-30,y+2,26,20,"",3);if(cbOpen_)ic::chevronD(ui,x0+w-17,y+12,12,TXT2);else ic::chevronU(ui,x0+w-17,y+12,12,TXT2);
  ui.text("CONTENT BROWSER",x0+10,y+7,10,TXT2,F_BOLD);
  const char* tn[3]={"Place","Models","C++ Scripts"};float tx=x0+128;for(int i=0;i<3;i++){float tw=i==0?54:i==1?60:92;btn(451+i,tx,y+2,tw,20);bool on=cbTab_==i&&cbOpen_;if(on)ui.rrect(tx,y+2,tw,20,3,ACC.with(0.35f),ACC.with(0.30f));ui.text(tn[i],tx+tw/2,y+6,10.5f,on?TXT:TXT3,F_BOLD,1);tx+=tw+4;}
  if(cbT_<0.6f)return;float a=std::min(1.0f,(cbT_-0.6f)*2.5f);
  if(cbTab_==0){int order[7]={P_EMPTY,P_BOX,P_SPHERE,P_CYL,P_CONE,P_PYRAMID,P_PLANE};
    for(int i=0;i<7;i++){float cx=x0+10+i*62,cy=y+30,cw=56,chh=70;btn(460+i,cx,cy,cw,chh);float k=pressOf(460+i);ui.rrect(cx,cy,cw,chh,4,BG3.with(a*(0.8f+0.2f*k)),BG2.with(a));ui.ring(cx,cy,cw,chh,4,1,k>0.05f?ACC.with(a):LINE.with(a));
      Col c=TXT2.with(a);float ix=cx+cw/2,iy=cy+27;switch(order[i]){case P_EMPTY:ic::empty(ui,ix,iy,30,c);break;case P_BOX:ic::cube(ui,ix,iy,30,c);break;case P_SPHERE:ic::sphere(ui,ix,iy,30,c);break;case P_CYL:ic::cylinder(ui,ix,iy,30,c);break;case P_CONE:case P_PYRAMID:ic::cone(ui,ix,iy,30,c);break;default:ic::plane(ui,ix,iy,30,c);}
      ui.text(PRIM_NAME[order[i]],ix,cy+52,9.5f,TXT.with(a),F_BOLD,1);}}
  else if(cbTab_==1){if(mdlList_.empty())refreshModels();int cnt=std::min<int>((int)mdlList_.size(),(int)((w-10)/76));
    for(int i=0;i<cnt;i++){const std::string& n=mdlList_[i];bool ext=n.rfind("ext:",0)==0;float cx=x0+10+i*76,cy=y+30,cw=70,chh=70;btn(460+i,cx,cy,cw,chh);float k=pressOf(460+i);
      ui.rrect(cx,cy,cw,chh,4,BG3.with(a*(0.8f+0.2f*k)),BG2.with(a));ui.ring(cx,cy,cw,chh,4,1,k>0.05f?ACC.with(a):LINE.with(a));
      auto th=mthumbs_.find(n);if(!ext&&th!=mthumbs_.end()&&th->second.fbo)ui.image(th->second.tex,cx+3,cy+3,cw-6,44,4,WHITE.with(a));else{ui.circle(cx+cw/2,cy+17,6,TXT2.with(a),TXT2.with(a));ui.rrect(cx+cw/2-9,cy+26,18,18,6,TXT2.with(a),TXT2.with(a));}
      std::string nm=n;size_t sl=nm.find_last_of("/:");if(sl!=std::string::npos)nm=nm.substr(sl+1);size_t dt=nm.find_last_of('.');if(dt!=std::string::npos)nm=nm.substr(0,dt);if(nm.size()>10)nm=nm.substr(0,9)+"..";if(nm.size()&&nm[0]>='a'&&nm[0]<='z')nm[0]-=32;
      ui.text(nm,cx+cw/2,cy+50,10,TXT.with(a),F_BOLD,1);ui.text(ext?"IMPORT":"MODEL",cx+cw/2,cy+60,7.5f,ext?ORG.with(a):TXT3.with(a),F_BOLD,1);}
    if(mdlList_.size()<=2)ui.text("Put .glb / .gltf files in Files > SabakEngine > Models",x0+170,y+60,10,TXT3.with(a));}
  else{int i=0;for(auto& kv:scriptRegistry()){float cx=x0+10+i*98,cy=y+30,cw=92,chh=70;btn(460+i,cx,cy,cw,chh);float k=pressOf(460+i);const Entity* se=scene_.get(sel_);bool on=se&&se->script==kv.first;
      ui.rrect(cx,cy,cw,chh,4,BG3.with(a*(0.8f+0.2f*k)),BG2.with(a));ui.ring(cx,cy,cw,chh,4,1,on?ACC.with(a):LINE.with(a));ic::code(ui,cx+cw/2,cy+24,26,(on?ACC:TXT2).with(a));
      std::string nm=kv.first;if(nm.size()>13)nm=nm.substr(0,12)+"..";ui.text(nm,cx+cw/2,cy+44,10,TXT.with(a),F_BOLD,1);ui.text("C++",cx+cw/2,cy+57,8.5f,TXT3.with(a),F_BOLD,1);i++;}
    if(scriptRegistry().empty())ui.text("No scripts. Add .cpp files to game/scripts/",x0+16,y+60,11,TXT3.with(a));}
}

void App::drawSelection(Vec3 cam,Vec3 tg){(void)cam;(void)tg;const Entity* se=scene_.get(sel_);if(!se||se->prim==P_TERRAIN)return;float S=ui.s();
  std::vector<int> q{sel_};float mnx=1e9f,mny=1e9f,mxx=-1e9f,mxy=-1e9f;bool any=false;
  for(size_t qi=0;qi<q.size();qi++){int id=q[qi];for(int c:scene_.childrenOf(id))q.push_back(c);const Entity* e=scene_.get(id);if(!e||e->prim==P_EMPTY||e->prim==P_TERRAIN)continue;Mat4 m=scene_.world(id);
    float y0=(e->prim==P_CYL||e->prim==P_CONE||e->prim==P_PYRAMID||e->prim==P_MODEL)?0.0f:-0.5f,y1=y0+1.0f;float bw=0.5f,bh=1.0f;if(e->prim==P_MODEL){Model* mm=modelFor(e->asset);if(mm){bw=mm->radius*0.7f;bh=mm->height;}y1=bh;}
    for(int k=0;k<8;k++){float lx=(k&1)?bw:-bw,ly=(k&2)?y1:y0,lz=(k&4)?bw:-bw;Vec3 p{m.m[0]*lx+m.m[4]*ly+m.m[8]*lz+m.m[12],m.m[1]*lx+m.m[5]*ly+m.m[9]*lz+m.m[13],m.m[2]*lx+m.m[6]*ly+m.m[10]*lz+m.m[14]};float sx,sy;
      if(!r_->project(p,sx,sy))continue;any=true;mnx=std::min(mnx,sx);mxx=std::max(mxx,sx);mny=std::min(mny,sy);mxy=std::max(mxy,sy);}}
  if(!any)return;float x0=mnx/S-4,y0=mny/S-4,x1=mxx/S+4,y1=mxy/S+4;float L=std::min(12.0f,std::min(x1-x0,y1-y0)*0.35f);
  ui.rrect(x0,y0,x1-x0,y1-y0,2,ORG.with(0.05f),ORG.with(0.05f));ui.ring(x0,y0,x1-x0,y1-y0,2,1,ORG.with(0.45f));
  float xs[2]={x0,x1},ys[2]={y0,y1};for(int a=0;a<2;a++)for(int b=0;b<2;b++){float cx=xs[a],cy=ys[b],dx=a?-L:L,dy=b?-L:L;ui.line(cx,cy,cx+dx,cy,2,ORG);ui.line(cx,cy,cx,cy+dy,2,ORG);}
  std::string nm=se->name;float tw=ui.measure(nm,10,F_BOLD)+14;float lx=std::max(190.0f,x0),ly=std::max(46.0f,y0-20);ui.rrect(lx,ly,tw,16,3,ORG,ORG.mul(0.85f));ui.text(nm,lx+tw/2,ly+3,10,Col::hex(0x1a1206),F_BOLD,1);}

void App::drawEditor(){float W=W_/ui.s();float H=H_/ui.s();A_=1;oy_=0;
  Vec3 cam,tg;
  if(play_){const Entity* h=nullptr;for(auto&kv:scripts_){const Entity* en=scene_.get(kv.first);if(en&&(en->script=="PlayerController"||(en->script=="Behavior"&&!en->blocks.empty()&&en->blocks[0].type==0))){h=en;break;}}if(!h)h=scene_.find("Hero");
    Vec3 p=h?scene_.worldPos(h->id):Vec3{0,2,0};tg={p.x,p.y+1.4f,p.z};cam=tg+Vec3{std::sin(pYaw_)*std::cos(pPitch_)*7,std::sin(pPitch_)*7,std::cos(pYaw_)*std::cos(pPitch_)*7};
    float gh=scene_.height(cam.x,cam.z)+0.6f;if(cam.y<gh)cam.y=gh;}
  else{tg=ecTarget_;cam=tg+Vec3{std::sin(ecYaw_)*std::cos(ecPitch_)*ecDist_,std::sin(ecPitch_)*ecDist_,std::cos(ecYaw_)*std::cos(ecPitch_)*ecDist_};
    float gh=scene_.height(cam.x,cam.z)+1.0f;if(cam.y<gh)cam.y=gh;}
  float vf=0.95f;if(vsCam_&&!play_){cam={0,vsCamH_,0};tg={0,vsCamH_,-10};vf=vsFov_;}
  renderScene(scene_,cam,tg,vf);gizmoUpdate();ui.begin(W_,H_);float S=ui.s();
  if(crEd_){drawCreator(W,H);return;}
  if(scEd_){drawSculpt(W,H);return;}
  if(pmEd_){drawModelStudio(W,H);return;}
  if(animEd_){drawAnimator(W,H);return;}
  if(play_){
    R(0,0,W,0,0,BG1,BG1);
    fbtn(118,12,10,92,28,"",2);ic::stop(ui,28,24,16,WHITE);ui.text("Stop",64,17,12,WHITE,F_BOLD,1);
    if(hasMission_){std::string pr=mission_.progress();float yy=48;size_t st=0;while(st<pr.size()){size_t nl=pr.find('\n',st);if(nl==std::string::npos)nl=pr.size();std::string ln=pr.substr(st,nl-st);if(!ln.empty()){ui.text(ln,14,yy,12,mission_.state==2?Col{1,0.4f,0.4f,1}:mission_.state==1?Col{0.5f,1,0.5f,1}:TXT,F_BOLD);yy+=18;}st=nl+1;}}
    ui.rrect(W-96,10,84,26,4,BG1.with(0.85f),BG1.with(0.85f));ui.ring(W-96,10,84,26,4,1,LINE2);ui.text(std::to_string((int)(fps_+0.5f))+" fps",W-54,16,11,TXT,F_BOLD,1);
    float jx=96,jy=H-92,kx=stickX_*30,ky=stickY_*30;ui.circle(jx,jy,50,WHITE.with(0.06f),WHITE.with(0.06f));ui.ring(jx-50,jy-50,100,100,50,1.2f,WHITE.with(0.28f));ui.circle(jx+kx,jy+ky,22,WHITE.with(0.35f),WHITE.with(0.25f));ui.ring(jx+kx-22,jy+ky-22,44,44,22,1,WHITE.with(0.5f));
    return;}
  // ---- gizmo
  if(gOk_){float ox=gO_[0]/S,oy=gO_[1]/S;for(int a=0;a<3;a++){float tx=gT_[a][0]/S,ty=gT_[a][1]/S;Col c=Col::hex(AXC[a]);float dx=tx-ox,dy=ty-oy,l=std::sqrt(dx*dx+dy*dy);int n=std::max(2,(int)(l/2));
      for(int i=1;i<n;i++)ui.circle(ox+dx*i/n,oy+dy*i/n,1.1f,c,c);
      bool act=dragAxis_==a;float rr=act?8:6;
      if(mode_==2)ui.rrect(tx-rr,ty-rr,rr*2,rr*2,2,c,c);else if(mode_==1){ui.circle(tx,ty,rr,c.with(0.2f),c.with(0.2f));ui.ring(tx-rr,ty-rr,rr*2,rr*2,rr,2,c);}else ui.circle(tx,ty,rr,c,c);
      ui.ring(tx-rr,ty-rr,rr*2,rr*2,mode_==2?2:rr,1,WHITE.with(act?1.0f:0.6f));}
    ui.ring(ox-9,oy-9,18,18,9,1.5f,ORG);ui.circle(ox,oy,2.5f,ORG,ORG);}
  drawSelection(cam,tg);
  { Vec3 f=norm(tg-cam),sv=norm(cross(f,{0,1,0})),uv=cross(sv,f);float cx=214,cy=H-62;ui.circle(cx,cy,30,BG1.with(0.55f),BG1.with(0.55f));ui.ring(cx-30,cy-30,60,60,30,1,LINE.with(0.7f));
    Vec3 ax[3]={{1,0,0},{0,1,0},{0,0,1}};const char* an[3]={"X","Y","Z"};int ord[3]={0,1,2};std::sort(ord,ord+3,[&](int a,int b){return dot(ax[a],f)>dot(ax[b],f);});
    for(int k=0;k<3;k++){int a=ord[k];float dx=dot(ax[a],sv)*20,dy=-dot(ax[a],uv)*20;Col c=Col::hex(AXC[a]);ui.line(cx,cy,cx+dx,cy+dy,2,c);ui.circle(cx+dx,cy+dy,6,c,c);ui.text(an[a],cx+dx,cy+dy-5.5f,8.5f,WHITE,F_BOLD,1);}}
  drawContent(190,sel_>=0?W-212:W-8);
  // ---- top bar
  ui.rrect(0,0,W,40,0,BG1.with(0.96f),BG1.with(0.96f));ui.rrect(0,39,W,1,0,LINE,LINE);
  fbtn(5,8,6,28,28,"",1);ic::back(ui,22,20,16,TXT);
  { std::string nm=cur_>=0&&cur_<(int)projects_.size()?projects_[cur_].name:"Project";if(nm.size()>12)nm=nm.substr(0,11)+"..";T(nm,46,5,12,TXT,F_BOLD);T("main  /  Scene",46,22,9.5f,TXT3);}
  auto ib=[&](int id,float x,float w,int icon,const char* label,int kind,bool active){fbtn(id,x,6,w,28,"",kind,active);Col c=(active||kind==2)?WHITE:TXT;float cx=x+15,cy=20;
    switch(icon){case 0:ic::move(ui,cx,cy,15,c);break;case 1:ic::rotate(ui,cx,cy,15,c);break;case 2:ic::scale(ui,cx,cy,15,c);break;case 3:ic::plus(ui,cx,cy,14,c);break;case 4:ic::copy(ui,cx,cy,15,c);break;case 5:ic::trash(ui,cx,cy,15,c);break;case 6:ic::save(ui,cx,cy,15,c);break;default:ic::play(ui,cx,cy,16,c);}
    ui.text(label,x+28,13,11.5f,c,F_BOLD);};
  ib(110,150,68,0,"Move",1,mode_==0);ib(111,220,72,1,"Rotate",1,mode_==1);ib(112,294,66,2,"Scale",1,mode_==2);
  ui.rrect(364,7,1,26,0,LINE,LINE);
  fbtn(119,656,6,92,28,"",1);ui.text("Animate",702,13,11.5f,TXT,F_BOLD,1);
  ib(113,372,64,3,"Add",1,false);ib(115,440,66,4,"Copy",1,false);ib(114,510,72,5,"Delete",2,false);ib(116,586,64,6,"Save",1,false);
  fbtn(117,W-96,6,86,28,"",1);ui.rrect(W-96,6,86,28,4,OK,OK2);ui.ring(W-96,6,86,28,4,1,OK.mul(1.3f));ic::play(ui,W-80,20,16,WHITE);ui.text("Play",W-46,13,12,WHITE,F_BOLD,1);
  // ---- viewport chips + status bar
  { float cy=H_/S;(void)cy;ui.rrect(194,46,84,20,3,BG1.with(0.8f),BG1.with(0.8f));ui.ring(194,46,84,20,3,1,LINE);ui.text("Perspective",236,51,10,TXT2,F_BOLD,1);
    ui.rrect(282,46,40,20,3,BG1.with(0.8f),BG1.with(0.8f));ui.ring(282,46,40,20,3,1,LINE);ui.text("Lit",302,51,10,TXT2,F_BOLD,1);}
  ui.rrect(0,H-22,W,22,0,BG1.with(0.97f),BG1.with(0.97f));ui.rrect(0,H-22,W,1,0,LINE,LINE);
  { const Entity* se=scene_.get(sel_);std::string st=std::to_string(scene_.ents.size())+" objects";if(se)st+="   |   Selected: "+se->name;st+=std::string("   |   Mode: ")+(mode_==0?"Move":mode_==1?"Rotate":"Scale");ui.text(st,12,H-17,10,TXT3);
    ui.text("Drag: orbit   Pinch: zoom   Tap: select",W-12,H-17,10,TXT3,F_REG,2);}
  // ---- outliner
  rebuildRows();{float x=6,y=46,w=178,h=H-46-28;sect(0);A_=1;oy_=0;ui.shadow(x,y+2,w,h,5,10,Col::hex(0,0.35f));ui.rrect(x,y,w,h,5,BG1.with(0.95f),BG1.with(0.95f));ui.ring(x,y,w,h,5,1,LINE);
    ui.rrect(x+1,y+1,w-2,25,4,BG2,BG2);ui.rrect(x+1,y+14,w-2,12,0,BG2,BG2);ui.rrect(x+1,y+26,w-2,1,0,LINE,LINE);ui.text("OUTLINER",x+12,y+8,10.5f,TXT2,F_BOLD);ui.text(std::to_string(scene_.ents.size()),x+w-12,y+8,10.5f,TXT3,F_BOLD,2);
    int vis=(int)((h-34)/22);int maxScroll=std::max(0,(int)rows_.size()-vis);hierScroll_=std::min(hierScroll_,(float)maxScroll);int first=(int)hierScroll_;
    for(int i=0;i<vis&&first+i<(int)rows_.size();i++){int eid=rows_[first+i].first,dep=rows_[first+i].second;const Entity* e=scene_.get(eid);if(!e)continue;float ry=y+30+i*22;bool on=eid==sel_;
      if(on){ui.rrect(x+3,ry,w-6,21,3,ACC.with(0.30f),ACC.with(0.24f));ui.rrect(x+3,ry,2,21,0,ACC,ACC);}else if(i%2)ui.rrect(x+3,ry,w-6,21,0,WHITE.with(0.025f),WHITE.with(0.025f));
      float ix=x+10+dep*12;bool hasKids=!scene_.childrenOf(eid).empty();if(hasKids)ui.text(expanded_.count(eid)?"v":">",ix,ry+4,10,TXT2,F_BOLD);
      Col dot=e->prim==P_EMPTY?TXT3:e->prim==P_TERRAIN?Col::hex(0x6b8f5a):e->color;
      if(e->prim==P_EMPTY)ui.ring(ix+12,ry+6,8,8,2,1.2f,dot);else ui.rrect(ix+12,ry+6,8,8,2,dot,dot);
      std::string nm=e->name;if(nm.size()>15)nm=nm.substr(0,14)+"..";ui.text(nm,ix+26,ry+4,11,on?TXT:TXT2,on?F_BOLD:F_REG);}
    if(maxScroll>0){float th=(h-36)*vis/(float)rows_.size();float ty=y+32+(h-36-th)*(hierScroll_/maxScroll);ui.rrect(x+w-5,ty,3,th,1.5f,LINE2,LINE2);}}
  // ---- details
  if(const Entity* e=scene_.get(sel_)){float x=W-206,y=46,w=200,h=H-46-28;ui.shadow(x,y+2,w,h,5,10,Col::hex(0,0.35f));ui.rrect(x,y,w,h,5,BG1.with(0.95f),BG1.with(0.95f));ui.ring(x,y,w,h,5,1,LINE);
    ui.rrect(x+1,y+1,w-2,25,4,BG2,BG2);ui.rrect(x+1,y+14,w-2,12,0,BG2,BG2);ui.rrect(x+1,y+26,w-2,1,0,LINE,LINE);ui.text("DETAILS",x+12,y+8,10.5f,TXT2,F_BOLD);
    std::string nm=e->name;if(nm.size()>18)nm=nm.substr(0,17)+"..";ui.text(nm,x+12,y+34,13,TXT,F_BOLD);ui.text(std::string(PRIM_NAME[e->prim])+"   #"+std::to_string(e->id),x+12,y+51,10,TXT3);
    if(e->prim==P_MODEL){ui.text("Anim",x+12,y+71,10,TXT2,F_BOLD);float bx=x+52,bw=w-64;ui.rrect(bx,y+66,bw,20,3,BG3,BG3);ui.ring(bx,y+66,bw,20,3,1,LINE);btn(161,bx,y+66,22,20);btn(162,bx+bw-22,y+66,22,20);
      ui.text("<",bx+11,y+68,12,pressOf(161)>0.1f?ACC:TXT2,F_BOLD,1);ui.text(">",bx+bw-11,y+68,12,pressOf(162)>0.1f?ACC:TXT2,F_BOLD,1);ui.text(e->anim,bx+bw/2,y+71,10.5f,TXT,F_BOLD,1);}
    else{ui.text("Color",x+12,y+71,10,TXT2,F_BOLD);}for(int i=0;e->prim!=P_MODEL&&i<8;i++){float cx=x+56+i*17,cy=y+68;btn(150+i,cx,cy,15,15);Col c=Col::hex(SWATCH[i]);ui.rrect(cx,cy,15,15,3,c,c);bool same=std::fabs(e->color.r-c.r)<0.01f&&std::fabs(e->color.g-c.g)<0.01f&&std::fabs(e->color.b-c.b)<0.01f;ui.ring(cx-1.5f,cy-1.5f,18,18,4,same?1.5f:1,same?ACC:LINE);}
    ui.rrect(x+1,y+92,w-2,18,0,BG2,BG2);ui.text("TRANSFORM",x+12,y+96,9.5f,TXT3,F_BOLD);
    if(e->prim!=P_TERRAIN){const char* gl[3]={"Location","Rotation","Scale"};const Vec3* vs[3]={&e->pos,&e->rot,&e->scale};
      for(int g=0;g<3;g++){float gy=y+116+g*55;ui.text(gl[g],x+12,gy+16,10.5f,TXT2,F_BOLD);
        for(int a=0;a<3;a++){float ry=gy+a*18;float v=a==0?vs[g]->x:a==1?vs[g]->y:vs[g]->z;char b[24];std::snprintf(b,sizeof b,g==1?"%.0f":"%.2f",v);
          Col ac=Col::hex(AXC[a]);int idx=g*3+a;float mx=x+74,mw=w-84;ui.rrect(mx,ry,mw,16,3,BG3,BG3);ui.ring(mx,ry,mw,16,3,1,LINE);ui.rrect(mx,ry,3,16,0,ac,ac);
          btn(300+idx*2,mx+3,ry,26,16);btn(301+idx*2,mx+mw-26,ry,26,16);ui.text("-",mx+16,ry-1,13,pressOf(300+idx*2)>0.1f?ACC:TXT2,F_BOLD,1);ui.text("+",mx+mw-13,ry-1,13,pressOf(301+idx*2)>0.1f?ACC:TXT2,F_BOLD,1);ui.text(b,mx+mw/2+1,ry+2,10.5f,TXT,F_BOLD,1);}}
      float sy=y+h-32;float sw=e->script=="Behavior"?w-72-64:w-72;ui.text("Script",x+12,sy+5,10.5f,TXT2,F_BOLD);btn(160,x+62,sy,sw,22);ui.rrect(x+62,sy,sw,22,3,BG3,BG3);ui.ring(x+62,sy,sw,22,3,1,e->script.empty()?LINE:ACC);
      ui.text(e->script.empty()?"None (tap)":e->script,x+62+sw/2,sy+5,10.5f,e->script.empty()?TXT3:TXT,F_BOLD,1);if(e->script=="Behavior"){drawToolBtn(806,x+62+sw+4,sy,56,22,"Blocks",bhOpen_);}}}
  else{ui.text("Select an object to see its details",W-110,H-44,10,TXT3,F_REG,1);}
  // ---- add menu
  drawBehavior(W,H);
  if(addMenu_){float x=346,y=42,w=170,h=30+7*26+6;ui.shadow(x,y+2,w,h,5,14,Col::hex(0,0.5f));ui.rrect(x,y,w,h,5,BG1.with(0.98f),BG1.with(0.98f));ui.ring(x,y,w,h,5,1,LINE2);
    ui.rrect(x+1,y+1,w-2,24,4,BG2,BG2);ui.rrect(x+1,y+12,w-2,12,0,BG2,BG2);ui.text("ADD OBJECT",x+12,y+7,10,TXT2,F_BOLD);
    int order[7]={P_EMPTY,P_BOX,P_SPHERE,P_CYL,P_CONE,P_PYRAMID,P_PLANE};for(int i=0;i<7;i++){float ry=y+30+i*26;btn(400+order[i],x+4,ry,w-8,24);float k=pressOf(400+order[i]);if(k>0.1f)ui.rrect(x+4,ry,w-8,24,3,ACC.with(0.35f),ACC.with(0.35f));
      ui.rrect(x+14,ry+8,8,8,order[i]==P_SPHERE?4:2,TXT3,TXT3);ui.text(PRIM_NAME[order[i]],x+32,ry+5,11.5f,TXT);}}
}
}

namespace sk{
void App::dbgMotion(int op,float a,float b){
  Entity* e=nullptr;for(auto& x:scene_.ents)if(x.prim==P_MODEL){e=&x;break;}
  if(op==0){if(!e){if(scr_!=EDITOR)go(EDITOR);auto& n=scene_.add(P_MODEL,"MT");n.asset="gen:teacher";n.pos={0,0,0};n.anim=a>0?"Move":"idle";e=&n;}render();}
  if(op==7){static const char* EM[]={"neutral","happy","fakesmile","sad","fear","anger","surprise","disgust","contempt","pain","terrified"};Model* tm=modelFor("gen:teacher");if(!tm)return;ModelInst tmp;tmp.m=tm;tmp.setEmotion(EM[(int)a%11],1.f);for(int i=0;i<90;i++)tmp.faceUpdate(1/60.f);
    int bi=tm->morphIndex("eyeBlinkL");for(int k:{bi,bi+1})tm->morphW[k]=0;tm->applyMorphs(*r_);std::printf("{\"emotion\":\"%s\",\"morphs\":%d}\n",EM[(int)a%11],(int)tm->morphNames.size());go(VOICE);vcMode_=0;update(0.016f);render();return;}
  if(op==11){extern std::vector<std::string> humanTargetNames();FILE* f=std::fopen("/tmp/tnames.txt","w");for(auto& n:humanTargetNames())std::fprintf(f,"%s\n",n.c_str());std::fclose(f);return;}
  if(op==9){dbgAsset_=a>0?"gen:hero":"gen:teacher";if(Model* hm=modelFor("gen:hero")){{FILE* nf=std::fopen("/tmp/hero_nodes.txt","w");if(nf){for(size_t i=0;i<hm->nodeName.size();i++)std::fprintf(nf,"%d %d %s\n",(int)i,hm->parent[i],hm->nodeName[i].c_str());std::fclose(nf);}}int tw=0;for(auto& n:hm->nodeName)if(n.rfind("twist_",0)==0)tw++;{std::string ks;for(auto& mm:hm->mats)ks+=std::to_string(mm.kind)+",";std::printf("{\"kinds\":\"%s\"}\n",ks.c_str());}std::printf("{\"hero\":{\"bones\":%d,\"twist\":%d,\"verts\":%d}}\n",(int)hm->nodeName.size(),tw,(int)(hm->prims.empty()?0:hm->prims[0].cv.size()));}return;}
  if(op==30){float v[7]={0.3f,0.85f,0.7f,0.25f,0.82f,0.f,0.5f};if(const char* e=std::getenv("SABAK_CAM")){std::sscanf(e,"%f,%f,%f,%f,%f,%f,%f",&v[0],&v[1],&v[2],&v[3],&v[4],&v[5],&v[6]);}dbgFace_=true;dbgTwist_=0;dbgTwist2_=0;dbgAsset_="gen:hero";dbgFE_={v[0],v[1],v[2]};dbgFT_={v[3],v[4],v[5]};dbgFF_=v[6];dbgAnim_=std::getenv("SABAK_DBGANIM")?std::getenv("SABAK_DBGANIM"):"idle";go(VOICE);vcMode_=0;return;}
  if(op==10){dbgFace_=true;dbgTwist_=0;dbgTwist2_=0;dbgAsset_="gen:hero";dbgFE_={0.f,b>0&&b<0.2f?1.64f:1.60f,a>0?a:0.62f};dbgFT_={0.f,b>0&&b<0.2f?1.64f:1.595f,0.f};dbgFF_=b>0?b:0.32f;dbgAnim_="idle";go(VOICE);vcMode_=0;return;}
  if(op==8){if(Model* tm=modelFor("gen:teacher")){std::printf("{\"nodes\":%d,\"last\":\"%s\"}\n",(int)tm->nodeName.size(),tm->nodeName.back().c_str());for(auto& kv:minst_)std::printf("{\"inst\":%d,\"tw\":%d,\"init\":%d}\n",(int)kv.first.second,(int)kv.second.twIdx.size(),(int)kv.second.twInit);}dbgFace_=a>0;dbgTwist_=b;dbgTwist2_=b;dbgFE_={0.9f,1.3f,1.6f};dbgFT_={0.35f,1.15f,0.f};dbgFF_=0.8f;dbgAnim_="idle";go(VOICE);vcMode_=0;return;}
  if(op==12){const char* bp=std::getenv("SABAK_BVH");if(!bp)return;if(scr_!=EDITOR)go(EDITOR);Model* hm=modelFor("gen:hero");if(!hm)return;Model src;float hh=hm->height;bool ok=loadModel(*r_,bp,hh,src);int mapped=0;int n=ok?hm->retargetFrom(src,mapped,true):0;std::printf("{\"bvh\":%d,\"joints\":%d,\"anims\":%d,\"mapped\":%d,\"clips\":%d}\n",(int)ok,(int)src.nodeName.size(),(int)src.anims.size(),mapped,n);
    auto& en=scene_.add(P_MODEL,"MC");en.asset="gen:hero";en.pos={0,0,0};en.anim=n>0?hm->clips.back().name:"idle";en.animSpeed=1.f;render();return;}
  if(op==14){if(scr_!=EDITOR)go(EDITOR);Model* hm=modelFor("gen:hero");if(!hm)return;auto& en=scene_.add(P_MODEL,"IK");en.asset="gen:hero";en.pos={0,0,0};en.anim="idle";render();ModelInst* mi=nullptr;for(auto& kv:minst_)if(kv.first.first==&scene_&&kv.first.second==en.id)mi=&kv.second;if(!mi)return;
    float st=a>0?a:0.2f;mi->ikFeet([st](float x,float z,float& y,Vec3& n){(void)z;y=x>0?st:0.f;n=Vec3{0,1,0};return true;});if(b>0){mi->ikGrab(0,Vec3{0.30f,1.15f,0.33f},0.045f,1.f);mi->ikHand(1,Vec3{-0.3f,1.45f,0.4f},1.f);mi->ikHandPose(1,0.f);}
    for(int i=0;i<(int)(a>0.5f?a:0)+90;i++){update(1/60.f);render();}
    {const Model& M=*mi->m;int fl=-1,fr=-1,hl=-1,hr=-1,hp=M.roleNodeIdx("hips");for(size_t i=0;i<M.nodeName.size();i++){std::string r=M.boneRole((int)i);if(r=="footL")fl=(int)i;if(r=="footR")fr=(int)i;if(r=="handL")hl=(int)i;if(r=="handR")hr=(int)i;}
     auto P=[&](int n){return Vec3{mi->world[n].m[12],mi->world[n].m[13],mi->world[n].m[14]};};
     std::printf("{\"footL\":[%.3f,%.3f],\"footR\":[%.3f,%.3f],\"hips_y\":%.3f,\"handL\":[%.3f,%.3f,%.3f],\"handR\":[%.3f,%.3f,%.3f]}\n",P(fl).x,P(fl).y,P(fr).x,P(fr).y,P(hp).y,P(hl).x,P(hl).y,P(hl).z,P(hr).x,P(hr).y,P(hr).z);
     for(size_t i=0;i<M.nodeName.size();i++)if(M.nodeName[i]=="finger3-3.L"||M.nodeName[i]=="finger2-3.L"){Vec3 q=P((int)i);std::printf("{\"%s\":[%.3f,%.3f,%.3f]}\n",M.nodeName[i].c_str(),q.x,q.y,q.z);}}
    std::puts("{\"ik\":\"ready\"}");return;}
  if(op==15){for(auto& kv:minst_)if(kv.first.first==&vcScene_){ModelInst& mi=kv.second;mi.ikFeet([a](float x,float z,float& y,Vec3& n){(void)z;y=x>0?a:0.f;n=Vec3{0,1,0};return true;});if(b>0){mi.ikGrab(0,Vec3{0.30f,1.15f,0.33f},0.045f,1.f);mi.ikHand(1,Vec3{-0.3f,1.45f,0.4f},1.f);}}return;}
  if(op==16){dbgFace_=true;dbgTwist_=0;dbgTwist2_=0;dbgAsset_="gen:hero";dbgFE_={a,b,2.2f};dbgFT_={a>0?0.3f:0.f,b>1.f?1.15f:0.8f,0.3f};dbgFF_=0.7f;dbgAnim_=std::getenv("SABAK_DBGANIM")?std::getenv("SABAK_DBGANIM"):"idle";go(VOICE);vcMode_=0;return;}
  if(op==17){if(scr_!=EDITOR)go(EDITOR);scene_=Scene();auto& bx=scene_.add(P_BOX,"Step");bx.pos={1.05f,0.1f,0};bx.scale={2.f,0.2f,2.f};auto& en=scene_.add(P_MODEL,"S");en.asset="gen:hero";en.pos={0,0,0};en.anim="idle";for(int i=0;i<120;i++){update(1/60.f);render();}
    for(auto& kv:minst_)if(kv.first.first==&scene_&&kv.first.second==en.id){const Model& M=*kv.second.m;int fl=-1,fr=-1,hp=M.roleNodeIdx("hips");for(size_t i=0;i<M.nodeName.size();i++){std::string r=M.boneRole((int)i);if(r=="footL")fl=(int)i;if(r=="footR")fr=(int)i;}auto& W=kv.second.world;std::printf("{\"stairs\":{\"footL\":[%.3f,%.3f],\"footR\":[%.3f,%.3f],\"hips\":%.3f}}\n",W[fl].m[12],W[fl].m[13],W[fr].m[12],W[fr].m[13],W[hp].m[13]);}return;}
  if(op==18){if(scr_!=EDITOR)go(EDITOR);scene_=Scene();auto& fl=scene_.add(P_PLANE,"Floor");fl.scale={40,1,40};fl.color=Col::hex(0x556655);auto& bx=scene_.add(P_BOX,"Step");bx.pos={3.f,0.1f,0};bx.scale={4.f,0.2f,4.f};auto& cr=scene_.add(P_MODEL,"Crowd");cr.asset="crowd:"+std::to_string((int)(a>0?a:60));cr.pos={0,0,0};ecDist_=b>0?b:16;ecTarget_={0,1,0};ecPitch_=0.45f;
    auto t0=std::chrono::steady_clock::now();for(int i=0;i<(int)30;i++){update(1/60.f);render();}double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t0).count()/30;std::printf("{\"crowd\":%d,\"ms_per_frame_swgl\":%.1f}\n",(int)a,ms);return;}
  if(op==19){const char* en=std::getenv("SABAK_EMO");for(auto& kv:minst_)if(kv.first.first==&vcScene_)kv.second.setEmotion(en?en:"happy",a>0?a:1.f);return;}
  if(op==20){CharDef d;d.name="T \"q\"";d.height=1.83f;d.hv[3]=0.77f;d.xs[5]=0.31f;d.hair=6;d.hairDab(0.1f,1.6f,0.05f,0.8f,3);d.col[1]=0x123456;d.skinP[1]=0.4f;bool s=d.saveJson("/tmp/t.json");CharDef e;bool l=e.load("/tmp/t.json");std::printf("{\"json\":{\"save\":%d,\"load\":%d,\"h\":%.2f,\"hv3\":%.2f,\"xs5\":%.2f,\"hair\":%d,\"hm\":%d,\"col\":%x,\"wr\":%.1f}}\n",(int)s,(int)l,e.height,e.hv[3],e.xs[5],e.hair,(int)e.hmap.size(),e.col[1],e.skinP[1]);return;}
  if(op==21){Model* hm=modelFor("gen:hero");if(!hm)return;long t0=0;for(auto& p:hm->prims)if(hm->mats[std::min<size_t>(p.mat,hm->mats.size()-1)].kind<16)t0+=p.ci.size()/3;long tl[4]={0,0,0,0};for(int lv=1;lv<=4;lv++)for(auto& p:hm->prims){int k=hm->mats[std::min<size_t>(p.mat,hm->mats.size()-1)].kind;if(k==1||k==2){hm->lodMeshOf(*r_,p,lv);tl[lv-1]+=p.lodTris[lv-1];}}
    long b0=0;for(auto& p:hm->prims){int k=hm->mats[std::min<size_t>(p.mat,hm->mats.size()-1)].kind;if(k==1||k==2)b0+=p.ci.size()/3;}std::printf("{\"lod\":{\"nonHairTris\":%ld,\"bodyClothTris\":%ld,\"lod1\":%ld,\"lod2\":%ld,\"lod3\":%ld,\"lod4\":%ld}}\n",t0,b0,tl[0],tl[1],tl[2],tl[3]);return;}
  if(op==22){for(auto& kv:minst_)if(kv.first.first==&vcScene_)kv.second.ikLook(Vec3{a,1.62f+b,1.2f},1.f);return;}
  if(op==23){if(scr_!=EDITOR)go(EDITOR);scene_=Scene();auto& en=scene_.add(P_MODEL,"HR");en.asset="gen:hero";en.pos={0,0,0};en.anim="idle";for(int i=0;i<30;i++){update(1/60.f);render();}
    for(auto& kv:minst_)if(kv.first.first==&scene_&&kv.first.second==en.id){ModelInst& mi=kv.second;const Model& M=*mi.m;int hp=M.roleNodeIdx("hips"),hd=M.roleNodeIdx("head");float h0=mi.world[hd].m[12],z0=mi.world[hd].m[14];
      if(a>0.5f)mi.hitReact(Vec3{0,0.5f,-5.f},"spine2",0.30f,0.9f);float maxd=0;int endF=-1;for(int f=0;f<150;f++){update(1/60.f);render();float dx=mi.world[hd].m[12]-h0,dz=mi.world[hd].m[14]-z0;maxd=std::max(maxd,std::sqrt(dx*dx+dz*dz));if(endF<0&&!mi.ragdollOn()&&a>0.5f)endF=f;if(f%30==29)std::printf("{\"t\":%d,\"headDev\":%.3f,\"rag\":%d}\n",f+1,std::sqrt(dx*dx+dz*dz),(int)mi.ragdollOn());}
      (void)hp;std::printf("{\"hit\":{\"maxHeadDeviation\":%.3f,\"endedAtFrame\":%d}}\n",maxd,endF);}return;}
  if(op==25||op==26){if(scr_!=EDITOR)go(EDITOR);scene_=Scene();auto& en=scene_.add(P_MODEL,"HR");en.asset="gen:hero";en.pos={0,0,0};en.anim="idle";for(int i=0;i<30;i++){update(1/60.f);render();}
    for(auto& kv:minst_)if(kv.first.first==&scene_&&kv.first.second==en.id){ModelInst* mi=&kv.second;Model& M=const_cast<Model&>(*mi->m);
    if(op==25){const char* js="{\"mouthCues\":[{\"start\":0.00,\"end\":0.20,\"value\":\"X\"},{\"start\":0.20,\"end\":0.40,\"value\":\"D\"},{\"start\":0.40,\"end\":0.60,\"value\":\"F\"},{\"start\":0.60,\"end\":0.80,\"value\":\"A\"},{\"start\":0.80,\"end\":1.00,\"value\":\"G\"}]}";
      int n=mi->lipSyncCues(js);std::printf("{\"cues\":%d}\n",n);for(int f=0;f<100;f++){update(1/60.f);render();if(f%20==19)std::printf("{\"t\":%.2f,\"syncing\":%d}\n",(f+1)/60.f,(int)mi->lipSyncing());}}
    if(op==26){std::string er;int a=M.clipFromScript("clip hello dur=2 loop=0\nkey 0 head rot 0 0 0\nkey 1 head rot 20 30 0 ease=out\nkey 2 head rot 0 0 0\nkey 1 uparmR rot 0 0 -80\n",&er);
      int b=M.clipProcedural("wave","wave1",1.6f);int bad=M.clipFromScript("clip x\nkey 0 nosuchbone rot 1 1 1\n",&er);std::string er2=er;int c=M.clipMirror(b),d=M.clipReverse(a),r=M.clipRetime(a,2.f),l=M.clipLoopify(a),cr=M.clipCrop(a,0.5f,1.5f);
      std::printf("{\"script\":%d,\"wave\":%d,\"bad\":%d,\"err\":\"%s\",\"mirror\":%d,\"rev\":%d,\"retime\":%d,\"loop\":%d,\"crop\":%d,\"clips\":%zu,\"durCrop\":%.2f}\n%s",a,b,bad,er2.c_str(),c,d,r,l,cr,M.clips.size(),cr>=0?M.clips[cr].dur:0.f,M.clipToScript(a).c_str());}
    }return;}
  if(op==29){const char* e=std::getenv("SABAK_FDRV");std::vector<std::pair<std::string,float>> w;if(e){std::string s=e;size_t p=0;while(p<s.size()){size_t q=s.find(',',p);if(q==std::string::npos)q=s.size();std::string it=s.substr(p,q-p);size_t eq=it.find('=');if(eq!=std::string::npos)w.push_back({it.substr(0,eq),(float)std::atof(it.c_str()+eq+1)});p=q+1;}}for(auto& kv:minst_)if(kv.second.hasFaceRig()){kv.second.faceDrive(e?&w:nullptr);for(int i=0;i<40;i++)kv.second.faceUpdate(1/60.f);if(kv.second.m)kv.second.m->applyMorphs(*r_);}return;}
  if(op==27){if(scr_!=EDITOR)go(EDITOR);const char* vp=std::getenv("SABAK_VSCENE");bool ok=vp&&importVideoScene(vp);std::printf("{\"vscene\":%d,\"ents\":%zu}\n",(int)ok,scene_.ents.size());vsT_=a;for(int i=0;i<20;i++){update(1/60.f);render();}return;}
  if(op==28){const char* sp=std::getenv("SABAK_SPEC");std::ifstream fi(sp?sp:"");std::stringstream ss;ss<<fi.rdbuf();CharDef cd;std::string rep;bool ok=charFromSpec(*r_,ss.str(),cd,rep);std::printf("{\"spec\":%d}\n%s",(int)ok,rep.c_str());if(ok){const char* o=std::getenv("SABAK_SPECOUT");if(o)cd.save(o);}return;}
  if(op==24){if(scr_!=EDITOR)go(EDITOR);Model* hm=modelFor("gen:hero");if(!hm)return;int added=0;std::error_code ec;std::vector<std::string> fl;for(auto& f:std::filesystem::directory_iterator(g_assetDir+"/mocap",ec))if(f.path().extension()==".bvh")fl.push_back(f.path().string());std::sort(fl.begin(),fl.end());
    for(auto& f:fl){Model src;int mp=0;if(loadModel(*r_,f,hm->height,src))added+=hm->retargetFrom(src,mp,true);}
    scene_=Scene();auto& en=scene_.add(P_MODEL,"MM");en.asset="gen:hero";en.pos={0,0,0};en.anim="idle";for(int i=0;i<5;i++){update(1/60.f);render();}
    for(auto& kv:minst_)if(kv.first.first==&scene_&&kv.first.second==en.id){ModelInst& mi=kv.second;auto t0=std::chrono::steady_clock::now();bool ok=mi.mmBuild(std::getenv("SABAK_MMSET")?std::getenv("SABAK_MMSET"):"");double bms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t0).count();std::printf("{\"mm\":{\"clipsAdded\":%d,\"built\":%d,\"buildMs\":%.0f}}\n",added,(int)ok,bms);if(!ok)return;
      float px=0,pz=0,yaw=0;float sumSearch=0;for(int f=0;f<720;f++){float tt=f/60.f;float dx=0,dz=0;if(tt>=1.f&&tt<4.f){dz=1.4f;}else if(tt>=4.f&&tt<7.f){dz=1.2f;dx=0.9f;}else if(tt>=7.f&&tt<9.f){dz=3.2f;}else if(tt>=9.f){dz=0;}
        auto s0=std::chrono::steady_clock::now();mi.mmUpdate(1/60.f,dx,dz);sumSearch+=(float)std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-s0).count();float yw;Vec3 mv=mi.mmTake(yw);yaw+=yw;px+=std::sin(yaw)*mv.z+std::cos(yaw)*mv.x;pz+=std::cos(yaw)*mv.z-std::sin(yaw)*mv.x;
        if(f%60==59)std::printf("{\"t\":%.0f,\"clip\":\"%s\",\"x\":%.2f,\"z\":%.2f,\"yawDeg\":%.0f}\n",tt+1/60.f,mi.cur.c_str(),px,pz,yaw*57.2958f);}
      std::printf("{\"avgMmUpdateMs\":%.3f}\n",sumSearch/720);}return;}
  if(op==6){for(int i=0;i<(int)a;i++){update(1/60.f);render();}return;}
  if(!e)return;ModelInst* mi=nullptr;for(auto& kv:minst_)if(kv.first.first==&scene_&&kv.first.second==e->id)mi=&kv.second;
  if(!mi||!mi->m){std::puts("{\"mt\":\"no instance\"}");return;}const Model& M=*mi->m;
  if(op==0){std::string an;for(auto& x:M.anims)an+=x.name+",";std::printf("{\"anims\":\"%s\",\"trees\":%d,\"fit\":%.3f}\n",an.c_str(),(int)M.trees.size(),M.fit);}
  else if(op==1){mi->addLayer(a>1?"add_hit_head":"add_hit_chest",1.f,"",0.05f,0.3f,false);std::puts("{\"layer\":\"added\"}");}
  else if(op==2){e->rootMotion=a>0;if(a>0){Model& MM=const_cast<Model&>(M);int ci=MM.addClip("mt_fwd","");ClipDef& d=MM.clips[ci];d.dur=1.5f;d.loop=true;d.raw=false;int h=MM.roleNodeIdx("hips");ClipKey k0;k0.t=0;ClipKey k1;k1.t=1.5f;k1.pos={0,0,150};k1.ease=0;d.keys[h]={k0,k1};MM.bakeClip(ci);e->anim="mt_fwd";}std::printf("{\"rootMotion\":%d,\"pos\":[%.3f,%.3f]}\n",(int)e->rootMotion,e->pos.x,e->pos.z);}
  else if(op==3){mi->ragdollStart({0,2.f,3.f},"spine2");std::puts("{\"ragdoll\":\"started\"}");}
  else if(op==13){auto pcm=std::make_shared<std::vector<float>>();const int R=24000;uint32_t rs=1;for(int i=0;i<R*3;i++){float t=i/(float)R;int seg=(int)(t/0.5f);float env=0.5f*(1-std::cos(6.2832f*std::fmod(t,0.5f)/0.5f));float x=0;if(seg==0||seg==3)x=std::sin(6.2832f*250*t)*0.25f;else if(seg==1||seg==4)x=std::sin(6.2832f*2400*t)*0.25f;else{rs=rs*1664525u+1013904223u;x=((rs>>8)/16777216.f-0.5f)*0.5f;}pcm->push_back(x*env);}
    ModelInst& mm=*mi;mm.lipSync(pcm,R);std::printf("{\"lip\":\"start\",\"rig\":%d}\n",(int)mm.hasFaceRig());int ji=M.morphIndex("jawOpen"),fi2=M.morphIndex("mouthFunnel"),si=M.morphIndex("mouthStretchL"),ci=M.morphIndex("mouthClose");
    for(int f=0;f<190;f++){mm.faceUpdate(1/60.f);if(f%15==7)std::printf("{\"t\":%.2f,\"jaw\":%.2f,\"funnel\":%.2f,\"stretch\":%.2f,\"close\":%.2f}\n",f/60.f,M.morphW[ji],M.morphW[fi2],M.morphW[si],M.morphW[ci]);}}
  else if(op==4){e->animSpeed=1.f;e->anim="Move";mi->playTree("Move");mi->param=a;std::printf("{\"tree\":\"Move\",\"speed\":%.2f}\n",a);}
  else {render();std::vector<TRS> p=mi->lastPose;int h=M.roleNodeIdx("hips");if(h>=0&&h<(int)p.size()){int a1=M.morphIndex("jigChest"),a2=M.morphIndex("jigGlute"),a3=M.morphIndex("corrBicepL");if(a1>=0)std::printf("{\"jigChest\":%.3f,\"jigGlute\":%.3f,\"bicepL\":%.3f}\n",M.morphW[a1],M.morphW[a2],M.morphW[a3]);}std::printf("{\"hips\":[%.3f,%.3f,%.3f],\"pos\":[%.3f,%.3f],\"rag\":%d}\n",p[h].t.x,p[h].t.y,p[h].t.z,e->pos.x,e->pos.z,(int)mi->ragdollOn());}
}}
