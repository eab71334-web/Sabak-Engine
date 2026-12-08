// Sabak Core - scene: entities with transform, primitive renderer and an optional C++ script name. Saved as text.
#pragma once
#include <string>
#include <vector>
#include "ui.h"      // Col
#include "vmath.h"
namespace sk {
enum Prim { P_EMPTY=0,P_BOX,P_SPHERE,P_CYL,P_CONE,P_PLANE,P_TERRAIN,P_PYRAMID,P_MODEL,P_COUNT };
extern const char* PRIM_NAME[P_COUNT];
struct Block { int type=0; float a=1,b=1; std::string s; };   // no-compile behavior block (see behavior.cpp)
struct PathKey { float t=0; Vec3 pos; float yaw=0; };
struct Entity { std::vector<std::vector<std::pair<std::string,float>>> faceTrack; std::vector<PathKey> path; float pathDur=0; bool footIK=true; int id=0,parent=-1; std::string name; int prim=P_BOX; Col color; Vec3 pos,rot,scale{1,1,1}; std::string script; std::string asset,anim="idle"; float animSpeed=1.f,animParam=0.f; std::string event,trigger; bool lookOn=false; bool rootMotion=false; std::string emotion; float emoK=1.f; float lookYaw=0,lookPitch=0; std::vector<Block> blocks; };
class Scene {
public:
  std::vector<Entity> ents; int nextId=1;
  Entity& add(int prim,const std::string& name,int parent=-1);
  Entity* get(int id); const Entity* get(int id) const; Entity* find(const std::string& name);
  void remove(int id);                               // removes the entity and all its children
  int duplicate(int id);
  Mat4 local(const Entity& e) const; Mat4 world(int id) const; Vec3 worldPos(int id) const;
  bool save(const std::string& path) const; bool load(const std::string& path);
  void buildTemplate(int t);                         // 0 empty world, 1 village, 2 open terrain
  float height(float x,float z) const; float noise(float x,float z) const;   // smooth 0..1 value noise, used for terrain tinting
  struct SolidBox{Mat4 w,inv;float sx,sy,sz,ymin,ymax;}; std::vector<SolidBox> solids; void buildSolids(); void resolve(Vec3& p,float radius,float height) const;   // simple wall/house/tree collision
  // ground query for foot IK: terrain height plus the top faces of every box (stairs, ramps, curbs); y0 = foot height, up = how high a step may be
  mutable std::vector<SolidBox> steps; mutable size_t stepsN=0; mutable int stepsAge=0; mutable bool hasTerrain=false; void prepareGround() const;
  bool groundAt(float x,float z,float y0,float up,float& y,Vec3& n) const;
  std::vector<int> childrenOf(int id) const;
  int depthOf(int id) const;
};
}
