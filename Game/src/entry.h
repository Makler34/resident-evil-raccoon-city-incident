// R10D: the original cast is still alive after the explosion. Preserve
// the EDD phase at the transition, including when the scene was skipped.
int walkSpeed[8]{};
// Em16, Em10_dm00 and Em10_dm01. The hand collision is evaluated with
// the last complete skeleton. The actor enters its reaction one update
// later, while the key on the hit update still belongs to the old motion.
struct InjuryMotion {
 int remaining=0,stagger=0,poseTick=-1,finishMove=0;
};
array<InjuryMotion,enemyMax> injuries{};
static V motionDelta(action::Id id,int k){
 const auto&track=action::find(id);
 return track.at(k).travel-(k?track.at(k-1).travel:V{});
}
void injuryTravel(Enemy&e,V offset,int radius=500){
 if(!offset.x&&!offset.z)return;
 Pt next{e.p.x+offset.x,e.p.z+offset.z};
 auto p=locomotion::collision3(e.p,next,e.room,e.y,{},radius,0x4000).p;
 p=avoidBarrel(w,e.p,p,e.y,radius);
 if(dist(e.p,p)>940||dist(h().p,p)<510+radius&&dist(h().p,p)<dist(h().p,e.p))return;
 for(int j=0;j<w.enemyCount;j++){
  const auto&o=w.enemies[j];
  if(o.room!=e.room||!o.alive()||o.state==9||&o==&e)continue;
  if(dist(o.p,p)<radius+500&&dist(o.p,p)<dist(o.p,e.p))return;
 }
 float y=locomotion::ground(0,e.room,p,e.y);
 if(abs(y-e.y)<=650){e.p=p;e.y=y;}
}
void injuryTurn(Enemy&e){
 int yaw=locomotion::angle(e.yaw);
 int d=locomotion::delta(locomotion::angle(direction(e.p,h().p))-yaw);
 e.yaw=locomotion::rad(yaw+clamp(d,-16,16));
}
void staggerKey(int i,int move,int k){
 auto&e=w.enemies[i];auto&sp=cast.at(i);
 action::Id id{2,e.type,move};
 if(!k){
  // The initial shove precedes Goto00. Spd_get then supplies a
  // second, independent displacement in the new frame of reference.
  if(move==5)injuryTravel(e,locomotion::mulQ(locomotion::bodyYaw(0,e.yaw),{-225,0,0}));
  injuryTurn(e);
 }
 auto v=motionDelta(id,k);
 injuryTravel(e,locomotion::mulQ(locomotion::bodyYaw(0,e.yaw),v));
 sp.state=e.state;
 sp.set(assets.models.at(sp.token),id,k,3,e.p,e.yaw,e.room);
 injuries[i].poseTick=frame;
}
// Em10_dm01, case 2. Dm_r0 stays armed throughout the last stagger key.
// A completed stagger recharges an exhausted counter exactly once. The
// high byte stores Dm_cnt+1. Keep the variant and other low bits intact.
static constexpr int rearmedPhase(int phase,int roll){
 int encoded=phase>>8;
 if(encoded<=1)encoded=1+15+(roll&16);
 return (phase&(255^32))|(encoded<<8);
}
bool releaseInjury(int i){
 auto&e=w.enemies[i];
 if(!e.zombie()||!e.alive()||e.delay)return false;
 bool stagger=e.state==2&&(e.phase&32);
 if(stagger){
  e.phase=rearmedPhase(e.phase,(e.phase>>8)<=1?int(w.random()&16):0);
 }else if(!prone(e)&&!thrown(e))return false;
 // Em10_mv06 case 8, not the staged mv07 at the R10D fence. This
 // transition still displays the last pose. The next update can walk.
 if(frontWalker(e)){
  walkSpeed[e.slot]=0;
  if(!stagger)entryState[e.slot]={};
 }
 e.state=1;e.age=0;
 injuries[i]={};injuries[i].poseTick=frame;
 return true;
}
bool injuryStep(int i){
 auto&e=w.enemies[i];auto&r=injuries[i];
 if((e.state==1&&r.poseTick==frame)||releaseInjury(i))return true;
 if(!frontWalker(e)||(!r.remaining&&!r.stagger))return false;
 if(!e.alive()||!cast.contains(i)){r={};return false;}
 auto&sp=cast.at(i);
 if(r.stagger){
  if(e.state!=2||!e.delay){r={};return false;}
  if(e.age<2)return false;
  staggerKey(i,r.stagger,e.age-2);
  if(!--e.delay)r.stagger=0;
  return true;
 }
 if(e.state!=1){r={};return false;}
 if(shotCount&&lastShot.index==i&&!fireAge)return false;
 // Em16 dm00 starts Walk_no at 0 when hit on the last key of a rise.
 // Otherwise the walking bank continues from its current key.
 bool restart=r.remaining==21&&sp.id.family==2;
 if(!restart&&(sp.id.family!=1||sp.id.move>=8)){r={};return false;}
 auto id=restart?action::Id{1,e.type,1}:sp.id;
 // At entry Spd_get has already consumed the current key. Re-reading
 // it gives zero velocity. During 4 + 17 updates use the native EMR
 // displacement without the walk boost or its inertia.
 bool first=r.remaining==21;
 if(first)injuryTurn(e);
 injuryTurn(e);
 int key=restart?0:(sp.frame+1)%sp.count();
 V speed=first&&!restart?V{}:motionDelta(id,key);
 if(entryWalker(e))walkSpeed[e.slot]=int(speed.x);
 injuryTravel(e,locomotion::mulQ(locomotion::bodyYaw(0,e.yaw),speed));
 sp.set(assets.models.at(sp.token),id,key,31,e.p,e.yaw,e.room);
 r.poseTick=frame;--r.remaining;
 return true;
}
// Em10_foot_set(pEm,0,1). The contact point is 500 units along the
// local Y of part 10, not the actor origin and not the shin joint.
static V plantedPoint(const Enemy&e,const Model&m,const Pose&pose){
 Mat r[24];V p[24];
 locomotion::skeleton(m,pose,{},e.yaw,r,p);
 return p[10]+locomotion::mulQ(r[10],{0,500,0});
}

