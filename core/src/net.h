// Sabak Core - LAN multiplayer over UDP (no internet servers). One host + several clients on the same Wi-Fi.
// Each peer "owns" some entities (its player) and sends their transform ~20 times/s; the host relays everything to everybody.
// Entities are matched by name, so every device loads the same level file.
#pragma once
#include <string>
#include <vector>
#include <map>
#include "scene.h"
namespace sk {
struct NetPeer{unsigned ip=0;unsigned short port=0;float lastSeen=0;std::string name;};
class Net {
public:
  ~Net(){close();}
  bool host(unsigned short port=47777,const std::string& myName="host");            // start hosting (also answers discovery)
  bool join(const std::string& hostIp,unsigned short port=47777,const std::string& myName="guest");
  bool discover(std::string& hostIpOut,float timeoutSec=1.5f,unsigned short port=47777);   // look for a host on the LAN
  void close();bool active() const{return fd_>=0;} bool isHost() const{return host_;}
  void own(const std::string& entityName){owned_.push_back(entityName);}             // entities this device controls
  void update(Scene& s,float dt);                                                    // send owned, receive and apply others
  int peers() const{return (int)peers_.size();}
  std::vector<std::string> remoteNames;                                              // entities driven by other devices
private:
  int fd_=-1;bool host_=false;unsigned hostIp_=0;unsigned short hostPort_=0,port_=0;std::string me_;float t_=0,sendT_=0;std::vector<std::string> owned_;std::map<unsigned long long,NetPeer> peers_;
  void sendTo(unsigned ip,unsigned short port,const std::string& msg);
};
}
