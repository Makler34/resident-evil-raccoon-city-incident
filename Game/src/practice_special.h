// Appendages keep their own model and clock. The parent is chosen by
// the source game/overlay, never by a campaign slot or by list position.
bool attachedPart(int index,lab::Actor&a,Input in){
 auto&s=a.spec();auto&e=a.body;
 if(s.game!=3||!s.part())return false;
 int required=s.em==0x39?0x38:s.em==0x37?0x36:0x35;
 bool dual=required==0x38;
 if(a.parent<0||!practice.actors.contains(a.parent)){
  for(auto&[peer,b]:practice.actors){
   if(b.spec().game!=3||b.spec().em!=required||!b.body.alive())continue;
   int used=0;for(auto&[i,c]:practice.actors)if(c.parent==peer)used|=1<<c.side;
   if(used&(dual?2:1))continue;
   a.parent=peer;a.side=used&1;break;
  }
 }
 if(!practice.actors.contains(a.parent)){
  if(a.parent>=0){a.hidden=true;e.state=3;e.hp=0;return true;}
  return false;
 }
 auto&b=practice.actors.at(a.parent);auto&parent=b.body;
 if(!parent.alive()){e.state=3;e.hp=0;a.hidden=true;return true;}
 auto&mesh=assets.models.at(parent.type);
 Mat joint[MaxParts];V pos[MaxParts];
 locomotion::skeleton(mesh,cast.at(a.parent).pose,{parent.p.x,parent.y-b.altitude,parent.p.z},parent.yaw,joint,pos);
 int bone=dual?12:5;
 V origin=pos[bone];
 if(dual)origin=origin+joint[bone]*V{-440,-150.f,a.side?150.f:-150.f};
 e.p={origin.x,origin.z};e.y=origin.y;
 e.yaw=parent.yaw+(dual?locomotion::rad(a.side?512:-256):0.f);
 bool lash=b.attacking||practice.attached==a.parent;
 int motion=lash?s.attack:s.idle,k=cast.at(index).frame+1;
 if(a.move!=motion){k=0;a.struck=false;}
 k%=action::find(s.motion(motion)).count();
 foePose(index,motion,k);
 if(dual&&lash&&!a.struck){
  locomotion::skeleton(assets.models.at(e.type),cast.at(index).pose,origin,e.yaw,joint,pos);
  for(int n=1;n<6;++n)if(dist({pos[n].x,pos[n].z},h().p)<600&&abs(pos[n].y-(height()-1250))<1400){
   a.struck=true;foeStrike(index,s.power,in,false);break;
  }
 }
 return true;
}
void practiceFlight(int index,lab::Actor&a){
 auto&s=a.spec();auto&e=a.body;
 auto&viz=cast.at(index);
 // The arena's absolute destination rectangle is a property of that
 // room. In another room fly the open corridor that accepted this OBA.
 if(!a.flying||dist(e.p,a.destination)<450){
  a.destination=h().p;
  a.flying=1;
 }
 if(a.attack)--a.attack;
 else{
  float yaw=direction(e.p,a.destination);
  float sx=240*cosf(yaw),sz=-240*sinf(yaw);
  a.speedX+=clamp(sx-a.speedX,-4.f,4.f);a.speedZ=sz;
  if(!practiceStep(index,{e.p.x+a.speedX,e.p.z+a.speedZ})){
   int side=(a.stuck++&1)?1:-1;bool moved=false;
   for(int angle:{512,-512,1024,-1024,2048}){
    float dir=yaw+locomotion::rad(angle*side);Pt test=pointAt(e.p,dir,200);
    if(practiceStep(index,test)){
     a.destination=pointAt(e.p,dir,25000);moved=true;break;
    }
   }
   if(!moved)a.attack=30;
  }
 }
 e.yaw=direction(e.p,h().p);
 a.altitude=4200+4.f*(30-abs((a.clock%120)-60));
 foePose(index,s.idle,0,0);
 lab::rotor(viz.pose,s,a.clock);
 viz.pitch=int(a.speedX*128/240);
 if(a.gunTime>0)--a.gunTime;
 else if(abs(h().p.x-e.p.x)<1800){
  a.gunTime=10+(w.random()&127);
  // em3e only requests the two gun effects inside the authored zone.
  auto x=e.p.x,y=e.y-a.altitude;
  if(x>13000&&x<26000&&y> -5200&&y< -3600){
   a.volley=(x<21400?1:0)|(x>17900?2:0);a.muzzle=propAge;
   sound=ShotFX;note("test-gunship");
  }
 }
}
bool practiceScript(int index,lab::Actor&a,Input in){
 auto&s=a.spec();auto&e=a.body;auto&pose=cast.at(index);
 auto len=[&](int n){return action::find(s.motion(n)).count();};
 if(lab::machine(s)){practiceFlight(index,a);return true;}
 if(s.ai==0x2d){armCapture(index,a,in);return true;}
 if(s.game==2&&s.ai==0x29){practiceSwarm(index,a,in);return true;}
 if(attachedPart(index,a,in))return true;
 if((s.game==2&&s.em==0x2c)||(s.game==3&&s.em==0x3a)){
  int n=s.game==2?1000:1001;
  foePose(index,n,min(a.clock-1,len(n)-1));
  return true;
 }
 if(s.part()){
  // No host. Keep the requested part inspectable without inventing a
  // locomotion or unauthorised hit for an unattached tendril.
  foePose(index,s.idle,a.clock%len(s.idle));return true;
 }
 if(s.game==2&&s.em==0x3b){
  if(a.attack)--a.attack;
  float day=direction(e.p,h().p);
  int delta=locomotion::delta(locomotion::angle(day)-locomotion::angle(e.yaw));
  if(!(a.clock&3))e.yaw+=locomotion::rad(clamp(delta,-2,2));
  if(!a.attack&&abs(delta)<=256&&dist(e.p,h().p)<1800&&((0x27e4>>(w.random()&15))&1)){
   a.attack=90;a.phaseClock=0;a.attacking=true;
  }
  int m=a.attacking?s.attack:s.idle;
  foePose(index,m,a.attacking?min(len(m)-1,a.phaseClock):a.clock%len(m));
  if(a.attacking){if(++a.phaseClock>=30){a.attacking=false;note("test-larva");}}
  else foeMove(index,e.yaw,float(s.walkSpeed));
  return true;
 }
 if(s.game==2&&s.em==0x2f){
  if(a.attack)--a.attack;
  if(!a.attacking&&!a.attack&&dist(e.p,h().p)<s.wake){
   a.attacking=true;a.struck=false;a.phaseClock=0;e.state=4;
  }
  int m=a.attacking?s.attack:s.idle;
  if(a.attacking&&a.phaseClock>=len(m)){
   a.attack=30+(w.random()&15);a.attacking=false;e.state=1;m=s.idle;
  }
  int k=a.attacking?a.phaseClock++:a.clock%len(m);
  foePose(index,m,k);
  e.yaw=locomotion::rad(a.attacking?1024:2048);pose.pitch=1024;
  if(a.attacking&&!a.struck&&(action::find(s.motion(m)).at(k).sequence&0x20000)&&
     int(e.y/1800)==int(height()/1800)){
   Mat joint[MaxParts];V pos[MaxParts];Pose tilted=pose.pose;
   Mat pitch=locomotion::rotation(0,{pi*.5f,0,0});
   tilted.origin=pitch*tilted.origin;tilted.joints[0]=pitch*tilted.joints[0];
   locomotion::skeleton(assets.models.at(e.type),tilted,{e.p.x,e.y,e.p.z},e.yaw,joint,pos);
   for(int n:{1,2})if(dist({pos[n].x,pos[n].z},h().p)<s.melee){
    foeStrike(index,s.power,in,false);a.struck=true;break;
   }
  }
  return true;
 }
 return false;
}
