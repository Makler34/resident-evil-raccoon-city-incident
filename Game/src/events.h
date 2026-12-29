#pragma once
#include "details.h"
struct Door{int src,dst,pc,slot,floor;Zone area;int key,lock;V land;int level,yaw,cut;};
struct Trigger{int src,pc,slot,action,floor;Zone area;int item,amount,bit,object,flags;};
struct Spawn{int room,pc,slot,type,floor,x,y,z,yaw,bit;};
struct ActorKey{int slot=-1,type=0;V p{};float yaw=0;};
struct Shot{int room=0,cut=0;map<int,ActorKey> actors;};
struct Cue{int show;action::Id id;int hokan,frame,pitch,roll;};
struct Speech{int visit,tick,id;};
// R10D P7 +864 sets the launch point. P8 +1153 combines PLD 20
// root travel with world-space impulses. Keep the original integer
// rotation for each individual displacement, including Plc_rot at +1168.
inline void entranceMotion(ActorKey&j,int tick){
 V position{13729,-1000,-8500};int yaw=1984;
 const auto&track=action::find({0,-1,20});
 V last{};
 for(int i=0;i<track.count()&&4462+2*i<=tick;i++){
  if(i<20)position=position+V{22,i<5?-100.f:i<10?0.f:i<14?150.f:220.f,-98};
  if(i>=10&&i<14)yaw+=188;
  if(i+1==track.count())yaw-=1024;
  V root=track.at(i).travel;
  position=position+locomotion::mulQ(locomotion::bodyYaw(0,locomotion::rad(yaw)),root-last);
  last=root;
 }
 // P8 +1388 plays PLD 5 backwards as Jill gets up.
 if(tick>=4570)position.y-=30*min(14,1+(tick-4570)/2);
 j.p=position;j.yaw=locomotion::rad(yaw);
}
struct Data {
 vector<Trigger> triggers;vector<Door> doors;vector<Spawn> spawns;
 map<int,map<int,Shot>> shots;
 vector<Speech> events;
 map<pair<int,int>,map<int,Cue>> cues,escape;
 void load(){
  action::load();
  ifstream door(dataDir/"doors.tsv"),trigger(dataDir/"triggers.tsv"),spawn(dataDir/"spawns.tsv"),keys(dataDir/"cutscenes.tsv"),voice(dataDir/"voice"/"events.tsv");
  auto poly=[](istream&f,Zone&z){for(auto&a:z.a)f>>a.x>>a.z;};
  Door d{};
  while(door>>d.src>>d.dst>>d.pc>>d.slot>>d.floor){
   poly(door,d.area);if(!(door>>d.key>>d.lock>>d.land.x>>d.land.y>>d.land.z>>d.level>>d.yaw>>d.cut))throw runtime_error("Door data");
   if(assets.rooms.contains(d.dst)&&assets.rooms.contains(d.src)&&d.cut<int(assets.rooms.at(d.dst).pics.size()))doors.push_back(d);
  }
  Trigger t{};
  while(trigger>>t.src>>t.pc>>t.slot>>t.action>>t.floor){
   poly(trigger,t.area);if(!(trigger>>t.item>>t.amount>>t.bit>>t.object>>t.flags))throw runtime_error("Action data");
   if(t.action==2&&(t.bit<0||t.bit>=256||t.item<0||t.item>=int(size(items))))throw runtime_error("Item data");
   if(t.src==0x101&&t.pc==258){
    // R101+280 proc15 explicitly invokes the item registered at +258, which has no polygon.
    t.floor=1;t.area.a[0]={-26660,0,-11340};t.area.a[1]={-24660,0,-11340};t.area.a[2]={-24660,0,-9540};t.area.a[3]={-26660,0,-9540};
   }
   triggers.push_back(t);
  }
  Spawn s{};
  while(spawn>>s.room>>s.pc>>s.slot>>s.type>>s.floor>>s.x>>s.y>>s.z>>s.yaw>>s.bit)spawns.push_back(s);
  int visit,tick,room,cut,yaw;ActorKey k{};
  while(keys>>visit>>tick>>room>>cut>>k.slot>>k.type>>k.p.x>>k.p.y>>k.p.z>>yaw){
   k.yaw=locomotion::rad(yaw);auto&v=shots[visit][tick];v.room=room;v.cut=cut;v.actors[k.slot]=k;
  }
  Speech cue{};while(voice>>cue.visit>>cue.tick>>cue.id)events.push_back(cue);
  ifstream timeline(dataDir/"cues.tsv");int slot;Cue pose{};
  while(timeline>>visit>>tick>>slot>>pose.show>>pose.id.family>>pose.id.key>>pose.id.move>>pose.hokan>>pose.frame>>pose.pitch>>pose.roll){
   if(pose.show&&(pose.id.family<0||pose.frame<0||pose.frame>=action::find(pose.id).count()))throw runtime_error("Scene motion key");
   if(!cues[{visit,tick}].emplace(slot,pose).second)throw runtime_error("Duplicate scene actor");
  }
  if(!timeline.eof()||cues.empty())throw runtime_error("Missing scene movement table");
  ifstream branch(dataDir/"escape.tsv");int mode;
  while(branch>>visit>>tick>>slot>>pose.show>>pose.id.family>>pose.id.key>>pose.id.move>>pose.hokan>>pose.frame>>pose.pitch>>pose.roll>>mode){
   if(visit!=16||mode<0||mode>2||pose.show&&(pose.frame<0||pose.frame>=action::find(pose.id).count()))throw runtime_error("Courtyard motion key");
   if(!escape[{mode,tick}].emplace(slot,pose).second)throw runtime_error("Duplicate courtyard actor");
  }
  if(!branch.eof()||escape.empty())throw runtime_error("Missing courtyard motion table");
  details.load();
  if(triggers.empty()||doors.empty()||spawns.empty()||shots.empty()||events.empty())throw runtime_error("Missing scene tables");
 }
 const Trigger* trigger(int room,int pc)const{for(auto&t:triggers)if(t.src==room&&t.pc==pc)return &t;return nullptr;}
 Shot at(int visit,int tick)const{
  auto&bank=shots.at(visit);auto high=bank.upper_bound(tick);
  if(high==bank.begin())return high->second;
  auto low=prev(high);Shot shot=low->second;
  // R10D proc11 +1620 calls proc22, Work_set / Pos_set / Dir_set at
  // +2790+24*slot and Sce_em_reset at +2910+2*slot. This happens between
  // sparse position keys, before the next walking key is available.
  if(visit==0&&tick>=5632&&tick<5640){
   constexpr int pos[][3]={{-12551,-9282,975},{-12328,-7612,1159},{-9912,-9401,1087},{-9552,-6826,1111},{-11162,-8654,1063}};
   for(int i=0;i<5;i++){
    auto p=pos[i];shot.actors[i]={i,30,{float(p[0]),0,float(p[1])},locomotion::rad(p[2])};
   }
  }
  // The cut request at R10D +1748 is still using the overhead camera
  // until proc34 +3750 and proc36 +3958 move the actors and hide 5..7.
  if(visit==0&&tick>=6224&&tick<6244)shot.cut=7;
  if(visit==0&&tick>=6244&&tick<6252){
   constexpr int pos[][3]={{-13674,-13310,1919},{-13418,-11963,1807},{-13105,-14222,2231},{-12133,-13980,1993},{-12462,-12745,2129}};
   for(int i=0;i<5;i++){
    auto p=pos[i];shot.actors[i]={i,30,{float(p[0]),0,float(p[1])},locomotion::rad(p[2])};
   }
  }
  if(visit==13&&tick>=54530)shot.cut=3;
  const bool flight=visit==0&&tick>=4440&&tick<=4752;
  if(flight)entranceMotion(shot.actors.at(-1),tick);
  if(high==bank.end()||high->first-low->first>12||high->second.cut!=shot.cut)return shot;
  float t=float(tick-low->first)/(high->first-low->first);
  for(auto&[id,a]:shot.actors){
   if(flight&&id==-1)continue;
   auto next=high->second.actors.find(id);if(next==high->second.actors.end())continue;
   auto&b=next->second;if(a.type!=b.type||dot(b.p-a.p,b.p-a.p)>1500*1500)continue;
   a.p=a.p*(1-t)+b.p*t;a.yaw+=wrap(b.yaw-a.yaw)*t;
  }
  return shot;
 }
};
inline Data dataSet;

