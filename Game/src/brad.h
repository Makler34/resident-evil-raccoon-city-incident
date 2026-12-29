// Included in Game. R104 +1174, +1198, +1300 and P15. Do not mix the
// live interaction point with the scripted position at release.
int bradRun=-1;
int gateView()const{
 if(sceneTick<23500)return min(sceneTick,23464);
 if(sceneTick>23546)return 23546;
 return sceneTick;
}
void releaseGate(){
 auto end=dataSet.at(6,23556);
 auto&j=h();auto&pose=end.actors.at(-1);
 j.p={pose.p.x,pose.p.z};j.y=pose.p.y;j.yaw=pose.yaw;j.cut=end.cut;
 w.flags[3][27]=1;syncFlags();driver.start(0,j,assets.actor(),weaponId());
 bradRun=0;
 for(int i=0;i<w.enemyCount;i++){
  auto&e=w.enemies[i];
  if(e.room!=j.room||!e.alive())continue;
  int slot=e.type==83?15:e.slot;
  if(!end.actors.contains(slot))continue;
  const auto&a=end.actors.at(slot);const auto&cue=dataSet.cues.at({6,23556}).at(slot);
  e.p={a.p.x,a.p.z};e.y=a.p.y;e.yaw=a.yaw;e.state=e.slot<0?1:0;e.age=0;
  auto&sp=cast[i];sp.token=enemyModel(e);sp.state=e.state;
  sp.set(assets.models.at(sp.token),cue.id,cue.frame,0,e.p,e.yaw,e.room);
 }
}
void runFromGate(){
 if(bradRun<0||w.jill.room!=0x104)return;
 ++bradRun;
 for(int i=0;i<w.enemyCount;i++){
  auto&e=w.enemies[i];if(e.room!=0x104||e.type!=83)continue;
  if(bradRun>=158){e.state=9;bradRun=-1;return;}
  auto&sp=cast.at(i);auto&track=action::find({2,83,1});
  int k=(sp.frame+1)%track.count();
  auto d=track.at(k).travel-(k?track.at(k-1).travel:V{});
  auto v=locomotion::mulQ(locomotion::bodyYaw(0,e.yaw),d);
  e.p={e.p.x+v.x,e.p.z+v.z};
  sp.set(assets.models.at(sp.token),{2,83,1},k,0,e.p,e.yaw,e.room);
 }
}
// R107 P22 and P28. The close-up holds while the camera is replaced.
// During the unlocked shot the partner and the player attack a shared actor.
bool barLock=false;
int lastBarView=-1,barFanAge=0;
int barActor=-1,barPartner=-1,barShot=0,barExit=-1;
int barView()const{
 if(story==Story::BarAttack){
  if(sceneTick>=40950&&sceneTick<=40980)return 40948;
  return min(sceneTick,41388);
 }
 // The old cut, all actors and the overhead fan stop together while
 // the next background is decoded. These are the last displayed keys.
 if(sceneTick>=42022&&sceneTick<=42060)return 42020;
 if(sceneTick>=42450&&sceneTick<=42492)return 42448;
 if(sceneTick>=43226&&sceneTick<=43268)return 43224;
 if(sceneTick>=43958&&sceneTick<=44002)return 43956;
 return min(sceneTick,44324);
}
void freeBar(){
 h().p={-19476,-15027};h().yaw=locomotion::rad(3895);h().cut=2;
 w.flags[3][0]=1;w.flags[4][2]=0;barLock=false;barTick=1;barShot=-100;barExit=-1;
 driver.start(0,h(),assets.actor(),weaponId());
 for(int i=0;i<w.enemyCount;i++){
  auto&e=w.enemies[i];if(e.room!=0x107)continue;
  bool brad=e.type==83;
  if(brad){barPartner=i;e.p={-18749,-21561};e.yaw=locomotion::rad(3629);}
  else{barActor=i;e.p={-14123,-17519};e.yaw=locomotion::rad(1595);e.hp=e.startHP=100;}
  e.state=0;e.age=0;
  auto&sp=cast[i];sp.token=enemyModel(e);
  sp.set(assets.models.at(sp.token),{brad?6:1,e.type,0},0,0,e.p,e.yaw,e.room);
 }
}
void endBar(){
 h().p={-17039,-20457};h().yaw=locomotion::rad(989);h().cut=1;
 driver.start(0,h(),assets.actor(),weaponId());
 if(barPartner>=0)w.enemies[barPartner].state=9;
 if(barActor>=0){
  auto&e=w.enemies[barActor];e.state=3;e.age=200;e.hp=0;
  e.p={-16518,-19668};e.yaw=locomotion::rad(1613);
 }
 barTick=0;
}
bool barUpdate(){
 if(!barTick||w.jill.room!=0x107||barPartner<0||barActor<0)return false;
 auto&brad=w.enemies[barPartner];auto&e=w.enemies[barActor];
 auto&sp=cast.at(barPartner);auto&z=cast.at(barActor);
 int age=barTick++;
 if((e.state==2||prone(e))&&!e.delay)e.state=0;
 if(age<60&&e.alive())e.hp=100;
 if(!e.alive()||w.flags[5][98]){
  if(barExit<0)barExit=age;
  if(age-barExit>=4){barTick=0;start(Story::BarTalk,11,41904,44356);return true;}
 }
 const bool fire=e.alive()&&age>=30&&age-barShot>=41&&!damageCount[barActor];
 if(fire)barShot=age;
 int elapsed=age-barShot;
 int move=age<10?0:elapsed<20?1:2;
 sp.set(assets.models.at(sp.token),{6,83,move},move==0?age:move==1?elapsed:0,move==1?3:7,brad.p,brad.yaw,e.room,true);
 if(!e.alive())return false;
 // The zombie advances to the partner. P22 checks the enemy's position,
 // never the player's position. Its final life check runs exactly once.
 static const Zone door{0,0,0,{{-19156,0,-26334},{-22266,0,-20934},{-19056,0,-18244},{-15116,0,-21914}}};
 if(age>30&&e.state==0&&!w.flags[4][2]){
  int turn=locomotion::delta(locomotion::angle(direction(e.p,brad.p))-locomotion::angle(e.yaw));
  e.yaw=locomotion::rad(locomotion::angle(e.yaw)+clamp(turn,-16,16));
  const auto&loop=action::find({1,e.type,0});
  int k=age%loop.count();
  auto d=loop.at(k).travel-(k?loop.at(k-1).travel:V{});
  if(elapsed>=21)d.x+=int(d.x)*3/10+3;
  auto v=locomotion::mulQ(locomotion::bodyYaw(0,e.yaw),d);
  Pt proposed{e.p.x+v.x,e.p.z+v.z};
  auto p=locomotion::collision3(e.p,proposed,e.room,e.y,{},500,0x4000).p;
  if(dist(e.p,p)<940)e.p=p;
 }
 if(w.flags[4][2]&&!barLock){e.hp=1;barLock=true;}
 if(!w.flags[4][2]&&door.hit({e.p.x,0,e.p.z})){w.flags[4][2]=1;note("bar-approach");}
 if(e.state==0){
  bool reach=w.flags[4][2]!=0;
  action::Id id{reach?2:1,20,reach?26:0};
  z.set(assets.models.at(z.token),id,id==z.id?(z.frame+1)%action::find(id).count():0,7,e.p,e.yaw,e.room);
 }
 if(fire){
  sound=ShotFX;
  Mat rot[MaxParts];V pos[MaxParts];
  locomotion::skeleton(assets.models.at(sp.token),sp.pose,{brad.p.x,brad.y,brad.p.z},brad.yaw,rot,pos);
  exhaust[2]={propAge,3,pos[4],rot[4],brad.yaw};
  int d=int(dist({pos[4].x,pos[4].z},e.p));
  if(d<30000&&clearShot(e.room,{pos[4].x,pos[4].z},pos[4].y,e.p,e.y-1900)){
   e.hp=max(-1,e.hp-(d<=2000?16:d<=6000?14:13));damageCount[barActor]=5;
   sprayBlood(barActor,{e.p.x,e.y-2450,e.p.z},0,propAge+1,true);
   if(e.hp<0){
    e.hp=0;e.state=3;e.age=0;w.flags[5][98]=1;barExit=age;
   }
   note("brad-shot");
  }
 }
 return false;
}
