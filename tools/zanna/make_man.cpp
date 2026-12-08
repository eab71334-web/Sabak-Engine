// Builds the Zanna "angry man": MakeHuman body from a measurement sheet + CMU-style mocap, exported to GLB.
// usage: zanna_man <assets dir> <out.glb>
#include <cstdio>
#include <string>
#include <cmath>
#include <cstdlib>
#include "app.h"
#include "model.h"
#include "platform_egl.h"
int main(int argc,char** argv){
  if(argc<3){std::puts("usage: zanna_man <assets> <out.glb>");return 2;}
  if(!eglHeadlessInit()){std::puts("no GL");return 1;}
  sk::g_assetDir=argv[1];
  sk::Renderer r;if(!r.init(320,240)){std::puts("no renderer");return 1;}
  const char* spec="name: Dad\nheight_cm: 178\nweight_kg: 98\nage: 48\nsex: male\nethnicity: caucasian\n"
    "shoulder_cm: 48\nchest_cm: 112\nwaist_cm: 112\nhip_cm: 108\nneck_cm: 43\ninseam_cm: 80\nmuscle: 0.35\nbones: 65\n"
    "hair: 1\noutfit: 0\nshirt: 8c2f39\npants: 3d4f73\nshoes: c98a4b\nhair_color: 2b1a10\nstubble: 0.8\nwrinkles: 0.4\n";
  sk::CharDef cd;std::string report;
  if(!sk::charFromSpec(r,spec,cd,report)){std::printf("spec failed: %s\n",report.c_str());return 1;}
  std::puts(report.c_str());
  sk::Model m;if(!sk::buildCharacter(r,cd,m)){std::puts("build failed");return 1;}
  const char* mocap[][2]={{"standing_still","idle"},{"walk_normal","walk"},{"run","run"},{"story_telling","rant"}};
  for(auto& c:mocap){sk::Model src;int mapped=0;
    if(!sk::loadModel(r,std::string(argv[1])+"/mocap/"+c[0]+".bvh",m.height,src)){std::printf("missing %s\n",c[0]);return 1;}
    size_t before=m.anims.size();int n=m.retargetFrom(src,mapped,true);
    std::printf("%s: clips=%d mapped=%d anims %zu->%zu\n",c[0],n,mapped,before,m.anims.size());
    if(m.anims.size()>before)m.anims.back().name=std::string("z_")+c[1];}
  // overhead swatter strike, authored with the engine's animation script
  std::string er;const char* ov=std::getenv("SWAT");int sw=m.clipFromScript(ov?ov:"clip swat dur=1.2 loop=0\n"
    "key 0 uparmR rot -40 0 0\nkey 0.55 uparmR rot -140 0 -15 ease=out\nkey 0.8 uparmR rot -50 0 0 ease=in\nkey 1.2 uparmR rot -40 0 0\n"
    "key 0 loarmR rot 0 0 0\nkey 0.55 loarmR rot -35 0 0\nkey 0.8 loarmR rot 0 0 0\nkey 1.2 loarmR rot 0 0 0\n"
    "key 0 spine1 rot 0 0 0\nkey 0.55 spine1 rot -10 0 0\nkey 0.8 spine1 rot 20 0 0\nkey 1.2 spine1 rot 0 0 0\n",&er);
  if(sw<0){std::printf("swat: %s\n",er.c_str());return 1;}
  m.anims.back().name="z_swat";
  int br=m.clipProcedural("breathe","calm",3.0f);
  if(br<0){std::puts("breathe failed");return 1;}
  m.anims.back().name="z_calm";
  // game-sized mesh: drop strand hair and face morphs
  std::vector<sk::ModelPrim> keep;for(auto& p:m.prims){if(m.mats[p.mat].kind==16)continue;p.md.clear();keep.push_back(std::move(p));}
  m.prims=std::move(keep);m.morphNames.clear();
  // walk and run in place: the game moves the man itself
  int root=m.roleNodeIdx("hips");
  for(auto& a:m.anims)for(auto& c:a.ch)if(c.node==root&&c.path==0&&c.v.size()>=3){sk::Vec3 rt=m.rest[root].t;float y0=c.v[1];for(size_t i=0;i+2<c.v.size();i+=3){c.v[i]=rt.x;c.v[i+1]=rt.y+(c.v[i+1]-y0);c.v[i+2]=rt.z;}}
  // face forward: strip the capture's heading (rotation about +Y) from the hips
  for(auto& a:m.anims)for(auto& c:a.ch)if(c.node==root&&c.path==1)for(size_t i=0;i+3<c.v.size();i+=4){
    float x=c.v[i],y=c.v[i+1],z=c.v[i+2],w=c.v[i+3],l=std::sqrt(y*y+w*w);if(l<1e-5f)continue;float ty=-y/l,tw=w/l;
    c.v[i]=tw*x+ty*z;c.v[i+1]=tw*y+ty*w;c.v[i+2]=tw*z-ty*x;c.v[i+3]=tw*w-ty*y;}
  for(auto& a:m.anims){float d=0;for(auto& c:a.ch)if(!c.t.empty())d=std::max(d,c.t.back());std::printf("%s %.2fs\n",a.name.c_str(),d);}
  std::printf("anims:");for(auto& a:m.anims)std::printf(" %s(%zu)",a.name.c_str(),a.ch.size());
  std::printf("\nclips:");for(auto& c:m.clips)std::printf(" %s",c.name.c_str());
  std::printf("\nbones:");for(auto& n:m.nodeName)std::printf(" %s[%s]",n.c_str(),m.boneRole((int)(&n-&m.nodeName[0])).c_str());
  std::printf("\nheight %.2f\n",m.height);
  for(auto& p:m.prims){auto& mt=m.mats[p.mat];std::printf("prim verts=%zu tris=%zu kind=%d col=%.2f,%.2f,%.2f,%.2f img=%zu\n",p.cv.size(),p.ci.size()/3,mt.kind,mt.col[0],mt.col[1],mt.col[2],mt.col[3],mt.img.size());}
  // engine colours are sRGB; glTF base colours are linear
  for(auto& mt:m.mats)for(int k=0;k<3;k++)mt.col[k]=std::pow(mt.col[k],2.2f);
  std::string err;if(!sk::exportGlb(m,argv[2],err)){std::printf("export failed: %s\n",err.c_str());return 1;}
  return 0;
}
