// AN-CERBERUS 7 NEW. The coordination lives on the active actors,
// never in save flags. A target gets one direct approach, opposite
// flanks when space permits, and a lead point for a moving target.
int dogPackTick=-1;
struct PackTrack{Pt p{},speed{};int tick=-1;};
PackTrack dogTracks[2]{};
bool dogMember(Dog&d){
 using enum Canine;
 auto&e=combatant(d.index);
 if(!e.alive()||e.state==9||e.room!=h().room||d.waitingSignal||d.entered||
    d.pending>=0||d.house||d.returnWalk||dogFatal>=0)return false;
 return d.mode==Run||d.mode==Approach||d.mode==Skid||d.mode==Leap||
        d.mode==Rebound||d.mode==Land||d.mode==Flee;
}
bool dogPacker(Dog&d){
 return dogMember(d)&&d.path.phase<=DogPath::Flight;
}
Pt dogFront(Pt root,float yaw)const{
 auto step=locomotion::mulQ(locomotion::bodyYaw(0,yaw),{500,0,0});
 return {root.x+step.x,root.z+step.z};
}
bool dogOnStage(Dog&d){
 auto&e=combatant(d.index);
 if(!e.alive()||e.state==9||e.room!=h().room||d.waitingSignal||d.entered)return false;
 if(d.index<enemyMax)return true;
 auto a=practice.actors.find(d.index);
 return a!=practice.actors.end()&&!a->second.hidden;
}
bool dogWing(Dog&d,const Person&j,int role){
 auto&e=combatant(d.index);auto&s=d.pack;
 auto v=dogTracks[d.target?1:0].speed;
 float pace=dist({},v),radius=role==4&&pace>30?clamp(pace*12,1550.f,3450.f):2800.f;
 float heading=role==4&&pace>30?direction({},v):s.axis+locomotion::rad(role==2?1024:role==3?-1024:2048);
 for(int offset:{0,224,-224,448,-448})for(float scale:{1.f,.72f,1.22f}){
  auto q=pointAt(j.p,heading+locomotion::rad(offset),radius*scale);
  if(max(abs(q.x),abs(q.z))>32500)continue;
  auto y=locomotion::ground(0,e.room,q,j.y);
  if(abs(y-j.y)>320||!dogOpenLine(e.room,j.p,j.y,q,y))continue;
  float floor=0;
  if(!dogLane(d,q,q,y,floor,false)||!practiceFree(q,y,600,d.index))continue;
  bool reserved=false;
  for(auto&[index,b]:dogs)if(index!=d.index&&b.pack.group==s.group&&b.pack.flank&&
      dist(q,b.pack.goal)<1550){reserved=true;break;}
  if(reserved)continue;
  s.goal=q;return true;
 }
 return false;
}
void dogPackPlan(){
 if(dogPackTick==frame)return;
 dogPackTick=frame;
 for(int target=0;target<2;++target){
  auto&j=target?dogBuddy:h();
  auto&track=dogTracks[target];
  if(track.tick+1==frame&&dist(track.p,j.p)<550){
   track.speed.x=.45f*track.speed.x+.55f*(j.p.x-track.p.x);
   track.speed.z=.45f*track.speed.z+.55f*(j.p.z-track.p.z);
  }else track.speed={};
  track.p=j.p;track.tick=frame;
  vector<Dog*> active;U group=2166136261u+target;
  for(auto&[i,b]:dogs){
   if((b.target?1:0)!=target)continue;
   if(!dogPacker(b)){b.pack.role=0;b.pack.group=0;b.pack.flank=false;continue;}
   active.push_back(&b);group=(group^i)*16777619u;
  }
  if(active.size()<2){
   for(auto b:active){b->pack.role=0;b->pack.group=0;b->pack.flank=false;}
   continue;
  }
  auto range=[&](Dog*b){return dist(combatant(b->index).p,j.p);};
  bool changed=any_of(active.begin(),active.end(),[&](Dog*b){return b->pack.group!=group;});
  if(changed){
   auto distance=[&](Dog*b){return range(b)-(b->mode==Canine::Leap?100000.f:0.f);};
   stable_sort(active.begin(),active.end(),[&](Dog*a,Dog*b){return distance(a)<distance(b);});
   auto&lead=*active[0];
   float axis=direction(j.p,combatant(lead.index).p);
   int side=locomotion::delta(locomotion::angle(direction(j.p,combatant(active[1]->index).p))-locomotion::angle(axis))>=0?2:3;
   for(size_t n=0;n<active.size();++n){
    auto&s=active[n]->pack;
    s.group=group;s.role=n==0?1:n==1?side:n==2?5-side:4;
    s.leader=lead.index;s.axis=axis;s.born=frame;s.planned=-1;
    s.flank=s.arrived=false;s.blocked=s.wait=0;s.origin=j.p;
   }
  }
  for(auto b:active){
   auto&s=b->pack;
   if(s.role==1||b->lift.top){s.goal=j.p;s.flank=false;continue;}
   if(s.arrived&&range(b)>4000&&dist(j.p,s.origin)>1800){s.arrived=false;s.born=frame;s.planned=-1;}
   if(s.arrived||b->mode==Canine::Leap||b->mode==Canine::Land||b->mode==Canine::Rebound)continue;
   if(s.planned>=0&&frame-s.planned<8)continue;
   if(s.planned>=0&&dist(j.p,s.origin)<480&&s.flank)continue;
   s.planned=frame;s.origin=j.p;s.goal=j.p;
   s.flank=dogWing(*b,j,s.role);
   if(!s.flank&&active.size()==2&&s.role!=4&&dogWing(*b,j,5-s.role)){s.role=5-s.role;s.flank=true;}
  }
 }
}
void dogPackStart(Dog&d){
 auto&e=combatant(d.index);
 auto&s=d.pack;s.previous=e.p;s.previousYaw=e.yaw;s.yield=-1;
 s.push={};s.open=false;s.muzzle={d.jaw.x,d.jaw.z};
 s.action=d.mode==Canine::Rebound||d.mode==Canine::Hit||d.mode==Canine::Rise?4:
          d.lift.action!=Lift::Free||d.lift.top?5:0;
 if(dogs.size()>1)dogPackPlan();
 else{s.role=0;s.group=0;s.flank=false;}
 s.wish=s.group?s.goal:d.aimPoint;
}
// Use both the instantaneous +500 forward OBA centre and the root.
// An already touching pair may move apart. Neither actor pushes its
// neighbour through scenery. Attack, recoil and turn-only ticks count.
int dogCrowds(Dog&d,Pt p,float yaw,float floor){
 if(dogs.size()<2||dogFatal>=0||d.waitingSignal||d.entered||d.house)return -1;
 auto&previous=d.pack;
 auto c=dogFront(p,yaw),prior=dogFront(previous.previous,previous.previousYaw);
 for(auto&[index,b]:dogs){
  if(index==d.index||!dogOnStage(b))continue;
  auto&a=combatant(index);
  if(abs(a.y-floor)>1250)continue;
  if(!d.pack.group&&!b.pack.group&&!dogMember(d)&&!dogMember(b))continue;
  auto q=dogFront(a.p,a.yaw);
  auto nearer=[](Pt at,Pt old,Pt obstacle,float gap){
   float next=dist(at,obstacle);
   return next<gap&&next+.4f<dist(old,obstacle);
  };
  if(nearer(c,prior,q,1200)||nearer(p,previous.previous,a.p,1000)||
     nearer(p,previous.previous,q,850)||nearer(c,prior,a.p,850))return index;
  // A tracked head can extend to one side of the front disk. Sweep
  // its joint against a local rear cap only when closing from behind.
  // Keep the original attack, vertical separation and stair clearance.
  // Probe running approaches before the turn. Slow, yielding feet
  // use the ordinary disks while the dog in front moves clear.
  if(!previous.open||!d.neckTrack||d.airborne||b.airborne||
     d.lift.top||b.lift.top||d.path.phase!=DogPath::Direct||abs(a.y-floor)>180||
     d.mode!=Canine::Run||b.mode!=Canine::Run||d.speed-b.speed<=96||
     abs(locomotion::delta(locomotion::angle(yaw)-locomotion::angle(a.yaw)))>1024)continue;
  auto gap=dist(p,a.p);
  if(gap>2080||(q.x-a.p.x)*(p.x-a.p.x)+(q.z-a.p.z)*(p.z-a.p.z)>-240*gap)continue;
  auto old=previous.muzzle;
  auto turn=locomotion::bodyYaw(0,wrap(yaw-previous.previousYaw));
  auto v=locomotion::mulQ(turn,{old.x-previous.previous.x,0,old.z-previous.previous.z});
  Pt tip{p.x+v.x,p.z+v.z};
  Pt rear{a.p.x-(q.x-a.p.x)*.28f,a.p.z-(q.z-a.p.z)*.28f};
  // The slot ahead can still have its previous tick's coordinates.
  // Allow for its measured stride, never extrapolate a stationary actor.
  if(b.stamp<frame&&b.pack.group&&b.mode==Canine::Run){
   rear.x+=clamp(a.p.x-b.pack.previous.x,-240.f,240.f);
   rear.z+=clamp(a.p.z-b.pack.previous.z,-240.f,240.f);
  }
  if(nearer(tip,old,rear,835))return index;
 }
 return -1;
}
void dogPackEnd(Dog&d){
 if(dogs.size()<2||d.entered||d.waitingSignal||d.house||dogFatal>=0)return;
 auto&e=combatant(d.index);auto&s=d.pack;
 if(!e.alive())return;
 int peer=dogCrowds(d,e.p,e.yaw,e.y);
 if(peer>=0){
  int from=locomotion::angle(s.previousYaw);
  int delta=locomotion::delta(locomotion::angle(e.yaw)-from);
  for(int n=7;n>=0;--n){
   auto a=locomotion::rad(from+delta*n/8);
   if(dogCrowds(d,e.p,a,e.y)<0){e.yaw=a;break;}
  }
  s.yield=peer;
 }
 // On a rebound the body can rotate after its translation was refused.
 // Check the final discs, including a stationary centre on a diagonal
 // wall. Do not trap a pack member between this wall and its neighbour.
 if(s.group&&!d.lift.top&&d.lift.action==Lift::Free&&
    d.mode==Canine::Rebound&&(!d.airborne||dogSlopeAt(e.room,e.p,e.y))&&
    abs(locomotion::ground(0,e.room,s.previous,e.y)-e.y)<80){
  auto depth=[&](Pt p,int radius){
   auto hit=e.room==Hall?locomotion::collision2(p,p,e.room,radius):
            locomotion::collision3(p,p,e.room,e.y-d.air,{},radius,d.barred?0xc000:0x4000);
   return dist(hit.p,p);
  };
  if(depth(dogFront(e.p,e.yaw),600)>16||depth(e.p,270)>16){
   int face=locomotion::angle(s.previousYaw);
   int turn=locomotion::delta(locomotion::angle(e.yaw)-face);
   float nose=max(16.f,depth(dogFront(s.previous,s.previousYaw),600));
   float rear=max(16.f,depth(s.previous,270));
   for(int t=8;t>=0;--t){
    float yaw=locomotion::rad(face+turn*t/8);
    Pt q{s.previous.x+roundf((e.p.x-s.previous.x)*t/8),s.previous.z+roundf((e.p.z-s.previous.z)*t/8)};
    if(depth(dogFront(q,yaw),600)>nose||depth(q,270)>rear||dogCrowds(d,q,yaw,e.y)>=0)continue;
    s.push.x+=q.x-e.p.x;s.push.z+=q.z-e.p.z;
    e.p=q;e.yaw=yaw;break;
   }
  }
 }
 if(!s.group||d.lift.top||d.lift.action!=Lift::Free||d.path.phase>DogPath::Stair||
    d.airborne||d.mode!=Canine::Run&&d.mode!=Canine::Skid||
    dist(s.stop,e.p)>110||abs(locomotion::delta(locomotion::angle(e.yaw)-s.stopYaw))>240){
  s.stop=e.p;s.stopYaw=locomotion::angle(e.yaw);s.held=s.brace=s.trapped=0;s.releaseStep={};
 }else{
  ++s.held;
  // An actor may have closed this side after the release began.
  // Reopen both directions after three genuinely blocked strides.
  if(dist(e.p,s.previous)>3)s.trapped=0;
  else if(++s.trapped==3)s.releaseStep={};
 }
 if(s.group){
  d.body=dogFront(e.p,e.yaw);d.haveBody=true;
 }
 if(!dogPacker(d)){s.flank=false;s.group=0;s.role=0;}
}
int dogOtherAttack(Dog&d){
 for(auto&[index,b]:dogs)if(index!=d.index&&dogOnStage(b)&&b.target==d.target&&
    (b.mode==Canine::Leap||(b.mode==Canine::Land&&b.airborne)||
     (b.mode==Canine::Rebound&&b.tick<8)||b.path.phase==DogPath::Flight))return index;
 return -1;
}
// A second sector remains open during another leap. Reserve the actual
// approach up to the bite, not the whole target including its far side.
int dogLanePeer(Dog&d,const Person&j,float heading){
 using namespace locomotion;
 auto&e=combatant(d.index);
 float range=dist(e.p,j.p);
 float reach=clamp(range-920.f,550.f,4000.f);
 for(auto&[index,b]:dogs){
  if(index==d.index||!dogOnStage(b))continue;
  auto&a=combatant(index);if(abs(e.y-a.y)>1100)continue;
  auto center=dogFront(a.p,a.yaw);
  bool strike=b.mode==Canine::Leap||b.mode==Canine::Land&&b.airborne||
              b.mode==Canine::Rebound&&b.tick<6;
  if(strike&&dist(a.p,e.p)<3800&&abs(delta(angle(direction(j.p,e.p))-angle(direction(j.p,a.p))))<740)
   return index;
  for(float at=550;at<=reach;at+=200){
   auto p=pointAt(e.p,heading,at);
   if(dist(p,center)<1190||dist(p,a.p)<850)return index;
  }
 }
 return -1;
}
bool dogPackAttack(Dog&d,const Person&j){
 // A grappling enemy occupies a real lane in front of the victim.
 // Keep looking for another approach. Never interrupt a launched dog.
 int holder=grabber>=0?grabber:practice.attached;
 if(!d.target&&holder>=0&&holder!=d.index){
  auto&actor=combatant(holder);auto&e=combatant(d.index);
  if(actor.room==e.room&&abs(actor.y-e.y)<1250){
   Pt step{j.p.x-e.p.x,j.p.z-e.p.z};
   float t=clamp(((actor.p.x-e.p.x)*step.x+(actor.p.z-e.p.z)*step.z)/
                 max(1.f,step.x*step.x+step.z*step.z),0.f,1.f);
   if(dist(actor.p,{e.p.x+t*step.x,e.p.z+t*step.z})<1000.f)return false;
  }
 }
 if(dogs.size()<=1||!d.pack.group)return true;
 int other=dogLanePeer(d,j,combatant(d.index).yaw);
 if(other>=0){d.pack.yield=other;return false;}
 d.pack.arrived=true;d.pack.flank=false;d.pack.release=frame;
 return true;
}
// Use the live collision cylinders to distinguish a passage from open
// ground. A dog occupying a side lane is not an immovable wall.
bool dogOpenArc(Dog&d,const Person&j){
 using namespace locomotion;
 auto&e=combatant(d.index);
 if(d.lift.top||d.lift.action!=Lift::Free||d.path.align||abs(e.y-j.y)>320)return false;
 auto&s=d.pack;
 if(frame>=s.roomCheck){
  s.roomCheck=frame+6;
  auto free=[&](Pt center){
   int rays=0;
   for(int off:{0,1024,2048,3072,512,1536,2560,3584}){
    auto p=dogAhead(center,off,2200);float floor=e.y;
    if(dogLane(d,center,p,e.y,floor,false)&&abs(e.y-floor)<200&&++rays>=3)return true;
   }
   return false;
  };
  if(free(dogFront(e.p,e.yaw))||free(j.p))s.roomUntil=frame+50;
 }
 if(frame<=s.roomUntil)return true;
 for(auto&[index,b]:dogs)if(d.index!=index&&b.pack.group==s.group&&b.pack.roomUntil>frame&&
   abs(e.y-combatant(index).y)<240&&dist(e.p,combatant(index).p)<4200)return true;
 return false;
}
// Hold a lane open for the dog already ahead. The trailing dog
// can back away, but never changes another actor's coordinates.
bool dogYieldLane(Dog&d,const Person&j,float range){
 using namespace locomotion;
 auto&s=d.pack;
 if(!s.group||d.tick<2||d.path.phase!=DogPath::Direct||dogFatal>=0||
    d.lift.top||d.lift.action!=Lift::Free||d.path.align||
    (d.mode!=Canine::Run&&d.mode!=Canine::Approach&&d.mode!=Canine::Skid))return false;
 auto&e=combatant(d.index);
 // A change of level belongs to terrain navigation. A pursuer still on
 // the old landing must not hold up the route while waiting for a peer.
 if(abs(e.y-j.y)>320)return false;
 s.open=dogOpenArc(d,j);
 if(!s.open&&s.wait>=8&&d.lift.action==Lift::Free&&!d.lift.top&&abs(e.y-j.y)<260){
  s.roomUntil=frame+14;s.open=true;
 }
 if(s.open){s.wait=0;return false;}
 float priority=range-(s.role==1?220:0);
 int owner=-1;float closest=2750;
 for(auto&[index,b]:dogs){
  if(index==d.index||!dogOnStage(b)||b.pack.group!=s.group)continue;
  auto&a=combatant(index);
  if(abs(e.y-a.y)>1250)continue;
  float separation=dist(e.p,a.p);
  if(separation>=closest)continue;
  bool strike=b.mode==Canine::Leap||b.mode==Canine::Land||b.mode==Canine::Rebound;
  float rank=dist(a.p,j.p)-(b.pack.role==1?220:0);
  if(!strike&&(rank>priority||(rank==priority&&index>d.index)))continue;
  int lane=abs(delta(angle(direction(j.p,e.p))-angle(direction(j.p,a.p))));
  if(separation>1850&&(!strike&&(s.flank||lane>480)))continue;
  if(separation>2050&&!strike&&dist(a.p,j.p)>2800)continue;
  closest=separation;owner=index;
 }
 if(owner<0){s.wait=0;return false;}
 auto&a=combatant(owner);
 int turn=clamp(d.turn,32,64);
 int diff=delta(angle(direction(e.p,a.p))-angle(e.yaw));
 s.yield=owner;++s.wait;s.action=2;s.wish=a.p;
 d.path.probe=0;d.stuck=0;d.speed=0;
 if(closest<2130){
  int step=clamp(diff,-turn,turn);
  e.yaw=rad(angle(e.yaw)+step);
  if(abs(diff)<1050){
   if(s.wait<=4&&closest<1780&&(frame>=s.backUntil||frame==s.lastBack+1&&s.wait>1)&&dogMove(d,-65)){
    s.lastBack=frame;s.backUntil=frame+20;
    d.speed=-65;dogPose(d,9,s.wait%action::find({1,d.token,9}).count(),15);return true;
   }
  }else if(dogMove(d,75)){
   d.speed=75;dogRunPose(d,step);return true;
  }
 }
 // No forward motion is safe here. Keep normal breathing in the wait
 // until the space in front clears or a different dog takes the turn.
 dogPose(d,0,s.wait%action::find({1,d.token,0}).count(),15);
 return true;
}
// If the nose is already against an obstacle the forefeet can act
// as the pivot. This is a rotation, not a reverse translation. Sample
// the swept root. The front disc can only shift by actual wall relief.
bool dogPackPivot(Dog&d,const Person&j,int preferred){
 using namespace locomotion;
 auto&e=combatant(d.index);auto&s=d.pack;
 int face=angle(e.yaw);auto front=dogFront(e.p,e.yaw);
 auto supported=[&](Pt p){
  if(abs(ground(0,e.room,p,e.y)-e.y)>90)return false;
  auto hit=e.room==Hall?collision2(e.p,p,e.room,270):
           collision3(e.p,p,e.room,e.y,{},270,d.barred?0xc000:0x4000);
  if(hit.flags&0x100||dist(avoidBarrel(w,e.p,p,e.y,270),p)>=4)return false;
  float depth=dist(hit.p,p);
  if(depth<4)return true;
  auto old=e.room==Hall?collision2(e.p,e.p,e.room,270):
           collision3(e.p,e.p,e.room,e.y,{},270,d.barred?0xc000:0x4000);
  return depth<dist(old.p,e.p);
 };
 int sign=s.pivot?s.pivot>0?1:-1:preferred>=0?1:-1;
 for(int dir:{sign,-sign}){
  // Don't mirror a blocked pivot on the next step. Before reversing
  // make sure the feet can travel past the last footprint.
  if(s.pivot*dir<0&&s.held<5)continue;
  auto collision=[&](Pt p){return e.room==Hall?collision2(p,p,e.room,600):
       collision3(p,p,e.room,e.y,{},600,d.barred?0xc000:0x4000);};
  auto hit=collision(front);float pressure=dist(front,hit.p);
  // As the muzzle swings clear, rotate about the middle or the rear
  // feet if a wall would stop the hips crossing the original arc.
  for(int support:{0,1,2})for(int contact:{1,0}){
   if(support&&(!(d.walkContact&0x20)||d.path.phase>DogPath::Detour))continue;
   if(contact&&pressure<5)continue;
   Pt p=e.p,fix{};bool valid=true;
   if(contact){
    float scale=min(1.f,24.f/pressure);
    fix={roundf(scale*(hit.p.x-front.x)),roundf(scale*(hit.p.z-front.z))};
   }
   int look=s.pivot*dir<0?288:96;
   for(int n=32;n<=look;n+=32){
    float yaw=rad(face+dir*n);
    auto v=dogFront({},yaw);float f=min(1.f,n/96.f);
    Pt center{front.x+roundf(fix.x*f+support*.5f*(e.p.x+v.x-front.x)),
              front.z+roundf(fix.z*f+support*.5f*(e.p.z+v.z-front.z))};
    if(support){
     auto block=e.room==Hall?collision2(front,center,e.room,600):
                collision3(front,center,e.room,e.y,{},600,d.barred?0xc000:0x4000);
     if((block.flags&0x100)||dist(block.p,center)>max(3.f,pressure)||
        dist(avoidBarrel(w,front,center,e.y,600),center)>3||
        abs(ground(0,e.room,center,e.y)-ground(0,e.room,front,e.y))>90||
        dist(center,j.p)<min(1050.f,dist(front,j.p))){valid=false;break;}
    }
    Pt q{center.x-v.x,center.z-v.z};
    if(!supported(q)||!practiceFree(q,e.y,600,d.index,&e.p)||
       dist(q,j.p)<760&&dist(q,j.p)<dist(e.p,j.p)||dogCrowds(d,q,yaw,e.y)>=0||
       contact&&(dist(collision(center).p,center)>=pressure||abs(ground(0,e.room,center,e.y)-e.y)>90||
                dist(center,j.p)<1050&&dist(center,j.p)<dist(front,j.p))){valid=false;break;}
    if(n==96)p=q;
   }
   if(!valid)continue;
   if((p.x-e.p.x)*s.releaseStep.x+(p.z-e.p.z)*s.releaseStep.z<0||
      s.held>=4&&s.reverses({p.x-e.p.x,p.z-e.p.z}))continue;
   e.yaw=rad(face+dir*96);e.p=p;e.y=ground(0,e.room,p,e.y);
   d.body=dogFront(p,e.yaw);d.haveBody=true;d.speed=0;
   s.push=fix;s.steer=dir*96;s.pivot=dir*(s.pivot*dir>0?abs(s.pivot)+1:1);++s.blocked;
   dogRunPose(d,s.steer);return true;
  }
 }
 return false;
}
// An impact can wedge the +500 cylinder between a wall and another
// dog. A pure pivot keeps that cylinder trapped. Let the feet step
// along the tangent during the turn, on this floor only. Both ends of
// the body must keep or improve their clearance throughout the step.
bool dogPackFreeStep(Dog&d,const Person&j,int preferred){
 using namespace locomotion;
 auto&e=combatant(d.index);auto&s=d.pack;
 int face=angle(e.yaw);Pt front=dogFront(e.p,e.yaw);
 auto depth=[&](Pt old,Pt q,int r){
  auto hit=e.room==Hall?collision2(old,q,e.room,r):
           collision3(old,q,e.room,e.y,{},r,d.barred?0xc000:0x4000);
  if(hit.flags&0x100||dist(avoidBarrel(w,old,q,e.y,r),q)>=4)return FLT_MAX;
  return dist(hit.p,q);
 };
 // On a slope the probe is 500 ahead of the feet. Its initial
 // height can differ substantially from the root, even at rest.
 float support=ground(0,e.room,front,e.y);
 bool slope=abs(support-e.y)<=650&&
            (dogSlopeAt(e.room,front,support)||dogSlopeAt(e.room,e.p,e.y));
 float nose=depth(front,front,600),rear=depth(e.p,e.p,270);
 if(nose==FLT_MAX||rear==FLT_MAX)return false;
 float best=FLT_MAX;int turn=0;Pt place{};
 for(int step:{96,-96,64,-64,32,-32,0})for(int side:{1,-1})for(int off:{1024,840,560})for(int length:{92,72,48,20}){
  int course=face+step+side*off;
  // Release a jam in one direction. Minimising distance to the target
  // at each step lets a lateral move undo itself on the next tick.
  // The committed direction expires once the real footprint is clear.
  auto end=dogAhead(e.p,course,length);
  if((end.x-e.p.x)*s.releaseStep.x+(end.z-e.p.z)*s.releaseStep.z<0||
     s.reverses({end.x-e.p.x,end.z-e.p.z}))continue;
  Pt root{},center{};float a=0,b=0;bool ok=true;
  for(int n:{1,2,3}){
   float yaw=rad(face+step*n/3);
   root=dogAhead(e.p,course,length*n/3);center=dogFront(root,yaw);
   a=max(depth(front,center,600),depth(center,center,600));
   b=max(depth(e.p,root,270),depth(root,root,270));
   if(a>max(3.f,nose)||b>max(3.f,rear)||abs(ground(0,e.room,root,e.y)-e.y)>90||
      abs(ground(0,e.room,center,e.y)-(slope?support:e.y))>(slope?165:100)||
      dogCrowds(d,root,yaw,e.y)>=0||
      !practiceFree(root,e.y,600,d.index,&e.p)||
      dist(center,j.p)<1050&&dist(center,j.p)<dist(front,j.p)||
      dist(root,j.p)<760&&dist(root,j.p)<dist(e.p,j.p)){ok=false;break;}
  }
  if(!ok||nose+rear>6&&a+b>=nose+rear||s.pivot*step<0&&s.held<8)continue;
  float score=(a+b)*12+abs(delta(preferred-step))*.45f+dist(root,j.p)+abs(s.angular-step)*.6f-
              min(110.f,dist(center,front))*.4f+(step*s.steer<0?50:0);
  if(score<best){best=score;place=root;turn=step;}
 }
 if(best==FLT_MAX)return false;
 if(s.releaseStep.x==0&&s.releaseStep.z==0)s.releaseStep={place.x-e.p.x,place.z-e.p.z};
 e.p=place;e.yaw=rad(face+turn);e.y=ground(0,e.room,place,e.y);
 d.body=dogFront(e.p,e.yaw);d.haveBody=true;d.speed=0;
 s.steer=turn;s.pivot=0;s.blocked=0;d.stuck=0;s.action=3;
 dogRunPose(d,turn);return true;
}
// Plan a moving turn with the same forward OBA used by dogMove. The
// distant samples only rank routes. The current step must be safe and
// still goes through normal room geometry and the other actors.
bool dogPackHunt(Dog&d,const Person&j,float range){
 using namespace locomotion;
 using enum Canine;
 auto&s=d.pack;
 if(!s.open||!s.group||d.path.phase!=DogPath::Direct||dogFatal>=0||
    d.mode!=Run&&d.mode!=Skid||d.lift.top||d.path.align)return false;
 auto&e=combatant(d.index);
 bool direct=dogOpenLine(e.room,e.p,e.y,j.p,j.y);
 if(!direct&&range>6500&&d.mode!=Skid&&s.blocked<3)return false;
 if(d.mode==Skid){d.mode=Run;d.tick=1;d.offset=0;}
 int face=angle(e.yaw),aim=angle(direction(e.p,j.p));
 if(s.flank&&(dist(e.p,s.goal)<1100||frame-s.born>75||s.blocked>=12)){
  s.arrived=true;s.flank=false;
 }
 int peer=range<5200?dogLanePeer(d,j,rad(aim)):-1;
 bool protectedTarget=d.target?dogBuddy.flinch>0:hurt>0;
 bool freeShot=range<4000&&clearShot(e.room,e.p,e.y-950,j.p,j.y-950)&&!protectedTarget;
 bool aligned=abs(delta(aim-face))<=255;
 bool closeRange=range<2100;
 if(freeShot&&aligned&&(!s.flank||closeRange)&&dogPackAttack(d,j)){
  d.choice=3;d.enter(Leap);s.wish=j.p;s.arc=s.commit=s.blocked=s.pivot=0;
  return true;
 }
 // A turn committed on the forefeet must release along the chosen
 // arc. A one-tick reflected slide can otherwise undo the same pivot.
 if(s.pivot&&abs(s.pivot)<22&&abs(delta(aim-face))>210&&
    (delta(aim-face)*s.pivot>0||abs(delta(aim-face))>1680)){
  if(dogPackPivot(d,j,delta(aim-face)))return true;
  if((d.walkContact&0x20)&&dogPackFreeStep(d,j,delta(aim-face)))return true;
 }
 // Reconsider which side to pass once the neighbour has moved. Keep
 // the turn stable through the pass instead of mirroring every tick.
 bool bypass=peer>=0||protectedTarget&&range<3600;
 if(s.commit>0)--s.commit;
 if(bypass&&!s.commit){
  if(peer>=0){
   auto p=combatant(peer).p;
   s.arc=delta(angle(direction(j.p,e.p))-angle(direction(j.p,p)))>=0?1:-1;
  }else s.arc=s.role==3?-1:1;
  s.commit=7;
 }
 Pt goal=s.flank?s.goal:j.p;
 if(bypass&&(!s.flank||closeRange)){
  auto flank=[&](int side){return dogAhead(j.p,aim+2048+side*650,clamp(int(range),2450,3450));};
  goal=flank(s.arc);
  if(!dogOpenLine(e.room,e.p,e.y,goal,e.y)&&dogOpenLine(e.room,e.p,e.y,flank(-s.arc),e.y)){
   s.arc=-s.arc;goal=flank(s.arc);
  }
 }
 if(peer>=0){s.yield=peer;s.action=3;}
 else s.action=1;
 d.aimPoint=s.wish=goal;
 int target=direct?angle(direction(e.p,goal)):dogChase(d,goal,e.y,true);
 int diff=delta(target-face);
 // A five-step probe can alternately prefer a full turn and straight
 // travel at a clearance threshold. Test a continuous turn as well.
 int wanted=clamp(diff,-128,128);
 int smooth=s.angular+clamp(wanted-s.angular,-48,48);
 if(abs(diff)<=48)smooth=wanted;
 auto bendCost=[&](int turn){
  int change=abs(turn-s.angular);
  return change*.42f+max(0,change-64)*1.6f+(turn*s.angular<0?90.f:0.f);
 };
 int pace=min(240,max(0,d.speed)+40);
 if(abs(diff)>520)pace=max(60,min(pace,max(80,d.speed-48)));
 auto front=dogFront(e.p,e.yaw);
 struct Option{int turn=0,run=0;float score=FLT_MAX;int offset=0;}best;
 auto consider=[&](int turn,int speed){
  int yaw=face+turn;float heading=rad(yaw);
  auto root=dogAhead(e.p,yaw,speed),center=dogFront(root,heading);
  if(dogCrowds(d,root,heading,e.y)>=0)return;
  if(dist(center,j.p)<1050&&dist(center,j.p)<=dist(front,j.p))return;
  float floor=e.y;
  if(!dogLane(d,front,center,e.y,floor,false)||abs(floor-e.y)>300)return;
  if(speed&&!practiceFree(root,floor,600,d.index,&e.p))return;
  float score=abs(delta(target-yaw))*.72f+bendCost(turn)+
              dist(root,goal)-speed*.8f;
  if(s.steer*turn<0&&abs(diff)>160)score+=120;
  if(!speed){
   score+=420-abs(turn)*2;
   if(s.steer*turn<0&&s.blocked>=2)score+=360;
  }
  // Predict the same turn-limited pace used by the real dog. Assuming
  // acceleration to 240 on a tight bend makes a clear lane look blocked
  // on alternate steps and repeatedly straightens the steering.
  int futureSpeed=speed;
  for(int tick=1;tick<=5;++tick){
   if(tick>1){
    int goalAngle=angle(direction(root,goal)),error=delta(goalAngle-yaw);
    yaw+=clamp(error,-112,112);
    futureSpeed=abs(error)>520?max(80,futureSpeed-48):min(futureSpeed+40,240);
    auto q=dogAhead(root,yaw,futureSpeed);
    auto c=dogFront(q,rad(yaw));
    if(!dogLane(d,center,c,floor,floor,false)){
     score+=(6-tick)*115;break;
    }
    center=c;root=q;
   }
   for(auto&[index,b]:dogs){
    if(index==d.index||!dogOnStage(b))continue;
    auto&a=combatant(index);
    if(abs(e.y-a.y)>1200)continue;
    int velocity=b.mode==Rebound?-70:b.mode==Leap?min(280,b.speed+65):clamp(b.speed,0,180);
    auto q=dogAhead(dogFront(a.p,a.yaw),angle(a.yaw),min(tick-1,3)*velocity);
    auto gap=dist(center,q);
    if(gap<1750)score+=(1750-gap)*(.09f*(6-tick));
   }
   if(dist(center,j.p)<1100&&(!freeShot||s.flank||peer>=0))score+=(6-tick)*90;
  }
  if(score<best.score)best={turn,speed,score};
 };
 if(smooth&&smooth!=wanted&&abs(smooth)!=64&&abs(smooth)!=128)consider(smooth,pace);
 if(abs(diff)>520&&abs(s.angular)<80)consider(diff>0?24:-24,pace);
 for(int step:{wanted,128,-128,64,-64,0}){
  consider(step,pace);
  if(pace>92)consider(step,82);
 }
 if(best.score==FLT_MAX){
  // A planted forefoot can release a wall contact while the hind feet
  // follow one arc. Prefer that to competing reflected slide vectors.
  if((d.walkContact&0x20)&&abs(delta(aim-face))>160&&abs(s.pivot)<22&&dogPackPivot(d,j,delta(aim-face)))return true;
  // When the front disc is blocked the feet can still turn forward
  // along its tangent. Recheck the whole step against the real scene,
  // both bodies and the player. Never translate towards the tail.
  for(int turn:{wanted,128,-128,80,-80,32,-32}){
   float yaw=rad(face+turn);
   for(int off:{0,448,-448,800,-800})for(int speed:{88,48}){
    auto p=dogAhead(e.p,face+turn+off,speed);
    auto c=dogFront(p,yaw);
    if(dogCrowds(d,p,yaw,e.y)>=0||!practiceFree(p,e.y,600,d.index,&e.p)||
       dist(c,j.p)<1050&&dist(c,j.p)<=dist(front,j.p))continue;
    float floor=e.y;
    if(!dogLane(d,front,c,e.y,floor,false)||abs(floor-e.y)>300)continue;
    float score=abs(diff-turn)*.4f+dist(p,goal)+abs(off)*.09f-speed+bendCost(turn);
    if(turn*s.steer<0&&abs(diff)>160)score+=120;
    if(score<best.score)best={turn,speed,score,off};
   }
  }
 }
 if(best.score==FLT_MAX){
  // A contact can start inside the nominal clearance after a jump.
  // Probe a short forward slide on copies, with the exact same SCA,
  // player, dog and floor contacts as the step that would be applied.
  Dog sample=d;
  for(int turn:{wanted,128,-128,80,-80,0})for(int off:{0,512,-512,864,-864}){
   auto trial=e;trial.yaw=rad(face+turn);sample.body=d.body;sample.haveBody=d.haveBody;
   if(!dogMove(sample,94,off,&trial)||dist(trial.p,e.p)>166||abs(e.y-trial.y)>300)continue;
   auto p=dogFront(trial.p,trial.yaw);
   if(dist(p,j.p)<1050&&dist(p,j.p)<dist(front,j.p))continue;
   auto shift=Pt{trial.p.x-e.p.x,trial.p.z-e.p.z};
    if(s.pivot&&turn*s.pivot<0&&shift.x*s.shift.x+shift.z*s.shift.z<0)continue;
   float cost=dist(trial.p,goal)+abs(diff-turn)*.5f+abs(off)*.1f+dist(sample.pack.push,{})+
              bendCost(turn)+dist(shift,s.shift)*.8f;
   if(cost<best.score)best={turn,94,cost,off};
  }
 }

 if(best.score==FLT_MAX){
  // A recoil can leave the moving front cylinder pressed into a wall.
  // Permit only a turn reducing that existing contact, with the root
  // fixed. The same test applies to a neighbour and the player's disc.
  auto depth=[&](Pt p){
   auto hit=e.room==Hall?collision2(front,p,e.room,600):
       collision3(front,p,e.room,e.y,{},600,d.barred?0xc000:0x4000);
   return dist(hit.p,p);
  };
  float old=depth(front);
  for(int turn:{128,-128,80,-80,40,-40,16,-16}){
   auto yaw=rad(face+turn);
   auto p=dogFront(e.p,yaw);float pressure=depth(p);
   if(pressure>=old||dogCrowds(d,e.p,yaw,e.y)>=0||
      dist(p,j.p)<1050&&dist(p,j.p)<dist(front,j.p))continue;
   float cost=pressure*16+abs(diff-turn)/8+bendCost(turn);
   if(cost<best.score)best={turn,0,cost};
  }
 }
 if(best.score==FLT_MAX&&abs(s.pivot)<22&&dogPackPivot(d,j,diff))return true;
 if(!best.run&&s.pace>32&&s.angular==0){
  // Carry a short step through the bend if the full stride would
  // touch a neighbour. Otherwise leave the turn genuinely planted.
  for(int turn:{wanted,64,-64,32,-32,0})consider(turn,32);
 }
 if(best.score==FLT_MAX)for(int turn:{128,-128,80,-80,40,-40,20,-20,10,-10})consider(turn,0);
 if(best.score==FLT_MAX){
  // Truly wedged. Do not manufacture a reverse run or force a bite.
  ++s.blocked;d.speed=0;dogPose(d,0,d.tick%action::find({1,d.token,0}).count(),7,true);
  return true;
 }
 s.steer=best.turn;
 e.yaw=rad(face+best.turn);
 bool advanced=best.run&&dogMove(d,best.run,best.offset);
 if(advanced){s.blocked=0;s.pivot=0;d.stuck=0;}
 else ++s.blocked;
 d.speed=advanced?best.run:0;
 dogRunPose(d,best.turn);
 return true;
}
bool dogPackRun(Dog&d,const Person&j,float range){
 using namespace locomotion;
 auto&s=d.pack;
 if(!s.group||d.mode!=Canine::Run||d.tick<2||d.path.phase!=DogPath::Direct||dogFatal>=0||
    d.lift.top||d.lift.action!=Lift::Free||d.path.align)return false;
 auto&e=combatant(d.index);
 if(abs(e.y-j.y)>320)return false;
 int owner=dogOtherAttack(d);
 bool yield=owner>=0&&range<3000&&!s.open&&dogLanePeer(d,j,e.yaw)==owner;
 if(s.flank&&(dist(e.p,s.goal)<1100||frame-s.born>75||s.blocked>=12)){
  s.arrived=true;s.flank=false;
 }
 if(!s.flank&&!yield)return false;
 Pt goal=s.flank?s.goal:pointAt(j.p,direction(j.p,e.p),3200.f);
 d.aimPoint=goal;
 s.wish=goal;
 if(yield){s.yield=owner;s.action=2;}
 int turn=max(32,d.turn);
 int aim=dogOpenLine(e.room,e.p,e.y,goal,e.y)?angle(direction(e.p,goal)):dogChase(d,goal,e.y,true);
 int diff=delta(aim-angle(e.yaw)),step=clamp(diff,-turn,turn);
 if(!s.flank&&yield){
  d.speed=0;dogPose(d,0,d.tick%action::find({1,d.token,0}).count(),15);return true;
 }
 e.yaw=rad(angle(e.yaw)+step);
 d.speed=abs(diff)>600?0:min(240,d.speed+40);
 if(d.speed&&!dogMove(d,d.speed))++s.blocked;
 else if(d.speed)s.blocked=0;
 dogRunPose(d,step);return true;
}
