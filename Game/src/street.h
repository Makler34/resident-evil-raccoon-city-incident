// R103 P12..P17. All ages are active simulation steps, not rendered frames.
// SLUS-00923 t52536/7 is the trigger itself (slot 0 still on key 17).
struct StreetPose { action::Id id; int key,fade; };
static constexpr StreetPose streetWomanPose(int age){
 if(age<20)return {{2,28,0},17+age,0};
 if(age<62)return {{4,0x10300fc,2},(age-20)%34,7};
 return {{4,0x10300fc,1},(age-62)%20,7};
}
static constexpr StreetPose streetWalkerPose(int slot,int age,int idleKey=0){
 if(slot==4&&age<110)return {{2,30,0},age<100?0:idleKey+age-100,age<100?0:31};
 if(slot==4)return {{1,30,5},(age-110)%62,31};
 if(age<0)return {{2,30,0},0,0};
 return {{1,30,3},age%54,31};
}
// Spd_get + Add_speedXZ. EMR travel is cumulative within one pass.
// Start each new pass from zero, including the first key's displacement.
static Pt streetMotion(const Enemy&e,StreetPose pose,bool handoff=false){
 const auto&track=action::find(pose.id);
 auto step=track.at(pose.key).travel;
 if(pose.key)step=step-track.at(pose.key-1).travel;
 // The return to 1.2.1.0 uses the current key once at close-walk
 // speed, before the next decision (Em10_mv02, RE3).
 if(handoff)step.x+=int(step.x)*3/10+3;
 auto v=locomotion::mulQ(locomotion::bodyYaw(0,e.yaw),step);
 Pt next{e.p.x+v.x,e.p.z+v.z};
 return locomotion::collision3(e.p,next,e.room,e.y,{},500,0x4000).p;
}
void streetRun(Enemy&e,int age){
 e.age=age;
 if(age<20||age>=215)return;
 // P12 +1742..1876. Two authored Pos_set commands take place before
 // that step's root travel. The actor is already around the corner.
 int yaw=locomotion::angle(e.yaw);
 if(age>=56&&age<62)yaw+=256;
 if(age>=62&&age<66)yaw+=128;
 if(age==73){e.p={8975,16828};yaw=8663;}
 if(age==108){e.p={17000,11637};yaw=0x6257;}
 if(age>=137&&age<145)yaw+=64;
 // P13 only fires on the first arrival at cut 3. Do not rewind a
 // runner who has already passed this point.
 if(age>=145&&!car.lastCut&&h().cut==3){
  car.lastCut=true;
  if(e.p.z> -5500){e.p.z=-5500;yaw=5255;}
 }
 e.yaw=locomotion::rad(yaw);
 e.p=streetMotion(e,streetWomanPose(age));
 if(age==205)e.state=9; // Be |= 0x6030. Ten more hidden steps until Type |= 0x8000.
}
// P16 only places living participants on the ambush entrance. A room
// change cancels a held pose, never a wound, a death or a persistent flag.
void streetPrepare(int i){
 auto&e=w.enemies[i];
 if(!e.alive()||e.key<0||e.key>=256||w.flags[5][e.key])return;
 if(!car.ambush){
  if(e.state==7&&e.pc!=2974){
   // Leaving before P14/P15 released a participant must not leave the
   // alternate P16 placement on a subsequent ordinary entrance.
   for(const auto&s:dataSet.spawns)if(s.room==e.room&&s.pc==e.pc){
    e.p={float(s.x),float(s.z)};e.y=float(s.y);e.yaw=locomotion::rad(s.yaw);
    break;
   }
   e.state=e.age=0;
  }
  return;
 }
 if((e.state!=0&&e.state!=1&&e.state!=7)||e.delay)return;
 static constexpr int setup[][3]={{16135,10147,3165},{1024,18600,15},{2768,20556,239}};
 const auto&p=setup[e.slot-4];car.pursuit[e.slot-4]=i;
 e.p={float(p[0]),float(p[1])};e.y=0;e.yaw=locomotion::rad(p[2]);e.state=7;e.age=0;
}
bool streetGuided(const Enemy&e)const{
 if(e.room!=0x103||e.slot<4||e.slot>6||e.delay||!e.alive())return false;
 int i=car.pursuit[e.slot-4];
 return i>=0&&(&w.enemies[i]==&e)&&(e.state==7||e.state==0||e.state==1);
}
void streetPursuit(int age){
 for(int&index:car.pursuit){
  if(index<0)continue;
  auto&e=w.enemies[index];
  // P14/P15 test that the actor is still in the directed routine before
  // releasing it. A hit can transfer control back to combat sooner.
  if(!streetGuided(e)||index==grabber){index=-1;continue;}
  bool late=e.slot==4;
  if(late&&age<100)continue;
  auto&handoff=car.released[e.slot-4];
  if(handoff){index=-1;continue;}
  handoff=late?age>=200:h().cut==7;
  if(late&&age<110){
   // Em10_mv00: (Rnd_l() & 15) << 1. Sample only the visual phase,
   // without advancing the combat stream for ten idle frames.
   if(age==100)car.idleKey=int(w.rng&15)<<1;
   e.state=0;e.age=age-100;continue;
  }
  e.state=1;e.age=late?age-110:age;
  if(!handoff){
   Pt target=late?Pt{20031,7651}:Pt{5553,18839};
   // Em10_sce01 / Goto00. Direction_ck uses catan with a 12-bit ratio.
   int dx=int(target.x-e.p.x),dz=int(target.z-e.p.z);
   int face=dx?(dx<0?2048:4096)-locomotion::atan12(dz*4096/dx):(dz>0?3072:1024);
   int yaw=locomotion::angle(e.yaw);
   int turn=(8+face-yaw)&4095;
   e.yaw=locomotion::rad(yaw+(turn<16?turn-8:turn<=0x800?8:-8));
  }
  auto next=streetMotion(e,streetWalkerPose(e.slot,age),handoff);
  if(dist(next,h().p)<900&&dist(next,h().p)<dist(e.p,h().p))continue;
  bool blocked=false;
  for(int j=0;j<w.enemyCount;j++){
   const auto&o=w.enemies[j];
   if(j==index||o.room!=e.room||!o.alive()||!o.hostile())continue;
   if(dist(next,o.p)<780&&dist(next,o.p)<dist(e.p,o.p)){blocked=true;break;}
  }
  if(!blocked)e.p=next;
 }
}
void streetHeard(){
 w.flags[3][74]=1;car.heard=false;car.heardAge=0;car.heardFrame=frame;
}
void streetStep(){
 if(car.heardAge>=0&&car.heardAge<INT_MAX)++car.heardAge;
 if((car.ambush||car.ambushAge>=0)&&!car.nearExit&&hitAt(w,750,false))car.nearExit=true;
 if(car.ambushAge<0)return;
 if(car.ambushAge<INT_MAX)++car.ambushAge;
 int age=car.ambushAge;
 if(car.woman>=0&&age<=215)streetRun(w.enemies[car.woman],age);
 streetPursuit(age);
 if(age==223)car.exitFrame=frame;
 // P12 +1952: V5 starts at zero. Evt_next precedes every test,
 // including the last test after all 600 increments.
 if(age>223&&car.heardAge<0&&(car.nearExit||age>223+600))streetHeard();
}
