// EM29 reserves one free target on the player's posed skeleton. Both
// RE2 discs carry the same 32 transforms in CDEMD overlay 100.
int freeTarget(){
 U occupied=0;
 for(auto&[index,a]:practice.actors)if(a.latch>=0)occupied|=1u<<a.latch;
 if(occupied==~0u)return -1;
 for(int k=0;k<32;++k){
  int i=(w.random()&255)>>3;
  if(!(occupied&(1u<<i)))return i;
 }
 for(int i=0;i<32;++i)if(!(occupied&(1u<<i)))return i;
 return -1;
}
void practiceSwarm(int index,lab::Actor&a,Input in){
 auto&e=a.body;auto&s=a.spec();
 auto step=[&](int motion,int count){
  foePose(index,motion,count%action::find(s.motion(motion)).count(),0);
 };
 auto&player=h();
 if(a.latch<0){
  float d=dist(e.p,player.p);
  if(d<550&&driver.mode!=0&&a.altitude==0){
   e.hp=0;e.state=3;e.age=0;note("test-crushed");return;
  }
  int delta=locomotion::delta(locomotion::angle(direction(e.p,player.p))-locomotion::angle(e.yaw));
  e.yaw+=locomotion::rad(clamp(delta,-64,64));
  if(a.attack)--a.attack;
  else if(d<1800&&playerPose.pose.ready){a.latch=freeTarget();a.phaseClock=0;}
  if(a.latch<0){
   a.altitude=max(0.f,a.altitude-140);
   a.speedX=min(140.f,a.speedX+20);
   foeMove(index,e.yaw,a.speedX);step(s.walk,a.clock);return;
  }
 }
 auto&r=lab::catalogue.holds[a.latch];
 V p[MaxParts];Mat joint[MaxParts];
 locomotion::skeleton(assets.actor(),playerPose.pose,{player.p.x,player.y,player.p.z},player.yaw,joint,p);
 auto target=p[r.part]+joint[r.part]*V{float(r.x),float(r.y),float(r.z)};
 if(!a.riding){
  auto offset=target-V{e.p.x,e.y-a.altitude,e.p.z};float d=length(offset.x,offset.z);
  if(d<200&&abs(offset.y)<200){
   if(practice.swarm>=226){h().hp=0;pausePage(Screen::GameOver);note("test-swarm");return;}
   a.riding=true;a.wait=90+(w.random()&15);a.phaseClock=0;
  }else{
   if(a.speedX<200)a.speedX+=a.phaseClock;
   step(s.run,a.phaseClock++);
   if(a.phaseClock>=90||!clearShot(e.room,e.p,e.y-500,player.p,player.y-500)){
    a.latch=-1;a.attack=30;return;
   }
   auto delta=offset*min(1.f,a.speedX/max(1.f,sqrtf(dot(offset,offset))));
   e.p.x+=delta.x;e.p.z+=delta.z;a.altitude-=delta.y;return;
  }
 }
 int n=0;for(auto&[id,m]:practice.actors)if(m.riding)++n;
 if(n>=3)++practice.swarm;else practice.swarm=0;
 a.wait-=in.pressed?8:1;
 if(a.wait<0){
  a.latch=-1;a.riding=false;a.attack=30;e.state=1;
  e.y=locomotion::ground(0,e.room,e.p,player.y);
  a.altitude=max(0.f,e.y-target.y);return;
 }
 e.p={target.x,target.z};e.y=player.y;a.altitude=e.y-target.y;e.yaw=0;
 step(s.hold,a.phaseClock++);
 auto&pose=cast.at(index).pose;
 pose.joints[0]=joint[r.part]*locomotion::rotation(0,{locomotion::rad(r.pitch),locomotion::rad(r.yaw),locomotion::rad(r.roll)})*pose.joints[0];
}
V armPoint(int index){
 auto&a=practice.actors.at(index);auto&e=a.body;
 Mat joints[MaxParts];V pos[MaxParts];
 locomotion::skeleton(assets.models.at(e.type),cast.at(index).pose,{e.p.x,e.y-a.altitude,e.p.z},e.yaw,joints,pos);
 return pos[a.side?10:3];
}
void armCapture(int index,lab::Actor&a,Input in){
 auto&e=a.body;auto&s=a.spec();
 int d=(s.game==2?600:900);
 if(a.attack)--a.attack;
 if(!a.attacking&&!a.attack&&dist(e.p,h().p)<s.melee){
  a.attacking=true;a.phaseClock=0;e.state=4;
 }
 int motion=a.attacking?s.attack:s.idle;
 if(a.attacking&&a.phaseClock>=action::find(s.motion(motion)).count()){
  a.attacking=false;a.attack=20;motion=s.idle;e.state=1;
 }
 int k=a.attacking?a.phaseClock++:a.clock%action::find(s.motion(motion)).count();
 foePose(index,motion,k);
 if(!a.attacking||k<5||abs(e.y-height())>1200)return;
 V hand=armPoint(index);
 if(dist({hand.x,hand.z},h().p)<d){
  a.phase=0;a.wait=150;
  foeStrike(index,s.power,in,true);
 }
}
void armHold(int index,lab::Actor&a,Input in){
 auto&e=a.body;auto&s=a.spec();auto&j=h();
 bool fresh=in.pressed&(Use|Aim|Run|Up|Down|Left|Right);
 if(!a.phase&&(a.wait-=1+2*int(fresh))<0){a.phase=1;practice.attachedTick=0;}
 int k=practice.attachedTick++;
 auto pl=s.motion(s.pair+a.phase);
 auto length=action::find(pl).count();
 int motion=a.phase?s.hit:s.hold;
 if(a.phase&&k>=length){
  practice.attached=-1;e.state=1;e.age=0;a.attacking=false;a.phaseClock=0;a.attack=30;
  hurt=3;driver.start(0,j,assets.actor(),weaponId());driver.pose=playerPose.pose;note("break-free");return;
 }
 if(!a.phase&&(s.game==2?k==0:k<4)){
  V hand=armPoint(index);
  float q=s.game==2?1.f:.25f;
  Pt to{j.p.x+(hand.x-j.p.x)*q,j.p.z+(hand.z-j.p.z)*q};
  j.p=locomotion::resolve(0,j.room,j.p,to,j.y).p;j.y=height();follow();
 }
 int count=action::find(s.motion(motion)).count();
 foePose(index,motion,a.phase?min(k,count-1):k%count,7);
 playerPose.set(assets.actor(),pl,k%length,7,j.p,j.yaw,j.room,true);
}