bool frontWalker(const Enemy&e)const{return entryWalker(e)&&e.slot<2;}
struct EntryState{
 bool closeWalk=false;
 int rate=8;
};
EntryState entryState[2]{};
static bool entryWalker(const Enemy&e){
 return e.room==0x10d&&e.type==30&&e.slot>=0&&e.slot<8&&e.slot!=2&&e.slot!=3;
}
void releaseWalker(int i,int tick){
 auto&e=w.enemies[i];
 if(!entryWalker(e))return;
 const auto&c=dataSet.cues.at({0,tick}).at(e.slot);
 auto&sp=cast[i];sp.token=enemyModel(e);
 sp.set(assets.models.at(sp.token),c.id,c.frame,0,e.p,e.yaw,e.room);
 sp.period=32;sp.blend=c.hokan;
 if(frontWalker(e))entryState[e.slot]={};
 if(c.id.family==2&&c.id.move==10){
  // The two actors behind the barrier finish rising. Em10_mv07
  // holds the last key for one more update before handing off to mv01.
  e.state=8;e.delay=sp.count()-1-c.frame;
 }else e.state=1;
 sp.state=e.state;
}
// R10D em16.c and Em10_mv01. Locomotion follows the per-step EMR
// displacement, not a constant sliding speed under an animated model.
void walkEntry(Enemy&e,Performer&sp,const Model&m){
 if(e.state==8){
  if(!sp.pose.ready)sp.set(m,{2,e.type,10},max(0,79-e.delay),0,e.p,e.yaw,e.room);
  else sp.set(m,sp.id,sp.frame+1,0,e.p,e.yaw,e.room);
  return;
 }
 int slot=e.slot;
 int turn=locomotion::delta(locomotion::angle(direction(e.p,h().p))-locomotion::angle(e.yaw));
 float range=dist(e.p,h().p);
 bool approaching=slot<2&&range<4000&&abs(turn)<0x400&&grabber<0;
 int walk=slot<2?1:slot==4?2:slot==5?1:0;
 auto& follow=entryState[min(slot,1)];
 bool request=approaching;
 // Em10_mv01 changes the routine after applying the current stride.
 // Em10_mv02 chooses a starting key and a turning rate on the next step.
 if(slot<2)approaching=follow.closeWalk&&request;
 action::Id id{1,e.type,approaching?3+slot:walk};
 auto&track=action::find(id);
 bool start=sp.id!=id;
 int key=start?(slot==6?9:slot==7?0:slot==0?2:10):(sp.frame+1)%track.count();
 if(slot<2&&start&&approaching){
  key=int(w.random()&31);
  follow.rate=int(w.random()&15)+8;
 }
 sp.state=e.state;
 if(e.age>0){
  int step=range<3000?24:8;
  if(slot<2&&approaching)step=follow.rate;

  e.yaw=locomotion::rad(locomotion::angle(e.yaw)+clamp(turn,-step,step));
  // Slots 4/5 are stationed at SCD +408/+432 behind the fence.
  if(slot!=4&&slot!=5&&!e.delay){
   V d=track.at(key).travel-(key?track.at(key-1).travel:V{});
   int speed=start?0:int(d.x);
   speed+=speed*3/10+3;
   if(start&&approaching)walkSpeed[slot]=0;
   int hokan=start?30:max(0,sp.blend-1);
   speed-=((speed-walkSpeed[slot])*hokan)>>5;
   walkSpeed[slot]=speed;
   V delta=locomotion::mulQ(locomotion::bodyYaw(0,e.yaw),{float(speed),0,start?0.f:d.z});
   Pt next{e.p.x+delta.x,e.p.z+delta.z};
   // Enemy and player use different SCA bits. The wall in front of
   // the rear actors (R10D SCA +192) stops a radius-500 body at 21812.
   Pt p=locomotion::collision3(e.p,next,e.room,e.y,{},500,0x4000).p;
   bool blocked=dist(e.p,p)>940;
   // Other actors can walk during the pair, but Jill's occupied disc
   // remains solid. A neighbour already touching it can move away.
   if(grabber>=0&&dist(h().p,p)<1010&&dist(h().p,p)<dist(h().p,e.p))blocked=true;
   for(int j=0;j<w.enemyCount;j++){
    auto&o=w.enemies[j];
    if(o.room!=e.room||!o.alive()||o.state==9||&o==&e)continue;
    if(dist(o.p,p)<1000&&dist(o.p,p)<dist(o.p,e.p))blocked=true;
   }
   if(!blocked&&abs(locomotion::ground(0,e.room,p,e.y)-e.y)<=650)e.p=p;
  }
 }
 if(slot<2)follow.closeWalk=request&&e.age>0;
 sp.set(m,id,key,31,e.p,e.yaw,e.room);
}