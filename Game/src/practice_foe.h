// Runtime actors in the isolated F2 room. Enemy numbers are local to
// each disc. EMD1/2 is the actor, EMD3 is the paired 15-joint victim.
// The profile selects the actual move numbers, not a resampled pose.
void foePose(int index,int move,int frame,int fade=7){
 auto&a=practice.actors.at(index);auto&e=a.body;auto&s=a.spec();
 if(move<0)return;
 auto&sp=cast.at(index);sp.state=e.state;
 sp.set(assets.models.at(e.type),s.motion(move),frame,fade,e.p,e.yaw,e.room);
 if(lab::gator(s))lab::jaws(a.space,assets.models.at(e.type),sp.pose);
 a.move=move;
}
bool foeMove(int index,float yaw,float advance,float lateral=0){
 auto&a=practice.actors.at(index);auto&e=a.body;
 Pt old=e.p;
 auto toward=[&](float rotation){
  auto p=pointAt(pointAt(old,rotation,advance),rotation-pi/2,lateral);
  if(!practiceStep(index,p))return false;
  return dist(e.p,old)>.5f;
 };
 if(toward(yaw)){a.stuck=0;return true;}
 if(advance<=0)return false;
 float side=((index+a.stuck/40)&1?1:-1)*pi/4;
 ++a.stuck;
 return toward(yaw+side)||toward(yaw-side)||toward(yaw+side*2)||toward(yaw-side*2);
}
void foeStrike(int index,int power,Input in,bool bind){
 if((power<=0&&!(bind&&practice.actors.at(index).spec().ai==0x2d))||hurt||dodge||grabber>=0||practice.attached>=0)return;
 auto&a=practice.actors.at(index);auto&e=a.body;auto&s=a.spec();
 if(in.pressed&Aim||((in.held&Aim)&&(in.pressed&Use))){
  dodge=14;a.attack=26;note("dodge");return;
 }
 if(!clearShot(e.room,e.p,e.y-950,h().p,height()-950))return;
 auto loss=power<=0?BiteResult::Hold:biteDamage(false,power,s.game==2);
 if(power>0){
  sound=h().hp<=50?Hurt2:h().hp<=100?Hurt1:Hurt;
  note("damage-"+to_string(power));hurt=23;
  bloodAtJoint(assets.actor(),playerPose.pose,{h().p.x,height(),h().p.z},h().yaw,
    s.bodyHeight<700?10:1,{0,150,0},0x17d0,2);
 }else note("test-arm-hold");
 if(loss==BiteResult::Death){
  pausePage(Screen::GameOver);note("game-over");return;
 }
 if(!bind||loss==BiteResult::Release||s.pair<0||s.hold<0)return;
 practice.attached=index;practice.attachedTick=0;practice.struggle=0;
 practice.attachOrigin=h().p;
 aim=0;fireAge=lower=-1;pullTrigger=false;
 e.state=6;e.age=0;h().yaw=wrap(e.yaw+pi);practicePair(in);
}
void practicePair(Input in){
 auto&a=practice.actors.at(practice.attached);auto&e=a.body;auto&s=a.spec();
 if(s.ai==0x2d){armHold(practice.attached,a,in);return;}
 auto pair=s.motion(s.pair);auto&v=action::find(pair);auto&grip=action::find(s.motion(s.hold));
 int k=practice.attachedTick++;
 if(in.pressed&(Use|Aim|Run|Up|Down|Left|Right))practice.struggle+=5;
 if(k>=grip.count()||k>=v.count()||k+practice.struggle>=grip.count()){
  practice.attached=-1;e.state=1;e.age=0;a.phaseClock=0;a.attacking=false;
  a.attack=grip.count()/2+5;hurt=3;driver.start(0,h(),assets.actor(),weaponId());driver.pose=playerPose.pose;
  note("break-free");return;
 }
 V step=locomotion::mulQ(locomotion::bodyYaw(0,e.yaw),v.at(k).travel-(k?v.at(k-1).travel:V{}));
 auto&j=h();
 j.p=locomotion::resolve(0,j.room,j.p,{j.p.x+step.x,j.p.z+step.z},j.y).p;
 j.y=height();follow();
 playerPose.set(assets.actor(),pair,k,7,j.p,j.yaw,j.room,true);
 foePose(practice.attached,s.hold,k);
}
void practiceFoe(int index,lab::Actor&a,Input in){
 auto&e=a.body;auto&s=a.spec();
 const bool re3=s.game==3;
 const bool crow=s.ai==0x21,moth=!re3&&s.ai==0x3a;
 const bool licker=!re3&&(s.ai==0x22||s.ai==0x24);
 const bool hunter=re3&&s.ai==0x22,drain=re3&&s.ai==0x23;
 const bool nemesis=re3&&(s.ai==0x34||s.ai==0x36||s.ai==0x38);
 const bool tyrant=!re3&&(s.ai==0x2a||s.ai==0x2b);
 const bool birkin=!re3&&s.ai>=0x30&&s.ai<=0x34;
 const bool g4=birkin&&s.em==0x34;
 const bool worm=re3&&(s.ai==0x30||s.ai==0x33),spider=s.ai==0x25;
 auto clip=[&](int n)->const action::Track&{return action::find(s.motion(n));};
 auto delta=[&](int motion,int f){
  auto&c=clip(motion);return c.at(f).travel-(f?c.at(f-1).travel:V{});
 };
 auto frame=[&](int move,int pos,int fade=7){foePose(index,move,pos,fade);};
 auto moveStep=[&](int motion,int f,float speed=0){
  V step=delta(motion,f);
  if(speed>0){step.x=speed;step.z=0;}
  if(abs(step.x)+abs(step.z)>.5f)foeMove(index,e.yaw,step.x,step.z);
 };
 auto recover=[&](){
  e.state=1;e.age=0;a.phaseClock=0;a.attacking=a.struck=false;a.move=-1;
 };
 ++a.clock;
 if(e.state==3){
  int fall=s.death>=0?s.death:s.down;
  a.altitude=max(0.f,a.altitude-140.f);
  if(fall<0){a.hidden=true;return;}
  if(e.age<=clip(fall).count())frame(fall,e.age-1,15);
  else if(s.bodyHeight<=300||s.flies()||s.part()||worm)a.hidden=true;
  return;
 }
 if(e.state==2||e.state==5){
  int id=e.state==5?s.down:s.hit;
  int k=e.age-1;
  if(id>=0&&k<clip(id).count()){
   frame(id,k);
   if(!s.flies()&&!s.part())moveStep(id,k);
   return;
  }
  if(e.state==5&&s.rise>=0){
   k-=clip(id).count();
   if(!k)a.recover=nemesis?60+(w.random()&127):0;
   k-=a.recover;if(k<0)return;
   if(k<clip(s.rise).count()){frame(s.rise,k,15);return;}
  }
  recover();
 }
 if(practiceScript(index,a,in))return;
 if(g4&&!a.form&&e.hp*2<=e.startHP){
  int roar=1010;
  if(a.phaseClock<clip(roar).count()){frame(roar,a.phaseClock++);return;}
  a.form=1;recover();
 }
 if(a.attack)--a.attack;
 const float d=dist(e.p,h().p),dy=abs(e.y-height());
 int heading=locomotion::angle(direction(e.p,h().p));
 int angle=locomotion::angle(e.yaw),diff=locomotion::delta(heading-angle);
 int rate=s.turn>=0?s.turn:(crow||drain?96:tyrant||birkin||nemesis?32:48);
 if(!a.attacking||crow||hunter||drain){
  float turn=locomotion::rad(angle+clamp(diff,-rate,rate));
  if(!lab::gator(s)||practiceEnvelope(a.space,e.p,e.y,turn,index,&e.p))e.yaw=turn;
 }
 bool visible=dy<1450&&clearShot(e.room,e.p,e.y-950,h().p,height()-950);
 if(s.flies()){
  float hover=crow?1900.f:moth?1300.f:4200.f;
  if(a.attacking&&s.ai!=0x3e)hover=crow?1550.f:1150.f;
  a.altitude+=clamp(hover-a.altitude,-70.f,70.f);
 }
 // Independent source roles. Stationary wall arms, vines and scripted
 // attachments do not acquire a walking bank from a different enemy.
 bool stationary=s.walk<0||s.part();
 int reach=max(s.melee,s.radius+540);
 if(lab::gator(s))reach=int(a.space.reach)+450;
 bool rush=hunter||licker||g4;
 float start=rush?max(float(reach),hunter?4100.f:3100.f):float(reach);
 if(!a.attacking&&!a.attack&&s.attack>=0&&visible&&abs(diff)<0x280&&d<=start){
  a.phaseClock=0;a.phase=0;a.attacking=true;a.struck=false;e.state=4;e.age=0;
 }
 if(a.attacking){
  int id=s.attack;
  auto&c=clip(id);
  int k=a.phaseClock++;
  if(k>=c.count()){
   a.attack=lab::gator(s)?70:max(8,c.count()/2);recover();return;
  }
  frame(id,k,7);
  float t=float(k+1)/c.count();
  if(!stationary&&!crow&&!moth){
   if(rush&&d>reach&&t<.62f){
    float speed=hunter?265.f:licker?165.f:138.f;
    foeMove(index,e.yaw,speed);
   }else if(!spider)moveStep(id,k);
  }
  int onset=s.trigger>=0?s.trigger:c.count()/3;
  if(!a.struck&&k>=onset&&visible&&dist(e.p,h().p)<=reach){
   bool pair=drain||lab::gator(s)||s.ai==0x2d||s.ai==0x2e||s.ai==0x27||moth||s.ai==0x32||
             (nemesis||tyrant||birkin||worm)&&((a.course++)&1);
   a.struck=true;
   foeStrike(index,s.power,in,pair);
  }
  return;
 }
 bool fast=s.run>=0&&d>reach&&
   (crow||moth||hunter||drain||spider||g4&&a.form||nemesis&&d>3600||tyrant&&d>4300||s.ai==0x32);
 int motion=stationary||d<s.radius+470?s.idle:fast?s.run:s.walk;
 int k=motion==a.move?(cast.at(index).frame+1)%clip(motion).count():0;
 frame(motion,k,7);
 if(stationary||d<s.radius+470||lab::gator(s)&&d<=reach)return;
 float speed=float(fast?s.runSpeed:s.walkSpeed);
 // Direct-speed overlays do not store the translation in their root.
 if(speed<0){
  if(crow)speed=135.f;
  if(moth)speed=77.f;
  if(spider)speed=fast?100.f:60.f;
  if(s.ai==0x26||s.ai==0x29||!re3&&s.ai==0x3b)speed=35.f;
  if(!re3&&s.ai==0x27)speed=80.f;
  if(re3&&s.ai==0x33)speed=70.f;
  if(re3&&s.ai==0x27&&!fast)speed=24.f;
 }
 if(abs(diff)<1024)moveStep(motion,k,speed);
}
