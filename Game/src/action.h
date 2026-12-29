#pragma once
#include "physics.h"

// Keyed by the actual EDD/EMR pair, not by an index flattened across banks.
// PLD / PLW (0), enemy base (1), special (2), its paired player track (3),
// room RBJ (4), and split-body RBJ for stairs (5). See tools/actions.py.
namespace action {
struct Id {
 int family=-1,key=0,move=0;
 auto operator<=>(const Id&)const=default;
};
struct Track {
 int bones=0;
 bool split=false;
 vector<Frame> seq;
 const Frame& at(int k)const{return seq.at(clamp(k,0,int(seq.size())-1));}
 int count()const{return int(seq.size());}
};
inline map<Id,Track> tracks;
inline const Track& find(Id id){
 auto p=tracks.find(id);
 if(p==tracks.end())throw runtime_error("Missing ACT1 "+to_string(id.family)+"/"+to_string(id.key)+"/"+to_string(id.move));
 return p->second;
}
inline Id roomMotion(int room,int move){return {4,(room<<16)|1,move};}
// The enemy's EMD is selected by the SCD spawn instruction. Each variant
// uses its own mesh, face material pages and per-vertex lighting normals.
// Keep the TIM backing store alive while the render thread uses its spans.
struct Variant {int type=0,index=0,mode=0,initial=0;};
inline vector<Byte> variantStorage;
inline map<pair<int,int>,Variant> variants;
inline map<int,int> rootScale;
inline void loadVariants(){
 variantStorage=readAll(dataDir/"variants.pack");Read r{variantStorage};
 if(r.get<U>()!=0x31524156)throw runtime_error("variants.pack format");
 int count=unbounded(r.i(),1,1024);
 for(int i=0;i<count;i++){
  int token=r.i();
  if(token<0x10000||assets.models.contains(token))throw runtime_error("VAR1 model ID");
  assets.models[token].load(r,false);
 }
 lighting::normals(r,assets.models);
 ifstream info(dataDir/"variant-index.tsv");string line;getline(info,line);
 int token,type,idx,scale,bones;
 while(info>>token>>type>>idx>>scale>>bones){
  if(token!=0x10000+type*256+idx||bones!=int(assets.models.at(token).bones.size()))throw runtime_error("VAR1 skeleton");
  rootScale[token]=unbounded(scale,2048,8192);getline(info,line);
 }
 if(!info.eof()||int(rootScale.size())!=count)throw runtime_error("Incomplete VAR1 catalog");
 ifstream primitive(dataDir/"primitive-counts.tsv");
 int part,triangles,quads;size_t complete=0,expected=0;
 for(auto&[key,scale]:rootScale)expected+=assets.models.at(key).bones.size();
 while(primitive>>token>>part>>triangles>>quads){
  if(!rootScale.contains(token))throw runtime_error("Unknown EMD token");
  auto&b=assets.models.at(token).bones.at(part);
  if(b.originals>=0||triangles<0||triangles>4096||quads<0||quads>2048||
     triangles+quads*2!=int(b.face.size()))throw runtime_error("EMD primitive layout");
  b.originals=triangles;complete++;
 }
 if(!primitive.eof()||complete!=expected)throw runtime_error("Incomplete EMD primitive layout");
 ifstream rows(dataDir/"variants.tsv");int room,pc;Variant v;
 while(rows>>room>>pc>>v.type>>v.index>>v.mode>>v.initial)variants[{room,pc}]=v;
 if(!rows.eof()||variants.empty())throw runtime_error("Missing actor types");
}
inline void readTracks(Read&r,map<Id,Track>&destination,int key=0){
 if(r.get<U>()!=0x31544341)throw runtime_error("action.pack format");
 int count=unbounded(r.i(),1,16384);
 for(int i=0;i<count;++i){
  Id id{r.i(),r.i(),r.i()};if(key&&id.key!=key)throw runtime_error("Wrong ACT1 bank");
  auto [it,fresh]=destination.try_emplace(id);
  if(!fresh||id.family<0||id.family>6||id.move<0)throw runtime_error("ACT1 duplicate or invalid ID");
  auto&t=it->second;t.split=unbounded(r.i(),0,1)!=0;
  t.bones=unbounded(r.i(),1,int(size(Frame{}.rot)));
  if(t.split&&t.bones!=15)throw runtime_error("ACT1 legs");
  t.seq.resize(unbounded(r.i(),1,4096));
  for(auto&f:t.seq){
   f.origin.y=r.h();f.origin.x=r.h();f.origin.z=r.h();f.travel=r.pos();f.sequence=r.get<U>();
   for(int j=0;j<t.bones;j++)f.rot[j]={r.u()*(tau/4096.f),r.u()*(tau/4096.f),r.u()*(tau/4096.f)};
   if(t.split)for(auto&foot:f.feet)foot=r.pos()*.125f;
  }
 }
}
inline void load(){
 auto bytes=readAll(dataDir/"action.pack");Read r{bytes};
 tracks.clear();readTracks(r,tracks);
 if(!r.s.empty()||find({0,-1,5}).count()!=25||find(roomMotion(0x10d,0)).count()!=50)throw runtime_error("Incomplete ACT1");
 loadVariants();
}
inline Id gait(int room,int clip,int weapon){
 if(clip>=14){
  // SLUS-00923 Pl_wep_flg 8009CF78. Only the shotgun is in group 1 here.
  int group=clip>=18?12:(weapon==4||weapon==19)?4:0;
  Id id{5,room,group+((clip-14)&3)};
  // Jill retains her RE3 step set on the RE2 hall geometry. All true
  // RE3 flights take their own room bank as loaded by Rbj_set.
  if(!tracks.contains(id))id.key=0x101;
  return id;
 }
 if(clip==11)return {0,-1,0};
 return {0,weapon,clip>11?clip-1:clip};
}
}
