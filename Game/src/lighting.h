#pragma once
// Lights are selected once per model, in world space. RDT zone order and
// fixed-point attenuation follow Get_light_cut / Set_light (SLUS-00923).
namespace lighting {
struct Source{int mode;V color,pos;int range;};
struct Zone{
 int x,z,w,d,mag;
 Source s[3];V ambient;
 bool contains(V v)const{return v.x>=x&&v.x<x+w&&v.z>=z&&v.z<z+d;}
};
struct Environment{
 V ambient{1,1,1},dir[3]{},color[3]{};
 V level(V n)const{
  V c=ambient;
  for(int j=0;j<3;j++)c=c+color[j]*max(0.f,dot(n,dir[j]));
  return {min(c.x,255.f/128),min(c.y,255.f/128),min(c.z,255.f/128)};
 }
};
inline map<pair<int,int>,vector<Zone>> rooms;
inline Environment select(const Pic&pic,V v){
 auto k=rooms.find({pic.physical,pic.cut});
 if(k==rooms.end()||k->second.empty())return {};
 auto&zones=k->second;
 auto&z=*find_if(zones.begin(),prev(zones.end()),[v](auto&zone){return zone.contains(v);});
 Environment e;
 e.ambient=z.ambient*(1.f/256);
 auto shr=[](float x){return floorf(x*(1.f/16));};
 for(int j=0;j<3;j++){
  const auto&s=z.s[j];V delta=s.pos,col=s.color;
  if(s.mode==0){
   auto p=v-s.pos;
   delta={shr(p.x),shr(p.y),shr(p.z)};
   int r=s.range>>4,dist=int(sqrtf(delta.x*delta.x+delta.z*delta.z));
   auto reduce=[r,dist](float c){return r?float(int(c)*max(0,r-dist)/r):0.f;};
   col={reduce(col.x),reduce(col.y),reduce(col.z)};
  }
  e.dir[j]=unit(delta)*float(-z.mag);e.color[j]=col*(1.f/256);
 }
 return e;
}
inline void normals(Read&r,map<int,Model>&models){
 int n=unbounded(r.i(),1,1024);
 while(n--){
  int token=r.i();auto&m=models.at(token);
  if(r.i()!=int(m.bones.size()))throw runtime_error("Lighting skeleton");
  for(auto&b:m.bones){
   if(r.i()!=int(b.vert.size()))throw runtime_error("Lighting vertex count");
   b.normals.resize(b.vert.size());
   for(auto&v:b.normals)v=r.pos()*(1.f/4096);
  }
 }
 if(!r.s.empty())throw runtime_error("Lighting tail");
}
inline void load(map<int,Model>&models,map<int,Model>&objects){
 auto bytes=readAll(dataDir/"lighting.pack");Read r{bytes};
 if(r.get<U>()!=0x3154494c)throw runtime_error("Lighting format");
 int n=unbounded(r.i(),1,256);rooms.clear();
 auto color=[&](){return V{float(r.b()),float(r.b()),float(r.b())};};
 while(n--){
  int room=r.i(),count=unbounded(r.i(),1,256);
  for(int c=0;c<count;c++){
   int size=unbounded(r.i(),0,64);auto&z=rooms[{room,c}];z.resize(size);
   for(auto&l:z){
    l.x=int(r.h());l.z=int(r.h());l.w=r.u();l.d=r.u();l.mag=r.b();
    for(auto&s:l.s)s.mode=r.b();
    for(auto&s:l.s)s.color=color();
    l.ambient=color();
    for(auto&s:l.s)s.pos=r.pos();
    for(auto&s:l.s)s.range=r.u();
   }
  }
 }
 normals(r,models);
 auto props=readAll(dataDir/"prop-light.pack");Read p{props};
 if(p.get<U>()!=0x314d524e)throw runtime_error("Object lighting format");
 normals(p,objects);
}
}
