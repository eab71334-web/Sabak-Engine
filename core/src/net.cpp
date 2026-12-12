#include "net.h"
#include <cstdio>
#include <cstring>
#include <sstream>
#include <algorithm>
#if defined(_WIN32)
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
#endif
namespace sk {
static unsigned long long key(unsigned ip,unsigned short p){return ((unsigned long long)ip<<16)|p;}
bool Net::host(unsigned short port,const std::string& n){close();fd_=socket(AF_INET,SOCK_DGRAM,0);if(fd_<0)return false;int one=1;setsockopt(fd_,SOL_SOCKET,SO_REUSEADDR,&one,sizeof one);setsockopt(fd_,SOL_SOCKET,SO_BROADCAST,&one,sizeof one);
  sockaddr_in a{};a.sin_family=AF_INET;a.sin_addr.s_addr=htonl(INADDR_ANY);a.sin_port=htons(port);if(bind(fd_,(sockaddr*)&a,sizeof a)<0){close();return false;}
  fcntl(fd_,F_SETFL,fcntl(fd_,F_GETFL,0)|O_NONBLOCK);host_=true;port_=port;me_=n;peers_.clear();return true;}
bool Net::join(const std::string& ip,unsigned short port,const std::string& n){close();fd_=socket(AF_INET,SOCK_DGRAM,0);if(fd_<0)return false;sockaddr_in a{};a.sin_family=AF_INET;a.sin_addr.s_addr=htonl(INADDR_ANY);a.sin_port=0;if(bind(fd_,(sockaddr*)&a,sizeof a)<0){close();return false;}
  fcntl(fd_,F_SETFL,fcntl(fd_,F_GETFL,0)|O_NONBLOCK);in_addr ia{};if(inet_pton(AF_INET,ip.c_str(),&ia)!=1){close();return false;}hostIp_=ia.s_addr;hostPort_=port;host_=false;me_=n;sendTo(hostIp_,hostPort_,"H|"+n);return true;}
bool Net::discover(std::string& out,float timeout,unsigned short port){int f=socket(AF_INET,SOCK_DGRAM,0);if(f<0)return false;int one=1;setsockopt(f,SOL_SOCKET,SO_BROADCAST,&one,sizeof one);sockaddr_in a{};a.sin_family=AF_INET;a.sin_addr.s_addr=htonl(INADDR_ANY);bind(f,(sockaddr*)&a,sizeof a);
  sockaddr_in b{};b.sin_family=AF_INET;b.sin_port=htons(port);b.sin_addr.s_addr=htonl(INADDR_BROADCAST);const char* m="D|";sendto(f,m,2,0,(sockaddr*)&b,sizeof b);
  sockaddr_in lo=b;lo.sin_addr.s_addr=htonl(INADDR_LOOPBACK);sendto(f,m,2,0,(sockaddr*)&lo,sizeof lo);   // same device (tests)
  fd_set rs;FD_ZERO(&rs);FD_SET(f,&rs);timeval tv{(long)timeout,(long)((timeout-(long)timeout)*1e6)};bool ok=false;
  if(select(f+1,&rs,nullptr,nullptr,&tv)>0){char buf[64];sockaddr_in from{};socklen_t l=sizeof from;int n=(int)recvfrom(f,buf,sizeof buf,0,(sockaddr*)&from,&l);if(n>=2&&buf[0]=='A'){char ip[32];inet_ntop(AF_INET,&from.sin_addr,ip,sizeof ip);out=ip;ok=true;}}
  ::close(f);return ok;}
void Net::close(){if(fd_>=0)::close(fd_);fd_=-1;host_=false;peers_.clear();remoteNames.clear();owned_.clear();}
void Net::sendTo(unsigned ip,unsigned short port,const std::string& m){if(fd_<0)return;sockaddr_in a{};a.sin_family=AF_INET;a.sin_addr.s_addr=ip;a.sin_port=htons(port);sendto(fd_,m.data(),m.size(),0,(sockaddr*)&a,sizeof a);}
void Net::update(Scene& s,float dt){if(fd_<0)return;t_+=dt;sendT_+=dt;
  char buf[2048];sockaddr_in from{};
  for(;;){socklen_t l=sizeof from;int n=(int)recvfrom(fd_,buf,sizeof buf-1,0,(sockaddr*)&from,&l);if(n<=0)break;buf[n]=0;std::string m(buf,n);unsigned ip=from.sin_addr.s_addr;unsigned short pt=ntohs(from.sin_port);
    if(m.rfind("D|",0)==0){if(host_)sendTo(ip,pt,"A|"+me_);continue;}
    if(m.rfind("H|",0)==0&&host_){NetPeer& p=peers_[key(ip,pt)];p.ip=ip;p.port=pt;p.name=m.substr(2);p.lastSeen=t_;continue;}
    if(m.rfind("S|",0)==0){if(host_){auto it=peers_.find(key(ip,pt));if(it==peers_.end())continue;it->second.lastSeen=t_;
        for(auto& kv:peers_)if(kv.first!=key(ip,pt))sendTo(kv.second.ip,kv.second.port,m);}   // relay to the other clients
      std::istringstream is(m.substr(2));std::string line;while(std::getline(is,line)){std::vector<std::string> f;std::stringstream ls(line);std::string x;while(std::getline(ls,x,'|'))f.push_back(x);if(f.size()<8)continue;
        if(std::find(owned_.begin(),owned_.end(),f[0])!=owned_.end())continue;Entity* e=s.find(f[0]);if(!e)continue;
        e->pos={(float)atof(f[1].c_str()),(float)atof(f[2].c_str()),(float)atof(f[3].c_str())};e->rot.y=(float)atof(f[4].c_str());e->anim=f[5];e->animParam=(float)atof(f[6].c_str());e->animSpeed=(float)atof(f[7].c_str());
        if(std::find(remoteNames.begin(),remoteNames.end(),f[0])==remoteNames.end())remoteNames.push_back(f[0]);}}}
  if(sendT_>=0.05f&&!owned_.empty()){sendT_=0;std::string m="S|";char b[256];for(auto& nm:owned_){Entity* e=s.find(nm);if(!e)continue;
      std::snprintf(b,sizeof b,"%s|%.3f|%.3f|%.3f|%.1f|%s|%.3f|%.2f\n",nm.c_str(),e->pos.x,e->pos.y,e->pos.z,e->rot.y,e->anim.empty()?"idle":e->anim.c_str(),e->animParam,e->animSpeed);m+=b;}
    if(host_){for(auto it=peers_.begin();it!=peers_.end();){if(t_-it->second.lastSeen>5.f)it=peers_.erase(it);else{sendTo(it->second.ip,it->second.port,m);++it;}}}
    else sendTo(hostIp_,hostPort_,m);}
  if(!host_&&t_-sendT_>1.f)sendTo(hostIp_,hostPort_,"H|"+me_);}   // keep-alive
}
