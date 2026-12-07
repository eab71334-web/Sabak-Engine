// Sabak Core - OpenGL ES 3.0 renderer: directional shadow map, lit shading with fog, sky gradient, ACES tone map.
#pragma once
#include <vector>
#include "mesh.h"
namespace sk {
struct GpuMesh { unsigned vao=0,vbo=0,ibo=0; int count=0; };
struct DrawItem { int mesh; Mat4 model; Vec3 tint{1,1,1}; bool castShadow=true; };
struct SkinVertex { float p[3]; float n[3]; float uv[2]; unsigned char j[4]; float w[4]; unsigned char c[4]; };
struct SkinDraw { int mesh=-1; Mat4 model; unsigned tex=0; float col[4]={1,1,1,1}; bool mask=false; int kind=0; Vec3 tint{1,1,1}; const float* joints=nullptr; int nj=0; float sway[3]={0,0,0}; float cl[4]={0,0,0,0}; float frac=1.f; bool noShadow=false; float wr[4]={0,0,0,0},wr2[4]={0,0,0,0},wl0[4]={0,0,0,0},wl1[4]={0,0,0,0},hm[16]={1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1}; float cs[3][4]={{0,0,0,0},{0,0,0,0},{0,0,0,0}}; float skp[4]={0.f,0.f,1.f,0.5f}; float skp2[4]={0.f,0.f,0.5f,0.f}; float hc[6][4]={{0,0,0,0},{0,0,0,0},{0,0,0,0},{0,0,0,0},{0,0,0,0},{0,0,0,0}}; float hairT=0; };
struct Stats { int draws=0; long tris=0; };
struct Target { unsigned fbo=0,tex=0,depth=0; int w=0,h=0; unsigned msFbo=0,msCol=0,msDep=0; int samples=0; };
class Renderer {
public:
  bool init(int w,int h);                 // creates offscreen target + shaders (a GL context must be current)
  int upload(const MeshData& m);          // returns mesh id
  void resize(int w,int h);
  void setCamera(Vec3 pos,Vec3 target,float fovyRad);
  void setSun(Vec3 dirToSun,Vec3 focus,float radius);
  void setStudio(bool on){studio_=on;}   // dark studio backdrop (sky + fog)
  bool studio_=false;
  bool project(Vec3 p,float& sx,float& sy) const;                 // world -> framebuffer pixels (false if behind the camera)
  void ray(float px,float py,Vec3& origin,Vec3& dir) const;       // framebuffer pixel -> world ray
  Vec3 cameraPos() const {return camPos_;}
  void updateSkin(int id,const std::vector<SkinVertex>& v);
  int uploadSkin(const std::vector<SkinVertex>& v,const std::vector<uint32_t>& i);   // skinned mesh id (separate id space)
  unsigned createTexture(const unsigned char* rgba,int w,int h);                    // RGBA8, mipmapped, repeat
  void render(const std::vector<DrawItem>& items,const std::vector<SkinDraw>& skin={});
  void present(unsigned targetFbo,int tw,int th);   // blit the rendered frame to a window framebuffer (0 = default)
  bool readPixels(std::vector<unsigned char>& rgba) const;  // top-down RGBA8
  int width() const {return w_;} int height() const {return h_;}
  bool createTarget(Target& t,int w,int h,int samples=0);          // RGBA8 texture + depth, for thumbnails
  void pushTarget(const Target& t); void popTarget();
  void setExternalTarget(unsigned fbo){ext_=fbo;useExt_=true;}   // draw straight into a window framebuffer (iOS)
  bool shadersOk=true; unsigned glError=0;
  Stats stats;
private:
  unsigned prog_=0,shProg_=0,skyProg_=0,fbo_=0,colorRb_=0,depthRb_=0,shFbo_=0,shTex_=0,skyVao_=0;
  unsigned curMs_=0,curFbo_=0; bool curMsOn_=false; unsigned ext_=0; bool useExt_=false; unsigned sExt_=0; bool sUse_=false; int sW_=0,sH_=0;
  int w_=0,h_=0,shSize_=2048; std::vector<GpuMesh> meshes_,skinMeshes_; unsigned skinProg_=0,skinShProg_=0;
  Mat4 view_,proj_,lightVP_; Vec3 camPos_,camTarget_; float fov_=1.0f; Vec3 sunDir_{0.5f,0.8f,0.3f};
};
}
