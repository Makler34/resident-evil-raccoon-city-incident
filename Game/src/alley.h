// R103 proc2: AOTs are assigned on room entry from the entrance cut,
// previous room and persistent flags. Subsequent camera changes do not
// select a new branch. Types 4002 use their own fixed EMD2 key until hit.
struct CarScript {
 bool ambush=false,heard=false,open=false,rattle=false,proneTrigger=false;
 int first=-1,second=-1,ambushAge=-1,previousCut=-1;
 int ambushFrame=-1,exitFrame=-1,heardFrame=-1,heardAge=-1;
 int woman=-1,idleKey=0;
 bool lastCut=false,nearExit=false;
 int pursuit[3]={-1,-1,-1};
 bool released[3]{};
} car;
#include "street.h"
// Camera swaps on the two sides of the R103 ambush pause the simulation.
// PS1 video holds the outside shot until t55098 and the door shot until
// t55191. Cut_old itself was issued at t55162.
// First and last ages that share the close-up while Cut_old settles.
// The scheduler still counts those ticks. The actors and effects do not.
static constexpr int carReturnFirst=48,carReturnLast=61;
bool carCameraWait(){
 if(page!=Screen::Play||w.jill.room!=0x103||car.previousCut<0||fade||scene())return false;
 if(!((carAge>=0&&carAge<13)||(carAge>=carReturnFirst&&carAge<carReturnLast)))return false;
 ++frame;++carAge;
 event.clear();speech=-1;doorCue=nullptr;closing=false;skipVoice=false;
 sound=auxSound=Silent;driver.stepping=false;
 return true;
}
bool holdingCarApproach()const{
 return w.jill.room==0x103&&car.previousCut>=0&&carAge>=0&&carAge<15;
}
int carDisplayCut()const{
 if(w.jill.room==0x103&&car.previousCut>=0){
  if(holdingCarApproach())return car.previousCut;
  if(carAge>=47&&carAge<=carReturnLast&&w.jill.cut==car.previousCut)return 14;
 }
 return w.jill.cut;
}
int doorMotionAge()const{
 int paused=clamp(carAge-carReturnFirst,0,carReturnLast-carReturnFirst);
 return carAge<0?60:carAge<14?0:carAge==14?1:carAge-12-paused;
}
void initCar(int from){
 car={};
 if(h().room!=0x103)return;
 auto&f=w.flags;
 bool sideEntrance=h().cut!=0&&h().cut!=1;
 bool cleared=f[5][13]&&f[5][106];
 car.ambush=!f[3][74]&&!cleared&&sideEntrance;
 // P2 registers AOT7 only with 4.1, the prone slot 5 placement.
 // P17 may set 3.74 later without unregistering this trigger.
 car.proneTrigger=!f[3][6]&&!f[3][74]&&!car.ambush;
 car.heard=!f[3][74]&&cleared&&from!=0x102&&from!=0x11d;
 car.open=!car.ambush&&!f[3][7]&&sideEntrance&&(f[3][74]||!car.heard);
 car.rattle=!f[3][7]&&!sideEntrance&&!f[3][174];
 for(int i=0;i<w.enemyCount;i++){
  auto&e=w.enemies[i];if(e.room!=0x103)continue;
  if(e.slot>=4&&e.slot<=6)streetPrepare(i);
  if(!e.hp)continue;
  if(e.slot==1&&!f[3][7]){
   e.state=9;e.p={-1200,24000};e.yaw=locomotion::rad(1173);
  }
  if(e.slot==0&&e.pc==2740){
   // P21 +2740. Re-entry cancels unfinished room tasks, even after 3.74.
   car.woman=i;e.p={17064,22913};e.y=0;e.yaw=locomotion::rad(2168);
   e.state=9;e.age=0;
  }
  if(e.pc==2796||e.pc==2842||e.pc==2974)e.state=7;
 }
}
void carScript(){
 if(h().room!=0x103)return;
 streetStep();
 auto&f=w.flags;
 if(!f[3][5]&&hitAt(w,654,false)){f[3][5]=1;car.first=0;}
 if(car.proneTrigger&&hitAt(w,684,false)){car.proneTrigger=false;f[3][6]=1;car.second=0;}
 if(car.ambush&&hitAt(w,722,false)){
  f[3][74]=f[3][6]=1;car.ambush=false;car.ambushAge=0;car.ambushFrame=frame;
  if(car.woman>=0){
   auto&e=w.enemies[car.woman];
   e.p={3200,19194};e.yaw=locomotion::rad(6319);e.state=7;e.age=0;
  }
  streetPursuit(0);note("alley-ambush");
 }
 if(car.heard&&hitAt(w,784,false))streetHeard();
 if(car.rattle&&hitAt(w,900,false)){
  car.rattle=false;rattleAge=0;f[3][174]=1;note("car-rattle");
 }
 if(car.open&&hitAt(w,862,false)){
  car.open=false;carAge=0;f[3][7]=f[3][174]=1;syncFlags();car.previousCut=h().cut;h().cut=14;
  note("car-door");
 }
 // P3 +1094 Cut_chg(14), +1236 Cut_old. Include the PS1 camera wait
 // (SLUS-00923 t55068..55162). Do not override a completed room change.
 if(carAge==47&&car.previousCut>=0){
  if(h().cut==14)h().cut=car.previousCut;
 }
 if(carAge==carReturnLast+1){
  car.previousCut=-1;
 }
 for(int i=0;i<w.enemyCount;i++){
  auto&e=w.enemies[i];if(e.room!=0x103||!e.hp)continue;
  if(e.slot==1&&carAge==0){e.state=8;e.age=0;e.delay=36;}
  if(e.slot==1&&carAge>=12&&carAge<=46){
   // P3+1188 sets RBJ FC 0 at frame 10. Root offsets are absolute
   // in the initial placement's local coordinates (Null_pos_set).
   const auto&track=action::find({4,0x10300fc,0});
   auto d=track.at(10+doorMotionAge()).travel-track.at(10).travel;
   auto v=locomotion::mulQ(locomotion::bodyYaw(0,e.yaw),d);
   e.p={-1200.f+v.x,24000.f+v.z};
  }
  if(e.state!=7)continue;
  if((e.slot==2&&car.first==0)||(e.slot==3&&car.first==120)||
     (e.slot==5&&e.pc==2974&&car.second==20)){
   e.state=8;e.age=0;
   e.delay=action::find({2,e.type,10}).count()-enemyData(e).initial;
  }
 }
 if(car.first>=0&&car.first<=120)++car.first;
 if(car.second>=0&&car.second<=20)++car.second;
}
