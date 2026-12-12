#include "gameplay.h"
#include "script.h"
#include <cstdio>
#include <cmath>
namespace sk{void registerBuiltinScripts();}
using namespace sk;
int main(){registerBuiltinScripts();Scene s;Entity& w=s.add(P_BOX,"wall");w.pos={0,1,0};w.scale={1,2,12};
  Entity& pl=s.add(P_EMPTY,"player");pl.pos={-10,0,0};Entity& en=s.add(P_EMPTY,"enemy1");en.pos={10,0,0};en.rot.y=270;en.script="Behavior";
  Block g;g.type=13;g.a=25;g.b=3.5f;g.s="player";en.blocks.push_back(g);s.buildSolids();
  ScriptContext ctx;Input in;ctx.scene=&s;ctx.input=&in;Script* sc=scriptRegistry()["Behavior"]();sc->self=s.find("enemy1");sc->ctx=&ctx;sc->onStart();
  for(int i=0;i<60*40;i++){float t=i/60.f;Entity* P=s.find("player");if(t>3&&t<8)P->pos.z+=0.0f; if(t>3&&t<9)P->pos.x+=0.0f;   // player stands still behind the wall
    if(t>12&&t<14)P->pos.z=12,P->pos.x=-3;   // then moves out of the way
    sc->onUpdate(1/60.f);if(i%240==0){Entity* E=s.find("enemy1");printf("t=%4.1f enemy (%.1f,%.1f) yaw %.0f\n",t,E->pos.x,E->pos.z,E->rot.y);}}}
