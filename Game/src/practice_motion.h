// Runtime actors use the same weapon cone, obstruction tests, skin matrices,
// room collision and pair code. They never occupy a bit in the scenario.
template<class Cone>
void practiceContact(GunContact&hit,int gun,V origin,Mat inv,Cone wedge){
 for(auto&[index,a]:practice.actors){
  auto&e=a.body;auto&s=a.spec();
  if(!e.alive()||a.invulnerable||e.state==6||a.hidden||a.riding||a.spec().part())continue;
  auto&sp=cast.at(index);if(!sp.pose.ready)continue;
  auto&m=assets.models.at(e.type);
  Mat rot[MaxParts];V p[MaxParts];
  locomotion::skeleton(m,sp.pose,{e.p.x,e.y-a.altitude,e.p.z},e.yaw,rot,p);
  auto&t=weaponTable(gun,s.weaponClass());
  if(s.ai==32){
   dogContact(hit,index,t,origin,inv,wedge,p[1]);continue;
  }
  int radius=s.zombie()?400:s.radius;
  int dx=(int(origin.x)-int(p[0].x))>>1,dz=(int(origin.z)-int(p[0].z))>>1;
  int d=2*int(sqrt(double(dx)*dx+double(dz)*dz));
  if(d>=hit.dist||d>t.range+radius||!wedge(p[0],float(radius),t.width,t.origin))continue;
  if(!firearmRay(e.room,{origin.x,origin.z},origin.y,{p[0].x,p[0].z},p[0].y,height(),e.y))continue;
  float top=s.zombie()?p[1].y-600.f:min(e.y-a.altitude-s.bodyHeight,p[0].y-radius/2.f);
  float bottom=s.zombie()?p[6].y+1200.f:max(e.y-a.altitude,p[0].y+radius/2.f);
  auto v=inv*(V{p[0].x,top-radius/2.f,p[0].z}-origin);
  auto v2=inv*(V{p[0].x,bottom+radius/2.f,p[0].z}-origin);
  if(min(v.x,v2.x)>t.height||max(v.x,v2.x)<-t.height)continue;
  if((e.state==5||prone(e))&&v2.x<0&&sp.frame<55)continue;
  hit={index,2,radius,d,origin,p[0],s.zombie()?p[1]:p[0]};
 }
}
void practiceDamage(int index,int power,int cooldown,V at,bool light,bool closeShot=false){
 auto&a=practice.actors.at(index);auto&e=a.body;
 if(power<=0||a.riding||a.spec().part()||(a.spec().game==3&&a.spec().em==0x3a))return;
 a.invulnerable=cooldown;
 if(a.spec().ai==32){dogDamage(index,power,at,a.blasted,closeShot);return;}
 e.hp-=power;
 if(!a.spec().zombie()){
  a.attacking=false;a.phaseClock=0;a.struck=false;a.move=-1;
  if(e.hp<0){
   e.state=3;e.age=e.delay=0;note("test-defeated-"+to_string(index));
  }else if(!light||a.wait<=0){
   auto&s=a.spec();
   a.wait=16+(w.random()&15);
   e.state=(!light&&s.down>=0&&s.rise>=0)?5:2;
   e.age=0;note("test-hurt-"+to_string(index));
  }else a.wait=max(0,a.wait-12);
  if(a.spec().ai!=62)sprayBlood(index,at,0,propAge+1,light);
  return;
 }
 if(e.hp<0){
  e.state=3;e.age=e.delay=0;light=false;
  note("test-defeated-"+to_string(index));
 }else if(light&&e.state==1&&a.wait>0){
  a.wait=max(0,a.wait-12);
 }else{
  light=false;
  if((e.phase&32)&&a.spec().zombie()){
   e.phase&=~32;fallAfterThrow(e);
  }else if(e.state!=5){
   e.state=2;e.age=0;e.phase|=32;
  }
  note("test-hurt-"+to_string(index));
 }
 sprayBlood(index,at,0,propAge+1,light);
 if(!light)for(int i=1;i<=4;i++)sprayBlood(index,at+V{0,float(220+i*42),0},0x17d0,propAge+1+2*i,false);
}
void practiceHit(const GunContact&hit,int gun){
 auto&a=practice.actors.at(hit.index);
 auto&t=weaponTable(gun,a.spec().weaponClass());
 int band=hit.dist>t.midLimit?2:hit.dist>t.nearLimit?1:0;
 int damage=t.damage[band],count=t.count[band];
 if(a.spec().game==2){
  // Jill carries a knife, a handgun or a shotgun. RE2 uses its own
  // per-target records for the corresponding weapon class.
  int item=gun==1?1:(gun==4||gun==19)?7:2;
  const auto&rec=lab::catalogue.incoming.at({a.spec().em==0x4A?0x1E:a.spec().em,a.form,item});
  damage=rec.damage[band];count=rec.count[band];
 }
 if(a.spec().ai==32){
  int item=gun==1?1:(gun==4||gun==19)?(a.spec().game==2?7:gun):a.spec().game==2?2:gun;
  a.invulnerable=count;dogDamage(hit.index,damage,hit.blood,false,!band,item,band);return;
 }
 practiceDamage(hit.index,damage,count,hit.blood,gun==3||gun==18,(gun==4||gun==19)&&!band);
}
void practiceBlast(const Drum&drum){
 for(auto&[index,a]:practice.actors){
  auto&e=a.body;
  if(!e.alive()||a.blasted||a.invulnerable)continue;
  int power=blastPower(drum,e.p,e.y);
  if(!power)continue;
  a.blasted=true;
  practiceDamage(index,power,12,{e.p.x,e.y-1400,e.p.z},false);
 }
}
void practicePush(Pt old){
 for(auto&[index,a]:practice.actors){
  auto&e=a.body;int radius=a.spec().radius;
  if(!e.alive()||a.riding||a.parent>=0||abs(e.y-h().y)>1250)continue;
  if(a.spec().ai==32&&a.altitude)continue;
  if(e.state==5&&e.age>40)radius=100;
  auto block=[&](Pt center,int r){
   float d=dist(center,h().p);
   if(d<r+450&&d<dist(center,old)){
    auto q=pointAt(center,direction(center,h().p),float(r+450));
    if(dist(old,q)>dist(old,h().p)+2)q=old;
    h().p=locomotion::resolve(0,e.room,old,q,h().y).p;
   }
  };
  block(e.p,radius);
  for(auto&d:a.space.discs)block(d.placed(e.p,locomotion::bodyYaw(0,e.yaw)),d.radius);
 }
}
bool practiceStep(int index,Pt q){
 auto&a=practice.actors.at(index);auto&e=a.body;int radius=a.spec().radius;
 Pt result=e.room==Hall?locomotion::collision2(e.p,q,e.room,radius).p:
         locomotion::collision3(e.p,q,e.room,e.y,{},radius,0x4000).p;
 result=avoidBarrel(w,e.p,result,e.y,radius);
 float y=locomotion::ground(0,e.room,result,e.y);
 if(abs(y-e.y)>650||abs(result.x)>=32768||abs(result.z)>=32768||dist(result,e.p)>940||
    (dist(result,h().p)<radius+450&&dist(result,h().p)<dist(e.p,h().p))||
    !practiceFree(result,y,radius,index,&e.p)||
    !practiceEnvelope(a.space,result,y,e.yaw,index,&e.p))return false;
 bool moved=dist(e.p,result)>.5f;e.p=result;e.y=y;return moved;
}
void practiceActors(Input in,int holder){
 for(auto&[index,a]:practice.actors){
  if(holder>=0&&(index==holder||!a.spec().zombie()))continue;
  auto&e=a.body;auto&s=a.spec();auto&sp=cast.at(index);
  if(a.invulnerable)--a.invulnerable;
  const auto&m=assets.models.at(e.type);
  int n=e.age++;
  auto pose=[&](action::Id id,int k,int fade){
   sp.set(m,id,k,fade,e.p,e.yaw,e.room);
   sp.state=e.state;
  };
  if(!s.zombie()){
   if(s.ai==32)dogStep(index,in);else practiceFoe(index,a,in);
   if(practice.attached>=0||page!=Screen::Play){dogContinue(in,4,index+1);return;}
   continue;
  }
  auto special=[&](int move){return action::Id{2,e.type,move};};
  const bool re2=s.game==2;
  if(e.state==3){
   auto id=special(re2?2:3);int k=re2?0:10;
   if(n+k<action::find(id).count())pose(id,n+k,15);
   continue;
  }
  if(e.state==5){
   auto fall=special(re2?2:3),up=special(re2?9:10);
   int f=action::find(fall).count(),r=action::find(up).count();
   if(e.delay>0){
    --e.delay;
    if(e.delay<r)pose(up,r-1-e.delay,15);
    else pose(fall,min(n+20,f-1),15);
    continue;
   }
   e.state=1;e.age=0;a.wait=16+(w.random()&15);
  }
  if(e.state==12){
   int k=n+22;auto id=special(re2?13:14);
   if(k<action::find(id).count()){pose(id,k,7);continue;}
   e.state=1;e.age=0;
  }
  if(e.state==2){
   auto id=special(re2?4:5);auto&seq=action::find(id);
   if(n<seq.count()){
    V step=seq.at(n).travel-(n?seq.at(n-1).travel:V{});
    if(!n&&cosf(e.yaw-direction(e.p,h().p))>=0)step.x-=225;
    V v=locomotion::mulQ(locomotion::bodyYaw(0,e.yaw),step);
    practiceStep(index,{e.p.x+v.x,e.p.z+v.z});pose(id,n,15);continue;
   }
   e.state=1;e.age=0;
  }
  float d=dist(e.p,h().p);
  float heading=direction(e.p,h().p);
  int turn=locomotion::delta(locomotion::angle(heading)-locomotion::angle(e.yaw));
  int rate=d<3000?24:8;
  if(!a.clock||++a.clock>45){a.clock=1;rate+=24;}
  e.yaw=locomotion::rad(locomotion::angle(e.yaw)+clamp(turn,-rate,rate));
  if(holder<0&&d<s.melee&&abs(turn)<0x280&&int(-e.y/1800)==int(-height()/1800)&&
     !hurt&&!dodge&&!a.invulnerable&&!a.attack&&
     clearShot(e.room,e.p,e.y-1600,h().p,height()-1700)){
   if(in.pressed&Aim||((in.held&Aim)&&(in.pressed&Use))){
    dodge=14;a.attack=26;note("dodge");continue;
   }
   holder=index;beginGripTick(in,index);continue;
  }
  if(a.attack)--a.attack;
  bool approach=d<4000&&abs(turn)<0x400;
  int walk=re2?(a.course&1?2:0):a.course;
  action::Id id{1,e.type,walk+(approach?(re2?4:3):0)};
  const auto&track=action::find(id);
  int k=sp.id==id?(sp.frame+1)%track.count():0;
  auto v=track.at(k).travel-(k?track.at(k-1).travel:V{});
  if(!approach&&!a.invulnerable)v.x+=truncf(v.x*.3f)+3;
  auto step=[&](float yaw){
   V amount=locomotion::mulQ(locomotion::bodyYaw(0,yaw),v);
   return practiceStep(index,{e.p.x+amount.x,e.p.z+amount.z});
  };
  if(!step(e.yaw)){
   float side=(index&1?1:-1)*pi/4;
   if(!step(e.yaw+side))step(e.yaw-side);
  }
  pose(id,k,31);hitPose(index,sp);
 }
}