inline int actorModel(int type){
 switch(type){
  case 0:return 0;case 16:return 1;case 52:return 2;case 84:return 3;case 83:return 4;
  case 88:return 5;case 30:return 6;case 28:return 7;case 17:return 8;case 20:return 9;case 21:return 10;
  case 32:return 11;case 89:return 12;case 45:return 13;case 29:return assets.models.contains(14)?14:6;case 31:return assets.models.contains(15)?15:6;
  default:return -1;
 }
}
inline action::Variant enemyData(const Enemy&e){
 auto p=action::variants.find({e.room,e.pc});
 if(p==action::variants.end()||p->second.type!=e.type)return {};
 return p->second;
}
inline int enemyModel(const Enemy&e){
 auto v=enemyData(e);
 const int idx=v.type==30&&v.index==10?e.phase&7:v.index;
 int token=0x10000+e.type*256+idx;
 return v.type&&assets.models.contains(token)?token:actorModel(e.type);
}
// U.S. Hard route samples. Physical slots can be registered more than once.
// Select the active branch on first entry. Bodies and wounded survivors persist.
inline int spawnHP(int room,int slot){
 if(slot<0)return 200;
 static const map<int,vector<int>> hp={
  {0x10d,{60,85,94,105,92,93,90,105,250,250,250,250,250,250}},
  {0x102,{0,85}}, // R102 return from R103, SLUS-00923 Jill Hard. Slot 0 never participates in combat.
  {0x103,{58,50,105,58,90,60,90}},{0x104,{85,89,94,65,65}},
  {0x106,{50,65,138,60,0,80,105}},{0x105,{0,80,46,90}},{0x107,{50}},
  {0x108,{89,50,93,89,85,90,80,46}},{0x109,{0,129,69}},{0x110,{200,900}}
 };
 auto it=hp.find(room);if(it!=hp.end()&&size_t(slot)<it->second.size())return it->second[slot];return 200;
}
inline bool activeSpawn(const World&w,const Spawn&s,int from){
 int pc=s.pc;
 switch(s.room){
  case 0x10d:return pc>=312&&pc<=624;
  case 0x101:return pc==516;
  case 0x102:
   // P7 +176, +180 and +270. The individual death flags must survive a revisit.
   return w.flags[3][74]&&((pc==180&&s.slot==0&&!w.flags[5][112])||
                            (pc==270&&s.slot==1&&!w.flags[5][113]));
  case 0x103:{
   bool sideEntrance=w.jill.cut!=0&&w.jill.cut!=1;
   bool alarm=!w.flags[3][74]&&(!w.flags[5][13]||!w.flags[5][106])&&sideEntrance;
   bool prone=!w.flags[3][6]&&!w.flags[3][74]&&!alarm;
   if(s.slot==2||s.slot==3)return w.flags[3][5]?pc==2892||pc==2916:pc==2796||pc==2842;
   if(s.slot==5)return prone?pc==2974:pc==3024;
   return true;
  }
  case 0x104:return w.flags[3][27]?pc>=374:pc<=338;
  case 0x105:return (w.flags[3][0]||w.flags[3][71])?pc>=458:pc<=260;
  case 0x106:return w.flags[3][72]?pc<=658:from==0x105?pc>=848:pc>=684&&pc<=822;
  case 0x107:return pc==664||pc==688;
  case 0x108:return w.flags[3][37]?pc>=1100:pc<=1024;
  case 0x109:return pc==628||pc==(w.flags[3][29]?724:688);
  case 0x110:return pc==62||pc==88;
  default:return false;
 }
}
inline void spawnActors(World&w,int from){
 for(auto&s:dataSet.spawns){
  if(s.room!=w.jill.room||!activeSpawn(w,s,from))continue;
  bool known=false;
  for(int i=0;i<w.enemyCount;i++){
   auto&e=w.enemies[i];if(e.room==s.room&&e.slot==s.slot){
    if(s.room==0x109&&s.slot==2&&e.pc==688&&s.pc==724&&e.key==s.bit&&e.type==32){
     // R109 proc 7. After 3.29 the alternative record replaces the
     // barricade entry. It is still bit 70, including wounds or death.
     e.pc=s.pc;
     if(e.alive()){
      e.p={float(s.x),float(s.z)};e.y=float(s.y);e.yaw=locomotion::rad(s.yaw);
      e.state=e.age=e.delay=0;
     }
    }
    if((s.room==0x104||s.room==0x105)&&e.type==s.type&&e.key==s.bit){
     // P2 +374...470 declares a second layout after 3.27. An existing
     // casualty or a wounded actor must keep its state on re-entry.
     if(s.room==0x104&&e.pc!=s.pc&&e.hp==e.startHP&&e.alive()){
      constexpr int life[]={94,94,65,58,60},stagger[]={24,17,16,26,25};
      if(s.slot>=0&&s.slot<5){
       e.hp=e.startHP=life[s.slot];e.phase=(e.phase&7)|((stagger[s.slot]+1)<<8);
       e.p={float(s.x),float(s.z)};e.y=float(s.y);e.yaw=locomotion::rad(s.yaw);
       e.state=e.age=e.delay=0;
      }
     }
     e.pc=s.pc;
    }
    if(s.room==0x103&&e.pc!=s.pc&&e.alive()){
     e.pc=s.pc;e.state=e.age=e.delay=0;
     e.p={float(s.x),float(s.z)};e.y=float(s.y);e.yaw=locomotion::rad(s.yaw);
    }
    known=true;break;
   }
  }
  if(known)continue;
  if(w.enemyCount==enemyMax)throw runtime_error("Too many actors");
  auto&e=w.enemies[w.enemyCount++];
  e.room=s.room;e.slot=s.slot;e.pc=s.pc;e.type=s.type;e.key=s.bit;
  e.p={float(s.x),float(s.z)};e.y=float(s.y);e.yaw=locomotion::rad(s.yaw);
  if(s.room==0x109&&s.type==32){
   // The two records of slot 2 share their Life after first allocation.
   constexpr int hard[]={129,93,81,69,129,81,69,93,81,69,69,81,69,93,69,81};
   auto roll=w.random();
   e.hp=e.startHP=hard[(roll>>(w.random()&3))&15];
  }else e.hp=e.startHP=spawnHP(s.room,s.slot);
  if(s.room==0x102){
   // Static victim uses an authored ground pose, never the dynamic fall resolver.
   if(e.streetWoman())e.state=7;
   else if(s.pc==270)e.delay=60+int(w.random()&255); // Em10_mv00, type 0060
  }
  if(e.zombie()&&s.slot>=0&&s.slot<8){
   // Observed Hard spawns, including the stagger counter from em16.c.
   static const map<int,array<int,8>> threshold={
    {0x104,{25,22,18,29,26}}, {0x106,{17,21,24,19,0,30,23}},
    {0x108,{29,31,22,24,31,17,24,26}}
   };
   if(auto u=threshold.find(s.room);u!=threshold.end())e.phase=(u->second[s.slot]+1)<<8;
  }
  // Only random-appearance EM16 slots take a draw for the cosmetic choice.
  if(e.type==30&&enemyData(e).index==10)e.phase|=int(w.random()&7);
 }
}
inline bool nearZone(const Person&h,const Zone&zone,int floor,bool ahead=true){
 float y=locomotion::ground(0,h.room,h.p,h.y);
 if(floor!=128&&floor!=255&&int(-y/1800)!=floor)return false;
 Pt q=ahead?pointAt(h.p,h.yaw,620):h.p;return zone.hit({q.x,y,q.z});
}
inline bool isSaveRoom(int room){return room==0x100||room==0x10c;}
inline bool available(const World&w,const Trigger&t){
 if(t.action!=2||t.src!=w.jill.room)return false;
 if(t.item==164)return true;
 if(w.taken[t.bit])return false;
 if(t.src==0x101&&t.pc>=930)return false; // trailer, lockpick needed
 if(t.src==0x100&&t.pc==428)return false;
 if(t.src==0x103&&t.pc==246&&!w.flags[3][7])return false;
 if(t.src==0x104&&(t.item==4||t.item==65)&&!w.flags[3][27])return false;
 if(t.src==0x107&&!w.flags[3][0])return false;
 if(t.src==0x110&&(!w.nemesis||w.nemesis==2))return false;
 if(t.item>=133&&!fieldDocument(t.item)&&w.readFile[t.item])return false;
 return true;
}
inline bool hitAt(const World&w,int pc,bool ahead=true){
 auto&t=w.jill;auto p=dataSet.trigger(t.room,pc);return p&&nearZone(t,p->area,p->floor,ahead);
}
inline int themeSession(int room,int choice){
 if(isSaveRoom(room))return choice?4:3;
 return room==Hall?0:-1;
}
