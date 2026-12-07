// Animation authoring from code: a tiny text language + procedural generators + clip tools.
//   clip <name> dur=2 loop=1 [base=<anim>]
//   key <time> <bone> rot X Y Z [pos X Y Z] [ease=linear|smooth|in|out|step]
//   bone = role (hips, spine0, neck, head, uarmL ...) or exact node name. rot is degrees added to the base pose.
#include "model.h"
#include <sstream>
#include <algorithm>
#include <cmath>
namespace sk {
static int boneByName(const Model& M,const std::string& n){int r=M.roleNodeIdx(n);if(r>=0)return r;for(size_t i=0;i<M.nodeName.size();i++)if(M.nodeName[i]==n)return (int)i;return -1;}
static int easeOf(const std::string& s){if(s=="linear")return 0;if(s=="in")return 2;if(s=="out")return 3;if(s=="step")return 4;return 1;}
static void sortKeys(ClipDef& c){for(auto& kv:c.keys)std::sort(kv.second.begin(),kv.second.end(),[](const ClipKey& a,const ClipKey& b){return a.t<b.t;});}
int Model::clipFromScript(const std::string& src,std::string* err){
  std::istringstream in(src);std::string line;int ci=-1,ln=0,made=0;
  auto fail=[&](const std::string& m){if(err)*err="line "+std::to_string(ln)+": "+m;};
  while(std::getline(in,line)){ln++;size_t h=line.find('#');if(h!=std::string::npos)line.resize(h);std::istringstream s(line);std::string w;if(!(s>>w))continue;
    if(w=="clip"){std::string name;s>>name;if(name.empty()){fail("clip needs a name");return -1;}float dur=1.5f;bool loop=true;std::string base,t;
      while(s>>t){auto eq=t.find('=');if(eq==std::string::npos)continue;std::string k=t.substr(0,eq),v=t.substr(eq+1);if(k=="dur")dur=(float)std::atof(v.c_str());else if(k=="loop")loop=v!="0";else if(k=="base")base=v;}
      if(ci>=0){sortKeys(clips[ci]);bakeClip(ci);}
      ci=addClip(name,base);clips[ci].dur=std::max(0.1f,dur);clips[ci].loop=loop;made++;}
    else if(w=="key"){if(ci<0){fail("key before clip");return -1;}float t=0;std::string bone;if(!(s>>t>>bone)){fail("key <time> <bone> ...");return -1;}int nd=boneByName(*this,bone);if(nd<0){fail("unknown bone '"+bone+"'");return -1;}
      ClipKey k;k.t=std::max(0.f,std::min(t,clips[ci].dur));std::string tok;while(s>>tok){if(tok=="rot")s>>k.rot.x>>k.rot.y>>k.rot.z;else if(tok=="pos")s>>k.pos.x>>k.pos.y>>k.pos.z;else if(tok.rfind("ease=",0)==0)k.ease=easeOf(tok.substr(5));}
      auto& ks=clips[ci].keys[nd];bool rep=false;for(auto& e:ks)if(std::fabs(e.t-k.t)<1e-4f){e=k;rep=true;}if(!rep)ks.push_back(k);}
    else{fail("unknown command '"+w+"'");return -1;}}
  if(ci>=0){sortKeys(clips[ci]);bakeClip(ci);}return made?ci:-1;}
std::string Model::clipToScript(int ci) const{if(ci<0||ci>=(int)clips.size())return "";const ClipDef& c=clips[ci];std::ostringstream o;o<<"clip "<<c.name<<" dur="<<c.dur<<" loop="<<(c.loop?1:0);if(!c.base.empty())o<<" base="<<c.base;o<<"\n";
  static const char* en[]={"linear","smooth","in","out","step"};
  for(auto& kv:c.keys){std::string b=boneRole(kv.first);if(b.empty())b=nodeName[kv.first];for(auto& k:kv.second)o<<"key "<<k.t<<' '<<b<<" rot "<<k.rot.x<<' '<<k.rot.y<<' '<<k.rot.z<<" pos "<<k.pos.x<<' '<<k.pos.y<<' '<<k.pos.z<<" ease="<<en[std::max(0,std::min(4,k.ease))]<<"\n";}return o.str();}
// procedural presets: wave, nod, shake, breathe, bow, shrug, point
int Model::clipProcedural(const std::string& kind,const std::string& name,float dur){
  std::ostringstream o;auto K=[&](float f,const char* b,float x,float y,float z){o<<"key "<<f*dur<<' '<<b<<" rot "<<x<<' '<<y<<' '<<z<<" ease=smooth\n";};
  o<<"clip "<<name<<" dur="<<dur<<" loop="<<((kind=="bow"||kind=="point"||kind=="shrug")?0:1)<<"\n";
  if(kind=="wave"){K(0,"uparmR",0,0,0);K(0.15f,"uparmR",0,0,-100);K(0.15f,"loarmR",0,0,0);for(int i=0;i<4;i++){float f=0.2f+i*0.15f;K(f,"loarmR",0,0,i%2?-35:35);}K(1,"uparmR",0,0,0);K(1,"loarmR",0,0,0);}
  else if(kind=="nod"){K(0,"head",0,0,0);K(0.25f,"head",18,0,0);K(0.5f,"head",-4,0,0);K(0.75f,"head",12,0,0);K(1,"head",0,0,0);}
  else if(kind=="shake"){K(0,"head",0,0,0);K(0.2f,"head",0,-22,0);K(0.5f,"head",0,22,0);K(0.8f,"head",0,-18,0);K(1,"head",0,0,0);}
  else if(kind=="breathe"){K(0,"spine0",0,0,0);K(0.5f,"spine0",-2.5f,0,0);K(1,"spine0",0,0,0);K(0,"clavL",0,0,0);K(0.5f,"clavL",0,0,3);K(1,"clavL",0,0,0);K(0,"clavR",0,0,0);K(0.5f,"clavR",0,0,-3);K(1,"clavR",0,0,0);}
  else if(kind=="bow"){K(0,"spine0",0,0,0);K(0.4f,"spine0",38,0,0);K(0.4f,"head",12,0,0);K(0.7f,"spine0",38,0,0);K(0.7f,"head",12,0,0);K(1,"spine0",0,0,0);K(1,"head",0,0,0);}
  else if(kind=="shrug"){K(0,"clavL",0,0,0);K(0.3f,"clavL",0,0,-14);K(0.7f,"clavL",0,0,-14);K(1,"clavL",0,0,0);K(0,"clavR",0,0,0);K(0.3f,"clavR",0,0,14);K(0.7f,"clavR",0,0,14);K(1,"clavR",0,0,0);K(0.3f,"head",0,0,8);K(0.7f,"head",0,0,8);}
  else if(kind=="point"){K(0,"uparmR",0,0,0);K(0.3f,"uparmR",-70,0,-30);K(0.7f,"uparmR",-70,0,-30);K(1,"uparmR",0,0,0);}
  else return -1;
  return clipFromScript(o.str());}
int Model::clipMirror(int ci){if(ci<0||ci>=(int)clips.size())return -1;ClipDef c=clips[ci];c.name=uniqueClipName(c.name+"_mirror");c.keys.clear();
  for(auto& kv:clips[ci].keys){int m=mirrorNode(kv.first);auto ks=kv.second;bool side=m!=kv.first;for(auto& k:ks){k.rot.y=-k.rot.y;k.rot.z=-k.rot.z;k.pos.x=-k.pos.x;(void)side;}c.keys[m]=ks;}
  clips.push_back(c);rawData.resize(clips.size());bakeClip((int)clips.size()-1);return (int)clips.size()-1;}
int Model::clipReverse(int ci){if(ci<0||ci>=(int)clips.size())return -1;ClipDef c=clips[ci];c.name=uniqueClipName(c.name+"_rev");for(auto& kv:c.keys){for(auto& k:kv.second)k.t=c.dur-k.t;std::reverse(kv.second.begin(),kv.second.end());}
  clips.push_back(c);rawData.resize(clips.size());bakeClip((int)clips.size()-1);return (int)clips.size()-1;}
int Model::clipRetime(int ci,float factor){if(ci<0||ci>=(int)clips.size()||factor<=0.01f)return -1;ClipDef c=clips[ci];c.name=uniqueClipName(c.name+"_x"+std::to_string((int)(factor*100)));c.dur/=factor;for(auto& kv:c.keys)for(auto& k:kv.second)k.t/=factor;
  clips.push_back(c);rawData.resize(clips.size());bakeClip((int)clips.size()-1);return (int)clips.size()-1;}
int Model::clipLoopify(int ci){if(ci<0||ci>=(int)clips.size())return -1;ClipDef& c=clips[ci];if(c.raw)return -1;c.loop=true;for(auto& kv:c.keys){auto& ks=kv.second;if(ks.empty())continue;ClipKey f=ks.front();f.t=c.dur;if(ks.back().t<c.dur-1e-4f)ks.push_back(f);else{ks.back().rot=ks.front().rot;ks.back().pos=ks.front().pos;}ks.front().t=0;}
  bakeClip(ci);return ci;}
int Model::clipCrop(int ci,float t0,float t1){if(ci<0||ci>=(int)clips.size()||t1<=t0)return -1;ClipDef c=clips[ci];if(c.raw)return -1;c.name=uniqueClipName(c.name+"_crop");c.dur=t1-t0;c.keys.clear();
  for(auto& kv:clips[ci].keys){std::vector<ClipKey> out;Vec3 r,p;ClipKey a;a.t=0;clipEval(kv.second,t0,a.rot,a.pos);out.push_back(a);for(auto& k:kv.second)if(k.t>t0+1e-3f&&k.t<t1-1e-3f){ClipKey n=k;n.t-=t0;out.push_back(n);}ClipKey b;b.t=t1-t0;clipEval(kv.second,t1,b.rot,b.pos);out.push_back(b);c.keys[kv.first]=out;}
  clips.push_back(c);rawData.resize(clips.size());bakeClip((int)clips.size()-1);return (int)clips.size()-1;}
}
