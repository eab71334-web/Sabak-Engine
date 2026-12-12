#include "gameplay.h"
#include <cstdio>
using namespace sk;
int main(){Scene s;Entity& w=s.add(P_BOX,"wall");w.pos={0,1,0};w.scale={1,2,12};   // wall along z at x=0, z -6..6
  Entity& z=s.add(P_BOX,"zone:exit");z.prim=P_EMPTY;z.pos={10,0,0};z.scale={3,2,3};Entity& sp=s.add(P_EMPTY,"spawn:start");sp.pos={-10,0,0};
  Entity& pl=s.add(P_EMPTY,"player");pl.pos={-10,0,0};Entity& en=s.add(P_EMPTY,"enemy1");en.pos={-4,0,3};Entity& c=s.add(P_SPHERE,"coin1");c.pos={-9,0,0.5f};
  s.buildSolids();printf("solids %zu\n",s.solids.size());
  NavGrid& n=navFor(s);printf("grid %dx%d\n",n.w,n.h);
  auto p=n.path(s,{-10,0,0},{10,0,0});printf("path %zu pts:",p.size());for(auto&q:p)printf(" (%.1f,%.1f)",q.x,q.z);printf("\n");
  printf("straight LOS blocked? %d\n",(int)!lineClear(s,{-10,0,0},{10,0,0}));
  FILE*f=fopen("/tmp/m.txt","w");fprintf(f,"goal collect coin 1 Pick the coin\ngoal reach exit Reach the exit\nlose caught 1.0\nlose time 60\n");fclose(f);
  Mission m;printf("load %d\n",(int)m.load("/tmp/m.txt"));
  Entity* P=s.find("player");for(int i=0;i<10;i++)m.update(s,*P,0.1f);printf("%s",m.progress().c_str());
  P->pos={-9,0,0};m.update(s,*P,0.1f);P->pos={10,0,0};m.update(s,*P,0.1f);printf("%sstate %d\n",m.progress().c_str(),m.state);
  m.saveProgress("/tmp/pg.txt");Mission m2;m2.load("/tmp/m.txt");printf("reload %d state %d\n",(int)m2.loadProgress("/tmp/pg.txt"),m2.state);
  Mission m3;m3.load("/tmp/m.txt");P->pos={-4.5f,0,3};Entity pp=*P;m3.update(s,pp,0.1f);printf("caught test state %d (%s)\n",m3.state,m3.reason.c_str());}
