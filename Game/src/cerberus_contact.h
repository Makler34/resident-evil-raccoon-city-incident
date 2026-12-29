// AN-CERBERUS 14. Separate contact of the torso from EM20's jaw
// test. Both models have now reached their visible poses for this tick.
// Use their current and previous supports; a hand or the barrel of
// the weapon cannot change damage, protection or the jump's timing.
struct DogVolume {
 static constexpr int directions=17;
 struct Range {float lo=FLT_MAX,hi=-FLT_MAX;};
 Range extent[directions]{};
 static V normal(int k){
  constexpr float a=.92387953f,b=.38268343f,c=.70710678f;
  static constexpr V axes[]={{1,0,0},{a,0,b},{c,0,c},{b,0,a},{0,0,1},{-b,0,a},{-c,0,c},{-a,0,b},
    {1,1,0},{c,1,c},{0,1,1},{-c,1,c},{-1,1,0},{-c,1,-c},{0,1,-1},{c,1,-c},{0,1,0}};
  return axes[k];
 }
 void add(V p){
  for(int k=0;k<directions;k++){
   auto axis=normal(k);float v=p.x*axis.x+p.y*axis.y+p.z*axis.z;
   auto&r=extent[k];r.lo=min(r.lo,v);r.hi=max(r.hi,v);
  }
 }
 void shift(Pt p,float dy=0){
  for(int k=0;k<directions;k++){
   auto a=normal(k);float v=a.x*p.x+a.y*dy+a.z*p.z;
   extent[k].lo+=v;extent[k].hi+=v;
  }
 }
 void skin(const Model&m,int bone,const Mat*rot,const V*pos){
  for(auto&v:m.bones[bone].vert){
   auto tr=[&](int i){return pos[i]+rot[i]*(v.p+(v.skin?m.bones[i].bias:V{}));};
   add(v.w?tr(v.a)*(1-v.w)+tr(v.b)*v.w:tr(v.a));
  }
 }
};
struct DogSweep {
 int tick=-1,room=0,token=0;
 Pt step{};
 bool deflected=false;
 DogVolume body;
};
struct PlayerSweep {
 int tick=-1,room=0,id=0,count=0;
 DogVolume parts[MaxParts];
};
map<int,DogSweep> dogSweeps;
PlayerSweep playerSweep;
// Conservative advancement on projected intervals. A crossing must
// have a common time on all axes, including vertical and diagonal
// projections. A clear passage above a crouched body stays clear.
static bool dogOverlap(const DogVolume&a,const DogVolume&b,const DogVolume&ua,const DogVolume&ub,
                       Pt delta={}){
 float start=0,end=1;
 auto meet=[&](float x,float y){
  if(x>=0&&y>=0)return false;
  if(x>=0)start=max(start,x/(x-y));
  if(y>=0)end=min(end,x/(x-y));
  return start<end;
 };
 for(int k=DogVolume::directions-1;k>=0;--k){
  auto&u=a.extent[k];auto&v=b.extent[k];auto&r=ua.extent[k];auto&s=ub.extent[k];
  auto n=DogVolume::normal(k);float d=n.x*delta.x+n.z*delta.z;
  if(!meet(u.lo-r.hi,v.lo+d-s.hi)||!meet(r.lo-u.hi,s.lo-v.hi-d))return false;
 }
 return true;
}
void dogBodyContacts(){
 PlayerSweep next;
 auto&j=h();
 for(auto&[index,d]:dogs){
  if(d.stamp!=frame||!d.stepsThisTick||d.noBite||d.hit||d.pending>=0||d.target||
     (d.mode!=Canine::Leap&&d.mode!=Canine::Land)||!cast.contains(index))continue;
  auto&e=combatant(index);auto&sp=cast.at(index);
  if(e.room!=j.room||(sp.id.move!=20&&sp.id.move!=21)||dist(e.p,j.p)>2800)continue;
  if(next.tick<0){
   auto&hum=assets.dogActor(dogHero);auto pose=dogHero?dogActorPose(dogHero):playerPose.pose;
   Mat rot[MaxParts];V pos[MaxParts];
   locomotion::skeleton(hum,pose,{j.p.x,height(),j.p.z},j.yaw,rot,pos);
   next.tick=frame;next.room=j.room;next.id=dogHero;
   for(int b=0;b<int(hum.bones.size());++b){
    if(b==4||!(pose.show&(1u<<b))||hum.bones[b].vert.size()<4)continue;
    next.parts[next.count++].skin(hum,b,rot,pos);
   }
  }
  Mat rot[MaxParts];V pos[MaxParts];
  auto&model=assets.models.at(sp.token);
  locomotion::skeleton(model,sp.pose,{e.p.x,e.y-d.air,e.p.z},e.yaw,rot,pos);
  DogVolume current;
  current.skin(model,0,rot,pos);current.skin(model,1,rot,pos);
  auto&last=dogSweeps[index];
  bool ready=last.tick==frame-1&&last.token==sp.token&&last.room==e.room&&
   playerSweep.tick==frame-1&&playerSweep.id==next.id&&playerSweep.room==e.room&&playerSweep.count==next.count;
  auto from=ready?last.body:current;
  auto&player=ready?playerSweep:next;
  // The takeoff and the unmodified attack test are separate. Cache
  // the last supported pose as the beginning of the first air step.
  if(dist(e.p,j.p)<2250){
   Pt partial{};float overlap=FLT_MAX;
   dogSeparate(d,from,current,player,next,&partial,&overlap);
   // Against a wall the shoulders need to deflect around the point
   // of contact during recovery or when forward travel is blocked.
   auto yaw=e.yaw;
   float chosen=yaw;
   if(d.contact.blocked==1&&(d.mode==Canine::Land||d.contact.protectedNow||!d.airborne||dist(e.p,d.pack.previous)<65)){
    for(int turn:{64,-64,128,-128,160,-160,192,-192,224,-224}){
     if(!d.airborne&&abs(turn)>160)break;
     float f=wrap(yaw+locomotion::rad(turn));
     e.yaw=f;DogVolume alt;
     locomotion::skeleton(model,sp.pose,{e.p.x,e.y-d.air,e.p.z},e.yaw,rot,pos);
     alt.skin(model,0,rot,pos);alt.skin(model,1,rot,pos);
     Pt move{};float cost=FLT_MAX;
     dogSeparate(d,from,alt,player,next,&move,&cost,true);
     if(d.contact.blocked==2){chosen=f;current=alt;break;}
     cost+=abs(turn)*.12f;
     if(cost<overlap){chosen=f;current=alt;partial=move;overlap=cost;}
    }
    e.yaw=chosen;
   }
   if(d.contact.blocked==1&&overlap<FLT_MAX&&(dist({},partial)>1||chosen!=yaw))
    dogBodyShift(d,current,partial);
   if(chosen!=yaw){
    locomotion::skeleton(model,sp.pose,{e.p.x,e.y-d.air,e.p.z},e.yaw,rot,pos);
    d.neckRoot=pos[2];d.neckPos=pos[3];d.jaw=pos[4];d.gap=dist({d.jaw.x,d.jaw.z},h().p);
   }
  }
  last.deflected=d.airborne&&d.contact.blocked==2;
  last.step={e.p.x-d.pack.previous.x,e.p.z-d.pack.previous.z};
  last.tick=frame;last.room=e.room;last.token=sp.token;last.body=current;
 }
 if(next.tick>=0)playerSweep=next;
}
void dogSeparate(Dog&d,const DogVolume&from,DogVolume&shape,const PlayerSweep&prior,const PlayerSweep&hero,Pt*partial=nullptr,float*overlap=nullptr,bool turning=false){
 auto&e=combatant(d.index);auto&j=h();auto&c=d.contact;
 int obstacles[MaxParts],count=0;
 for(int k=0;k<hero.count;k++){
  if(dogOverlap(from,shape,prior.parts[k],hero.parts[k]))obstacles[count++]=k;
 }
 if(!count&&!turning)return;
 c.blocked=1;
 auto pressure=[&](Pt p,int radius){
  auto hit=e.room==Hall?locomotion::collision2(p,p,e.room,radius):
   locomotion::collision3(p,p,e.room,e.y-d.air,{},radius,d.barred?0xc000:0x4000);
  return hit.flags&0x100?FLT_MAX:dist(p,hit.p);
 };
 float nose=max(3.f,pressure(dogFront(d.pack.previous,d.pack.previousYaw),600)),rear=max(3.f,pressure(d.pack.previous,260));
 float best=FLT_MAX;Pt result{};
 auto test=[&](Pt shift,float cost){
  if(cost>=best)return;
  // Preserve the ballistic speed budget. A glancing impact can
  // consume the forward part of the stride and leave the tangent;
  // it must not add another full stride on the transverse axis.
  Pt start=d.pack.previous;Pt step{e.p.x+shift.x-start.x,e.p.z+shift.z-start.z};
  float limit=d.airborne?288.f:250.f;
  if(dist({},step)>limit){
   float len=dist({},shift);
   if(len<1)return;
   Pt normal{shift.x/len,shift.z/len};
   float along=step.x*normal.x+step.z*normal.z;
   if(abs(along)>limit)return;
   float left=sqrtf(max(0.f,limit*limit-along*along));
   float tangent=clamp(step.z*normal.x-step.x*normal.z,-left,left);
   shift.x=roundf(start.x+along*normal.x-tangent*normal.z-e.p.x);
   shift.z=roundf(start.z+along*normal.z+tangent*normal.x-e.p.z);
  }
  Pt root{e.p.x+shift.x,e.p.z+shift.z};
  auto toe=dogFront(root,e.yaw);
  if(dist(root,d.pack.previous)>345||dist(root,e.p)>650)return;
  float floor=locomotion::ground(0,e.room,root,e.y);
  if(abs(floor-e.y)>((d.airborne||dogSlopeAt(e.room,root,e.y))?570:130)||e.y-d.air>floor+4||d.lift.top&&!dogLiftFoot(d,root,e.yaw)||
     pressure(root,260)>rear||pressure(toe,600)>nose||dist(avoidBarrel(w,e.p,root,e.y,600),root)>3||
     !practiceFree(root,floor,600,d.index,&d.pack.previous)||dogCrowds(d,root,e.yaw,floor)>=0)return;
  auto end=shape;end.shift(shift,d.airborne?0:floor-e.y);
  float residual=0;
  for(int k=0;k<hero.count;k++){
   if(dogOverlap(end,end,hero.parts[k],hero.parts[k])){
    if(!overlap)return;
    // A squeeze may leave no full separation on one support step.
    // Preserve the most clearance available now rather than going
    // through the hero and trying again on the opposite side.
    float depth=FLT_MAX;
    for(int a=0;a<DogVolume::directions;a++){
     auto p=end.extent[a],q=hero.parts[k].extent[a];
     depth=min(depth,min(p.hi-q.lo,q.hi-p.lo)*(a>7&&a!=16?.7071f:1.f));
    }
    residual+=max(depth,1.f);continue;
   }
   if(dogOverlap(from,end,prior.parts[k],hero.parts[k])&&
      !dogOverlap(from,from,prior.parts[k],prior.parts[k]))cost+=120;
  }
  if(residual>0){
   residual+=cost*.01f;
   if(residual<*overlap){*overlap=residual;*partial=shift;}
   return;
  }
  if(cost<best){best=cost;result=shift;}
 };
 if(turning)test({},0);
 for(int k=0;k<16;k++)for(int sign:{1,-1}){
  auto n=DogVolume::normal(k);
  float need=-FLT_MAX,before=-FLT_MAX;
  for(int i=0;i<count;i++){
   int a=obstacles[i];
   auto now=shape.extent[k],initial=from.extent[k],v=hero.parts[a].extent[k],u=prior.parts[a].extent[k];
   need=max(need,sign>0?v.hi-now.lo:now.hi-v.lo);
   before=max(before,sign>0?u.hi-initial.lo:initial.hi-u.lo);
  }
  if(need<=-1||need>650)continue;
  float full=need+3;
  test({roundf(full*sign*n.x),roundf(full*sign*n.z)},full+max(0.f,before)*.3f);
  for(int i=0;i<hero.count;i++){
   auto now=shape.extent[k],part=hero.parts[i].extent[k];
   full=max(full,3+(sign>0?part.hi-now.lo:now.hi-part.lo));
  }
  test({roundf(full*sign*n.x),roundf(full*sign*n.z)},full+max(0.f,before)*.3f);
 }
 // An oblique wall or a second actor can close the separating normal.
 // Consume only the unobstructed part of the stride and test both
 // tangents from the last accepted body position.
 if(best==FLT_MAX){
  Pt retain{d.pack.previous.x-e.p.x,d.pack.previous.z-e.p.z};
  auto probe=[&](Pt shift){test(shift,dist({},shift));};
  probe(retain);
  for(float r:{96.f,192.f,248.f,286.f})for(int k=0;k<8;++k)for(int side:{1,-1}){
   auto n=DogVolume::normal(k);
   probe({roundf(retain.x+side*n.x*r),roundf(retain.z+side*n.z*r)});
  }
 }
 if(best==FLT_MAX&&overlap&&*overlap<FLT_MAX){
  for(float r:{54.f,24.f}){
   auto around=*partial;
   for(int k=0;k<8;++k){auto n=DogVolume::normal(k);for(int side:{1,-1}){
    Pt offset{roundf(around.x+side*n.x*r),roundf(around.z+side*n.z*r)};
    test(offset,dist({},offset));
   }}
  }
 }
 if(best==FLT_MAX)return;
 dogBodyShift(d,shape,result);
}
void dogBodyShift(Dog&d,DogVolume&shape,Pt result){
 auto&e=combatant(d.index);auto&j=h();auto&c=d.contact;
 c.blocked=2;c.adjust=result;
 auto root=Pt{e.p.x+result.x,e.p.z+result.z};
 float floor=locomotion::ground(0,e.room,root,e.y);
 float dy=d.airborne?0:floor-e.y;
 shape.shift(result,dy);
 if(d.airborne)d.air+=int(floor-e.y);
 e.p=root;e.y=floor;
 if(d.index>=enemyMax)practice.actors.at(d.index).altitude=float(d.air);
 d.body=dogFront(root,e.yaw);d.haveBody=true;
 d.pack.push.x+=result.x;d.pack.push.z+=result.z;
 d.pack.shift={root.x-d.pack.previous.x,root.z-d.pack.previous.z};
 d.pack.pace=min(240,int(dist(root,d.pack.previous)));
 // Once the torso deflects off a protected or missed target, the
 // rejected normal velocity no longer feeds the next air stride.
 if(d.airborne&&!d.deflect&&(d.mode==Canine::Land||d.contact.protectedNow)){
  Pt v=pointAt({},e.yaw,float(d.speed));
  float length=dist(root,j.p);
  float dot=v.x*d.pack.shift.x+v.z*d.pack.shift.z;
  auto&last=dogSweeps.at(d.index);
  float prior=v.x*last.step.x+v.z*last.step.z;
  // A single bounce while travelling at full speed is distinct from
  // an ejection after the forward stride has already been absorbed.
  if(length>0&&last.tick==frame-1&&(d.contact.protectedNow||last.deflected||abs(prior)<.5f*d.speed*d.speed)&&dot<-.5f*d.speed*d.speed){
   Pt normal{(root.x-j.p.x)/length,(root.z-j.p.z)/length};
   float into=min(0.f,v.x*normal.x+v.z*normal.z);
   Pt tangent{v.x-1.15f*into*normal.x,v.z-1.15f*into*normal.z};
   d.deflect=int(roundf(dist({},tangent)));
   d.deflectHeading=locomotion::angle(direction({},tangent));
  }
 }
 auto move=[&](V&p){p.x+=result.x;p.y+=dy;p.z+=result.z;};
 move(d.jaw);move(d.neckPos);move(d.neckRoot);
 d.gap=dist({d.jaw.x,d.jaw.z},j.p);
}
