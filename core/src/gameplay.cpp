#include "gameplay.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <queue>
#include <sstream>
namespace sk {
bool blockedAt(const Scene& s,float x,float z,float r){for(auto& b:s.solids){if(b.ymin>1.2f||b.ymax<0.3f)continue;
  // inv.m column-major: local = inv * (x,y,z); y term uses ground height so tall walls are what matter
  const float* iv=b.inv.m;float y=s.height(x,z);float lx=iv[0]*x+iv[4]*y+iv[8]*z+iv[12],lz=iv[2]*x+iv[6]*y+iv[10]*z+iv[14];
  if(std::fabs(lx)<0.5f+r/b.sx&&std::fabs(lz)<0.5f+r/b.sz)return true;}return false;}
bool lineClear(const Scene& s,Vec3 a,Vec3 b,float r){float dx=b.x-a.x,dz=b.z-a.z,d=std::sqrt(dx*dx+dz*dz);int n=std::max(1,(int)(d/0.25f));for(int i=1;i<n;i++){float t=(float)i/n;if(blockedAt(s,a.x+dx*t,a.z+dz*t,r))return false;}return true;}
void NavGrid::build(const Scene& s,float c,float margin,float agentR){cell=c;solidsN=s.solids.size();float mnx=-20,mxx=20,mnz=-20,mxz=20;bool any=false;
  for(auto& e:s.ents){if(e.prim==P_EMPTY&&e.name.rfind("spawn:",0)!=0&&e.name.rfind("zone:",0)!=0)continue;Vec3 p=e.pos;float rr=std::max(e.scale.x,e.scale.z)*0.5f;if(e.prim==P_TERRAIN||e.prim==P_PLANE)continue;
    if(!any){mnx=p.x-rr;mxx=p.x+rr;mnz=p.z-rr;mxz=p.z+rr;any=true;}else{mnx=std::min(mnx,p.x-rr);mxx=std::max(mxx,p.x+rr);mnz=std::min(mnz,p.z-rr);mxz=std::max(mxz,p.z+rr);}}
  mnx-=margin;mnz-=margin;mxx+=margin;mxz+=margin;mxx=std::min(mxx,mnx+160);mxz=std::min(mxz,mnz+160);x0=mnx;z0=mnz;w=std::max(1,(int)((mxx-mnx)/cell));h=std::max(1,(int)((mxz-mnz)/cell));blk.assign((size_t)w*h,0);
  for(int iz=0;iz<h;iz++)for(int ix=0;ix<w;ix++)blk[(size_t)iz*w+ix]=blockedAt(s,x0+(ix+0.5f)*cell,z0+(iz+0.5f)*cell,agentR)?1:0;}
std::vector<Vec3> NavGrid::path(const Scene& s,Vec3 from,Vec3 to) const{std::vector<Vec3> out;if(w<=0)return out;
  auto cx=[&](float x){return (int)std::floor((x-x0)/cell);};auto cz=[&](float z){return (int)std::floor((z-z0)/cell);};
  int sx=cx(from.x),sz=cz(from.z),gx=cx(to.x),gz=cz(to.z);sx=std::max(0,std::min(w-1,sx));sz=std::max(0,std::min(h-1,sz));gx=std::max(0,std::min(w-1,gx));gz=std::max(0,std::min(h-1,gz));
  auto nearestFree=[&](int& ix,int& iz){if(!blocked(ix,iz))return true;for(int r=1;r<6;r++)for(int dz=-r;dz<=r;dz++)for(int dx=-r;dx<=r;dx++)if(!blocked(ix+dx,iz+dz)){ix+=dx;iz+=dz;return true;}return false;};
  if(!nearestFree(sx,sz)||!nearestFree(gx,gz))return out;
  if(lineClear(s,from,to,0.35f)){out.push_back(to);return out;}
  std::vector<float> g((size_t)w*h,1e30f);std::vector<int> par((size_t)w*h,-1);typedef std::pair<float,int> Q;std::priority_queue<Q,std::vector<Q>,std::greater<Q>> pq;
  auto hf=[&](int ix,int iz){float dx=(float)std::abs(ix-gx),dz=(float)std::abs(iz-gz);return (dx+dz+(1.4142f-2.f)*std::min(dx,dz));};
  int si=sz*w+sx;g[si]=0;pq.push({hf(sx,sz),si});int goal=gz*w+gx;bool found=false;
  while(!pq.empty()){auto [f,i]=pq.top();pq.pop();if(i==goal){found=true;break;}int ix=i%w,iz=i/w;if(f>g[i]+hf(ix,iz)+1e-3f)continue;
    for(int dz=-1;dz<=1;dz++)for(int dx=-1;dx<=1;dx++){if(!dx&&!dz)continue;int nx=ix+dx,nz=iz+dz;if(blocked(nx,nz))continue;if(dx&&dz&&(blocked(ix+dx,iz)||blocked(ix,iz+dz)))continue;
      float ng=g[i]+((dx&&dz)?1.4142f:1.f);int ni=nz*w+nx;if(ng<g[ni]){g[ni]=ng;par[ni]=i;pq.push({ng+hf(nx,nz),ni});}}}
  if(!found)return out;std::vector<Vec3> raw;for(int i=goal;i>=0;i=par[i]){raw.push_back({x0+(i%w+0.5f)*cell,0,z0+(i/w+0.5f)*cell});if(i==si)break;}std::reverse(raw.begin(),raw.end());
  // string pulling: keep only corners that line of sight needs
  Vec3 cur=from;size_t i=0;while(i<raw.size()){size_t far=i;for(size_t j=raw.size();j-->i;){if(lineClear(s,cur,raw[j],0.35f)){far=j;break;}}out.push_back(raw[far]);cur=raw[far];i=far+1;}
  if(!out.empty()){out.back().x=to.x;out.back().z=to.z;}return out;}
NavGrid& navFor(const Scene& s){static std::vector<std::pair<const Scene*,NavGrid>> cache;for(auto& c:cache)if(c.first==&s){if(c.second.solidsN!=s.solids.size()||c.second.w==0)c.second.build(s);return c.second;}
  cache.push_back({&s,NavGrid()});cache.back().second.build(s);return cache.back().second;}
bool inZone(const Scene&,const Entity& z,Vec3 p){float c=std::cos(-z.rot.y*0.0174533f),sn=std::sin(-z.rot.y*0.0174533f);float dx=p.x-z.pos.x,dz=p.z-z.pos.z;float lx=dx*c-dz*sn,lz=dx*sn+dz*c;return std::fabs(lx)<=z.scale.x*0.5f&&std::fabs(lz)<=z.scale.z*0.5f&&std::fabs(p.y-z.pos.y)<=std::max(3.f,z.scale.y);}
Entity* findZone(Scene& s,const std::string& id){return s.find("zone:"+id);}Entity* findSpawn(Scene& s,const std::string& id){return s.find("spawn:"+id);}
// ---- missions ----
static std::string rest(std::istringstream& is){std::string r;std::getline(is,r);size_t i=r.find_first_not_of(' ');return i==std::string::npos?"":r.substr(i);}
bool Mission::load(const std::string& path){std::ifstream f(path);if(!f)return false;goals.clear();loses.clear();std::string line;
  while(std::getline(f,line)){if(line.empty()||line[0]=='#')continue;std::istringstream is(line);std::string k,t;is>>k>>t;
    if(k=="goal"){Goal g;if(t=="reach"){g.type=0;is>>g.id;g.text=rest(is);}else if(t=="collect"){g.type=1;is>>g.id>>g.n;g.text=rest(is);}else if(t=="survive"){g.type=2;is>>g.n;g.text=rest(is);}else if(t=="defeat"){g.type=3;is>>g.id;g.text=rest(is);}else continue;
      if(g.text.empty())g.text=t+" "+g.id;goals.push_back(g);}
    else if(k=="lose"){Lose l;if(t=="caught"){l.type=0;is>>l.v;}else if(t=="time"){l.type=1;is>>l.v;}else if(t=="fall"){l.type=2;is>>l.v;}else continue;loses.push_back(l);}}
  reset();return !goals.empty();}
void Mission::reset(){time=0;state=0;reason.clear();for(auto& g:goals){g.done=false;g.v=0;}}
void Mission::update(Scene& s,const Entity& p,float dt){if(state!=0)return;time+=dt;
  for(auto& g:goals){if(g.done)continue;
    if(g.type==0){Entity* z=findZone(s,g.id);if(z&&inZone(s,*z,p.pos))g.done=true;}
    else if(g.type==1){for(size_t i=0;i<s.ents.size();i++){Entity& e=s.ents[i];if(e.id==p.id||e.name.rfind(g.id,0)!=0)continue;float dx=e.pos.x-p.pos.x,dz=e.pos.z-p.pos.z;if(dx*dx+dz*dz<1.44f){g.v+=1;s.remove(e.id);break;}}if(g.v>=g.n)g.done=true;}
    else if(g.type==2){g.v=time;if(time>=g.n)g.done=true;}
    else if(g.type==3){bool any=false;for(auto& e:s.ents)if(e.name.rfind(g.id,0)==0){any=true;break;}if(!any)g.done=true;}}
  bool all=true;for(auto& g:goals)all=all&&g.done;if(all&&!goals.empty()){state=1;reason="all goals complete";return;}
  for(auto& l:loses){if(l.type==1&&time>=l.v){state=2;reason="time is up";return;}if(l.type==2&&p.pos.y<l.v){state=2;reason="fell";return;}
    if(l.type==0)for(auto& e:s.ents){if(e.name.rfind("enemy",0)!=0)continue;float dx=e.pos.x-p.pos.x,dz=e.pos.z-p.pos.z;if(dx*dx+dz*dz<l.v*l.v){state=2;reason="caught by "+e.name;return;}}}}
std::string Mission::progress() const{std::string r;char b[64];for(auto& g:goals){r+=g.done?"[x] ":"[ ] ";r+=g.text;if(g.type==1){std::snprintf(b,64," (%d/%d)",(int)g.v,(int)g.n);r+=b;}if(g.type==2&&!g.done){std::snprintf(b,64," (%ds)",(int)(g.n-g.v));r+=b;}r+="\n";}
  if(state==1)r+="MISSION COMPLETE\n";if(state==2)r+="MISSION FAILED: "+reason+"\n";return r;}
bool Mission::saveProgress(const std::string& path) const{std::ofstream f(path);if(!f)return false;f<<"SABAKPROGRESS 1\n"<<time<<' '<<state<<'\n';for(auto& g:goals)f<<(g.done?1:0)<<' '<<g.v<<'\n';return true;}
bool Mission::loadProgress(const std::string& path){std::ifstream f(path);std::string h;if(!f||!std::getline(f,h)||h.rfind("SABAKPROGRESS",0)!=0)return false;f>>time>>state;for(auto& g:goals){int d=0;f>>d>>g.v;g.done=d!=0;}return true;}
}
