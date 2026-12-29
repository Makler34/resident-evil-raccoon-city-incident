#pragma once
#include "performer.h"

// Runtime-only catalogue. The campaign's enemy IDs occupy a different
// namespace. A pair of identical models still gets two distinct instances.
namespace lab {
constexpr int firstToken=2000000;
struct Spec {
 int token=0,game=0,em=0,variant=0,scale=4096;
 wstring name;
 int ai=0,life=0,maxLife=0,radius=0,bodyHeight=0,power=0,trigger=0;
 int idle,walk,run,attack,hold,hit,down,death,rise,pair;
 int walkSpeed,runSpeed,turn,wake,melee;
 bool zombie()const{return ai==16||ai==22;}
 bool flies()const{return em==0x21||(game==2?em==0x3a:ai==0x3e);}
 bool part()const{return game==2?em==0x2c:em==0x37||em==0x39||em==0x3b;}
 int weaponClass()const{return game==3?em:zombie()?16:em==32||em==33||em==37?em:52;}
 action::Id motion(int label)const{return {label/1000,token,label%1000};}
};
struct Bank {
 vector<Byte> bytes;
 vector<action::Id> movements;
 action::Id first{};
 float extent=0;
};
struct Incoming {
 int damage[3],part[3],count[3],bounds[6];
};
struct Attachment {int part,x,y,z,pitch,yaw,roll;};
inline bool excluded(int game,int em){
 switch((game<<8)|em){
 #include "practice_filter.inc"
 }
}
struct Catalogue {
 array<Attachment,32> holds{};
 map<tuple<int,int,int>,Incoming> incoming;
 map<int,Spec> specs;
 vector<int> groups[2];
 map<int,Bank> banks;
 fs::path directory;
 void open(){
  if(!specs.empty())return;
  directory=dataDir/"f2";
  ifstream f(directory/"index.tsv");string line;
  map<int,Spec> entries;
  while(getline(f,line)){
   if(line.empty())continue;
   istringstream row(line);Spec s;string title;
   if(!(row>>s.token>>s.game>>s.em>>s.variant>>s.scale)||row.get()!='\t')throw runtime_error("F2 catalogue syntax");
   if((s.game==2||s.game==3)&&s.em>=0&&s.em<256&&excluded(s.game,s.em))continue;
   getline(row,title,'\t');s.name=Details::decode(title);
   if(s.name.empty()||s.game<2||s.game>3||s.em<0||s.em>255||s.variant<0||s.variant>999||
      s.scale<1||s.scale>16384||s.token!=1000000*s.game+s.em*1000+s.variant||
      !entries.emplace(s.token,s).second)throw runtime_error("F2 catalogue entry");
  }
  ifstream stats(directory/"profile.tsv");
  set<pair<int,int>> keys;
  int game,em;
  while(stats>>game>>em){
   Spec p{};
   stats>>p.ai>>p.life>>p.maxLife>>p.radius>>p.bodyHeight>>p.power>>p.trigger
      >>p.idle>>p.walk>>p.run>>p.attack>>p.hold>>p.hit>>p.down>>p.death
      >>p.rise>>p.pair>>p.walkSpeed>>p.runSpeed>>p.turn>>p.wake>>p.melee;
   if(!stats||!keys.emplace(game,em).second||p.idle<1000||p.idle>=3000||
      p.radius>8192||p.bodyHeight>16384)throw runtime_error("F2 profile");
   if(game==2&&(em==35||em==42||em==43)){
    int phase=em==35?25000:20000;
    p.life-=phase;p.maxLife-=phase;
   }
   for(auto&[id,s]:entries)if(s.game==game&&s.em==em){
    p.game=game;p.em=em;p.variant=s.variant;p.token=id;p.scale=s.scale;p.name=s.name;s=p;
    // Scripted limbs do not specify an independent OBA envelope.
    if(s.radius<=0)s.radius=em==45?800:400;
    if(s.bodyHeight<=0)s.bodyHeight=em==37?1500:700;
    if(s.melee<=0)s.melee=s.radius+950;
   }
  }
  for(const auto&[id,s]:entries)if(!s.ai)throw runtime_error("Missing F2 profile");
  if(!f.eof()||entries.empty())throw runtime_error("F2 catalogue not installed");
  ifstream damage(directory/"weapon2.tsv");
  int target,form,item;
  while(damage>>target>>form>>item){
   Incoming t{};
   for(int&d:t.damage)damage>>d;
   for(int&p:t.part)damage>>p;
   for(int&c:t.count)damage>>c;
   for(int&y:t.bounds)damage>>y;
   if(!damage||!incoming.emplace(make_tuple(target,form,item),t).second)
    throw runtime_error("SLUS weapon pair table");
  }
  if(!damage.eof()||incoming.size()!=49*19)throw runtime_error("Incomplete SLUS weapon pair table");
  ifstream h(directory/"hold29.tsv");int n;
  for(int i=0;i<32;++i){
   auto&r=holds[i];
   if(!(h>>n>>r.part>>r.x>>r.y>>r.z>>r.pitch>>r.yaw>>r.roll)||n!=i||r.part<0||r.part>=15)
    throw runtime_error("SLUS attachment points");
  }
  specs=move(entries);
  for(auto&[id,s]:specs)groups[3-s.game].push_back(id);
 }
 const Spec& get(int token)const{return specs.at(token);}
 // Validate the entire record before registering it in the shared renderer.
 // The TIM data stays mapped in Bank::bytes, and only selected packs load.
 const Bank& load(int token){
  if(auto found=banks.find(token);found!=banks.end())return found->second;
  auto&spec=get(token);
  Bank bank;bank.bytes=readAll(directory/(to_string(token)+".pack"));
  Read r{bank.bytes};
  if(r.get<U>()!=0x31413246u)throw runtime_error("F2A1 signature");
  Read mesh{r.chunk()},light{r.chunk()};
  map<int,Model> models;
  auto&m=models[token];m.load(mesh,false);
  if(!mesh.s.empty())throw runtime_error("F2A1 geometry tail");
  lighting::normals(light,models);
  map<action::Id,action::Track> motions;
  action::readTracks(r,motions,token);
  if(!r.s.empty()||assets.models.contains(token))throw runtime_error("F2A1 tail or conflicting model");
  for(auto&[id,clip]:motions){
   if(action::tracks.contains(id))throw runtime_error("F2A1 conflicting motion");
   if(clip.bones==int(m.bones.size())&&id.family!=3)bank.movements.push_back(id);
  }
  if(bank.movements.empty())throw runtime_error("F2A1 no actor movements");
  for(int label:{spec.idle,spec.walk,spec.run,spec.attack,spec.hold,spec.hit,spec.down,spec.death,spec.rise,spec.pair})
   if(label>=0&&!motions.contains(spec.motion(label)))throw runtime_error("F2A1 profile/animation mismatch");
  bank.first=spec.motion(spec.idle);
  auto before=banks.emplace(token,move(bank));
  assets.models.merge(models);
  action::tracks.merge(motions);
  action::rootScale[token]=spec.scale;
  return before.first->second;
 }
};
inline Catalogue catalogue;
}
#include "bodyspace.h"
namespace lab {
struct Actor {
 Enemy body{}; BodySpace space;
 int invulnerable=0,attack=0,course=0,clock=0,wait=0;
 bool struck=false,blasted=false;
 int phase=0,move=-1,phaseClock=0,lastAim=0,blocked=0,stagger=0;
 int form=0,recover=0,power=0,stuck=0;
 int parent=-1,side=0,flying=0,gunTime=0,muzzle=-1,volley=0;
 int latch=-1;
 bool riding=false;
 float speedX=0,speedZ=0;
 bool attacking=false,hidden=false;
 float altitude=0;
 Pt destination{};
 const Spec& spec()const{return catalogue.get(body.type);}
};
// Slots are never reused inside a test. They exist only while this room
// branch lives. The RCS1 world and its fixed array remain byte compatible.
struct Room {
 map<int,Actor> actors;
 int next=enemyMax,tab=0,rows[3]{},motion=0,clock=0,preview=0,repeat=0;
 bool browser=false;
 int attached=-1,attachedTick=0,struggle=0,swarm=0;
 Pt attachOrigin{};
 wstring message;
 int count()const{return int(tab==2?actors.size():catalogue.groups[tab].size());}
 int& row(){return rows[tab];}
 int instance(int index)const{return index>=0&&index<int(actors.size())?std::next(actors.begin(),index)->first:-1;}
 int at(int index)const{
  if(index<0||index>=count())return -1;
  return tab==2?actors.at(instance(index)).body.type:catalogue.groups[tab].at(index);
 }
 int choice()const{return at(rows[tab]);}
};
}
