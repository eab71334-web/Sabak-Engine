// Sabak Core - gameplay layer: navigation grid (A*), line of sight, zones/spawns by name, missions with save/load.
// Level conventions (no format change): entity named "zone:<id>" = trigger area (box, uses scale), "spawn:<id>" = spawn point.
#pragma once
#include <string>
#include <vector>
#include "scene.h"
namespace sk {
bool blockedAt(const Scene& s,float x,float z,float radius);                       // any wall/solid within radius (ground level)
bool lineClear(const Scene& s,Vec3 a,Vec3 b,float radius=0.05f);                   // no solid between a and b (sampled every 0.25 m)
struct NavGrid {
  float x0=0,z0=0,cell=0.5f;int w=0,h=0;std::vector<unsigned char> blk;size_t solidsN=0;
  void build(const Scene& s,float cellSize=0.5f,float margin=6.f,float agentR=0.45f);
  bool blocked(int ix,int iz) const{return ix<0||iz<0||ix>=w||iz>=h||blk[(size_t)iz*w+ix];}
  // A* with 8 neighbours; returns waypoints (world x,z) smoothed by line-of-sight; empty when unreachable
  std::vector<Vec3> path(const Scene& s,Vec3 from,Vec3 to) const;
};
NavGrid& navFor(const Scene& s);                                                   // cached per scene, rebuilt when solids change
bool inZone(const Scene& s,const Entity& zone,Vec3 p);                              // inside the zone box (xz) of an entity named "zone:*"
Entity* findZone(Scene& s,const std::string& id);Entity* findSpawn(Scene& s,const std::string& id);
// ---- missions ("level.sabakmission", one rule per line) --------------------------------------------------------------
//   goal reach <zoneId> <text...>      player enters zone:<zoneId>
//   goal collect <entityNamePrefix> <n> <text...>   remove/collect n entities whose name starts with prefix (player within 1.2 m)
//   goal survive <seconds> <text...>
//   goal defeat <entityNamePrefix> <text...>  all such entities removed (killed)
//   lose caught <radius>               an entity named enemy* within radius of the player
//   lose time <seconds>
//   lose fall <y>                      player below y
struct Goal{int type=0;std::string id,text;float n=0,v=0;bool done=false;};   // type: 0 reach 1 collect 2 survive 3 defeat
struct Lose{int type=0;float v=0;};                                           // 0 caught 1 time 2 fall
struct Mission{
  std::vector<Goal> goals;std::vector<Lose> loses;float time=0;int state=0;std::string reason;   // state 0 playing 1 won 2 lost
  bool load(const std::string& path);void reset();
  void update(Scene& s,const Entity& player,float dt);
  std::string progress() const;                                                  // multi-line HUD text
  bool saveProgress(const std::string& path) const;bool loadProgress(const std::string& path);
};
}
