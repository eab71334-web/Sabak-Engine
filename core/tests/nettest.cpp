#include "net.h"
#include <cstdio>
#include <unistd.h>
using namespace sk;
int main(){Scene A,B,C;for(Scene* s:{&A,&B,&C}){s->add(P_EMPTY,"p1");s->add(P_EMPTY,"p2");s->add(P_EMPTY,"p3");}
  Net h,c1,c2;h.host(47790,"host");h.own("p1");std::string ip;printf("discover %d %s\n",(int)c1.discover(ip,1.0f,47790),ip.c_str());
  // discovery answered only when the host runs update; do it in a loop below
  c1.join("127.0.0.1",47790,"c1");c1.own("p2");c2.join("127.0.0.1",47790,"c2");c2.own("p3");
  for(int i=0;i<100;i++){A.find("p1")->pos.x=i*0.1f;B.find("p2")->pos.z=-i*0.2f;C.find("p3")->pos.y=i*0.05f;h.update(A,0.02f);c1.update(B,0.02f);c2.update(C,0.02f);usleep(2000);}
  printf("peers %d\nHost sees p2.z=%.1f p3.y=%.1f\nClient1 sees p1.x=%.1f p3.y=%.1f\nClient2 sees p1.x=%.1f p2.z=%.1f\n",h.peers(),A.find("p2")->pos.z,A.find("p3")->pos.y,B.find("p1")->pos.x,B.find("p3")->pos.y,C.find("p1")->pos.x,C.find("p2")->pos.z);}
