// AN-CERBERUS 5. Search only for active pursuers. A clear, progressing
// pursuit continues to use the donor's gates, gait and attack decision.
// All spatial tests read the current room, never the camera or spawn id.
U dogLayout(int room)const{
 U hash=2166136261u;
 for(auto&b:assets.rooms.at(room).shapes)hash=(hash^b.id^b.type*33u)*16777619u;
 return hash;
}
// A failed local manoeuvre stays failed while the same obstruction is
// present. Observe just the nearby bodies, not idle animation or camera.
U dogCrowd(Dog&d){
 U value=0;
 auto sample=[&](int i,const Enemy&a){
  if(i==d.index||!a.alive()||a.state==9||a.room!=h().room||dist(a.p,d.path.jam)>3300)return;
  value^=(U(i+1)*16777619u)^(U(int(a.p.x/240))<<16)^U(int(a.p.z/240)&65535);
 };
 for(int i=0;i<w.enemyCount;i++)sample(i,w.enemies[i]);
 for(auto&[index,a]:practice.actors)if(!a.hidden&&!a.riding)sample(index,a.body);
 return value;
}
bool dogLane(Dog&d,Pt a,Pt b,float y,float&dest,bool actors=true){
 auto&e=combatant(d.index);
 float len=dist(a,b);
 int slices=max(1,int(ceilf(len/166)));
 Pt prev=a;
 for(int k=1;k<=slices;k++){
  Pt q{roundf(a.x+(b.x-a.x)*k/slices),roundf(a.z+(b.z-a.z)*k/slices)};
  if(abs(q.x)>=32760||abs(q.z)>=32760)return false;
  float floor=locomotion::ground(0,e.room,q,y);
  // A low drop already supported by dogMove is walkable downhill.
  // Never treat a vertical ascent of the same size as a ramp.
  if(y-floor>320||floor-y>650)return false;
  auto hit=e.room==Hall?locomotion::collision2(prev,q,e.room,600):
       locomotion::collision3(prev,q,e.room,y,{},600,d.barred?0xc000:0x4000);
  if((hit.flags&0x100)||dist(hit.p,q)>3||dist(avoidBarrel(w,prev,q,y,600),q)>3)return false;
  if(actors&&!practiceFree(q,floor,600,d.index,&prev))return false;
  prev=q;y=floor;
 }
 dest=y;
 return true;
}
// RE2 type bit 12 is part of the slab height, not RE3's coordinate
// rotation. Use collision2 for its line of travel as well as its body.
bool dogOpenLine(int room,Pt a,float ay,Pt b,float by){
 if(room!=Hall)return clearShot<true>(room,a,ay-950,b,by-950);
 float len=dist(a,b);int count=max(1,int(ceilf(len/145)));
 Pt prev=a;
 for(int k=1;k<=count;k++){
  Pt q{roundf(a.x+(b.x-a.x)*k/count),roundf(a.z+(b.z-a.z)*k/count)};
  auto hit=locomotion::collision2(prev,q,room,40);
  if(dist(hit.p,q)>4)return false;
  float gy=locomotion::hallGround(q);
  if(abs(gy-(ay+(by-ay)*k/count))>450)return false;
  prev=q;
 }
 return true;
}
bool dogNearGoal(Dog&d,Pt p,float floor,const Person&j,float reach=2650){
 if(abs(floor-j.y)>240||dist(p,j.p)>reach)return false;
 auto&e=combatant(d.index);
 // A short final approach still has to fit through the gap. A hero
 // can stand closer to the wall than the 600-unit dog cylinder.
 float endY=floor;
 float ahead=dist(p,j.p)-900-(reach-2650);
 if(ahead>0&&!dogLane(d,p,pointAt(p,direction(p,j.p),ahead),floor,endY,false))return false;
 return dogOpenLine(e.room,p,floor,j.p,j.y);
}
// A jump may cross a low support once the lower face of the body has
// risen above it. Keep the 600-radius cylinder, solid edges and ceilings.
bool dogAirSpace(Dog&d,Pt p,float y,float yaw){
 auto&e=combatant(d.index);
 auto center=pointAt(p,yaw,500.f);
 if(max(abs(center.x),abs(center.z))>=32700)return false;
 for(auto&b:assets.rooms.at(e.room).shapes){
  int kind=b.id&15;
  if(e.room==Hall){
   if(!(b.id&0x8000)||(b.id&0x100)||kind==11||kind==12)continue;
  }else if(!(b.id&0x4000)||kind==11)continue;
  Pt q=e.room==Hall?center:locomotion::local(b,center);
  if(!locomotion::inside(b,int(q.x),int(q.z),600))continue;
  float top=float(b.top);
  if(e.room!=Hall&&(kind==9||kind==10)){
   if(dogSlopeWall(b,locomotion::local(b,p),q))return false;
   continue;
  }
  if(top>=y||-1800*b.lo<=y-1000)continue;
  float closestX=clamp(q.x,float(b.x),float(b.r));
  float closestZ=clamp(q.z,float(b.z),float(b.b));
  if(dist(q,{closestX,closestZ})<600)return false;
 }
 if(!practiceFree(center,y,600,d.index))return false;
 if(abs(y-height())<1100&&dist(center,h().p)<1050)return false;
 if(dogBuddy.active&&abs(y-dogBuddy.y)<1100&&dist(center,dogBuddy.p)<1050)return false;
 return true;
}
Pt dogAhead(Pt p,int yaw,int speed)const{
 auto step=locomotion::mulQ(locomotion::bodyYaw(0,locomotion::rad(yaw)),{float(speed),0,0});
 return {p.x+step.x,p.z+step.z};
}
bool dogRunway(Dog&d,Pt p,Pt q,float floor,int yaw){
 auto&e=combatant(d.index);
 float dy=locomotion::ground(0,e.room,q,floor)-floor;
 if(abs(dy)>60||!practiceFree(q,floor,600,d.index,&p))return false;
 auto body=dogAhead(p,yaw,500),next=dogAhead(q,yaw,500);
 float support=0;
 return dogLane(d,body,next,floor,support)&&abs(support-floor)<=60;
}
bool dogArc(Dog&d,Pt p,float floor,int yaw,const Person&j,Pt&landing,int&landStep){
 auto&e=combatant(d.index);
 float angle=locomotion::rad(yaw);
 if(floor-j.y<=240||floor-j.y>1120)return false;
 for(int k=1;k<=8;k++){
  auto q=dogAhead(p,yaw,65);
  if(!dogRunway(d,p,q,floor,yaw))return false;
  p=q;
 }
 // From vy=-280, ay=40. A sample is taken after each speed add.
 // Use the same rounded XZ displacement and support query as dogTransit.
 float previous=floor;
 for(int n=1;n<=15;++n){
  Pt q=dogAhead(p,yaw,280);
  float y=floor-280*n+20*n*(n-1);
  float support=locomotion::ground(0,e.room,q,floor);
  bool landingNow=n>8&&previous<=support&&y>=support;
  if(!landingNow&&y>support)return false;
  if(landingNow)y=support;
  for(int m=1;m<=3;++m){
   Pt r{p.x+(q.x-p.x)*m/3,p.z+(q.z-p.z)*m/3};
   float foot=previous+(y-previous)*m/3;
   if(!dogAirSpace(d,r,foot,angle))return false;
  }
  if(landingNow){
   if(abs(support-j.y)>150||dist(q,j.p)>3100||!dogNearGoal(d,q,support,j))return false;
   auto center=pointAt(q,angle,500.f);
   for(int a=0;a<4096;a+=512){
    auto test=pointAt(center,locomotion::rad(a),599.f);
    if(abs(locomotion::ground(0,e.room,test,support)-support)>160)return false;
   }
   landing=q;landStep=n;return true;
  }
  p=q;previous=y;
 }
 return false;
}
void dogTransit(Dog&d){
 auto&e=combatant(d.index);auto&n=d.path;
 int k=n.elapsed++;
 bool closing=k>=8&&d.airborne;
 if(k<8){
  auto q=dogAhead(e.p,n.launchYaw,65);
  if(!dogRunway(d,e.p,q,e.y,n.launchYaw)){
   n.phase=DogPath::Direct;n.leapDone=true;n.probe=0;
   d.noBite=false;e.state=1;d.enter(Canine::Run);d.speed=0;return;
  }
  e.p=q;d.speed=65;d.body=dogAhead(e.p,n.launchYaw,500);d.haveBody=true;
  d.noBite=true;d.hit=d.blood=0;e.state=4;
  d.tick=k+1;dogPose(d,20,k,7);
  if(k==7){
   d.vy=-280;d.airborne=true;n.takeoff=e.p;n.baseY=e.y;d.speed=280;
   dogCue(d.index,d.re3,3);
  }
  return;
 }
 if(closing){
  int step=++n.steps;
  auto q=dogAhead(e.p,n.launchYaw,d.speed);
  float y=e.y-d.air+d.vy;
  float ground=locomotion::ground(0,e.room,q,n.baseY);
  if(!dogAirSpace(d,q,min(y,ground),e.yaw)){q=e.p;d.speed=0;ground=e.y;}
  d.vy+=40;
  n.peak=max(n.peak,n.baseY-y);
  if(d.vy>0&&y>=ground){
   d.air=d.vy=0;d.airborne=false;n.landing=q;n.landingY=ground;n.landingStep=step;
   dogCue(d.index,d.re3,d.re3?9:10);
  }else d.air=int(ground-y);
  e.p=q;e.y=ground;
  d.body=pointAt(e.p,e.yaw,500.f);d.haveBody=true;
 }
 if(d.vy<0){
  d.tick=k+1;dogPose(d,20,k,7);
 }else{
  if(d.mode!=Canine::Land)d.enter(Canine::Land);
  else if(!d.airborne||d.anim<7)++d.anim;
  ++d.tick;dogPose(d,21,d.anim,15);
  if(!d.airborne&&d.anim+1>=cast.at(d.index).count()){
   d.noBite=false;e.state=1;d.speed=0;d.enter(Canine::Run);
   n.phase=DogPath::Direct;n.leapDone=true;n.probe=0;
   n.align=true;n.points.clear();n.waypoint=0;n.target=d.target;
  }
 }
}
bool dogLaunchSite(Dog&d,Pt from,float y,const Person&j,int&yaw,Pt&to,int&landStep){
 if(y-j.y<320||y-j.y>1120||dist(from,j.p)>7800||dist(from,j.p)<1250)return false;
 int aim=locomotion::angle(direction(from,j.p));
 for(int side:{0,128,-128,256,-256,384,-384,512,-512}){
  int a=(aim+side)&4095;
  if(dist(dogAhead(from,a,4360),j.p)>3300)continue;
  if(dogArc(d,from,y,a,j,to,landStep)){yaw=a;return true;}
 }
 return false;
}
// NEW. Only fire aimed at an already withdrawing or quiet dog triggers
// escape. A hit on a different actor always wins over a prior aim lock.
// This hook never edits the gun result or interrupts a damage animation.
void dogThreat(bool drum){
 using N=DogPath;
 int actor=lastShot.index;
 if(actor<0){
  if(drum||objectTarget)return;
  // A gun can point at a dog even if the automatic lock selected a
  // distant actor while the weapon was being raised. Select once.
  float error=FLT_MAX;
  for(auto&[index,d]:dogs)if(d.danger.seen==frame){
   float score=d.danger.aimError;
   if(index==aimTarget)score=-1;
   if(score<error){actor=index;error=score;}
  }
 }
 auto p=dogs.find(actor);
 if(p==dogs.end())return;
 auto&d=p->second;auto&alarm=d.danger;
 auto&e=combatant(actor);
 auto state=d.path.phase;
 if(!e.alive()||e.room!=h().room||d.waitingSignal||d.entered)return;
 if(state!=N::Rest&&state!=N::Withdraw&&state!=N::Escape&&state!=N::Hidden&&!alarm.pending)return;
 if(lastShot.index<0&&(drum||objectTarget||alarm.seen!=frame))return;
 alarm.shooterFloor=height();alarm.hand=lastShot.hand;alarm.fired=frame;alarm.kind=lastShot.index<0?1:2;
 alarm.pending=true;alarm.retry=0;alarm.shelter=false;
}
// A screen edge is not cover. Test the same muzzle, block mask and
// segment as dogContact. Prefer a wall that hides both ends of the body.
bool dogObscured(const Dog&d,Pt p,float floor,float high=700){
 auto hand=d.danger.hand;
 return !firearmRay(h().room,{hand.x,hand.z},hand.y,p,floor-high,d.danger.shooterFloor,floor);
}
bool dogShielded(const Dog&d,Pt p,float y){
 if(!dogObscured(d,p,y)||!dogObscured(d,p,y,1200))return false;
 // Prefer a second obstruction near the destination over the lip of
 // the shooter's own platform, which only blocks a particular pitch.
 auto edge=pointAt(h().p,direction(h().p,p),1200.f);
 if(firearmRay(h().room,edge,height()-2350,p,y-900,height(),y))return false;
 for(int side=0;side<4;++side){
  auto q=pointAt(p,locomotion::rad(side*1024),600.f);
  if(!dogObscured(d,q,y,950)||!dogObscured(d,q,y,350))return false;
 }
 return true;
}
bool dogFireVisible(const Dog&d){
 if(!d.danger.kind)return false;
 auto&e=combatant(d.index);
 if(!cast.contains(d.index)||!cast.at(d.index).pose.ready)return !dogObscured(d,e.p,e.y-d.air);
 auto&sp=cast.at(d.index);
 Mat rot[MaxParts];V at[MaxParts];
 locomotion::skeleton(assets.models.at(sp.token),sp.pose,{e.p.x,e.y-d.air,e.p.z},e.yaw,rot,at);
 return !dogObscured(d,{at[1].x,at[1].z},e.y,e.y-at[1].y);
}
void dogFindPath(Dog&d,const Person&j,bool retreatOnly=false,bool escape=false){
 using N=DogPath;
 auto&e=combatant(d.index);auto&n=d.path;
 if(d.lift.action==Lift::Approach||d.lift.action==Lift::Threat||
    d.lift.action==Lift::Scout||d.lift.action==Lift::Wait||d.lift.action==Lift::Queue)d.lift.action=Lift::Free;
 if(retreatOnly){n.jammed=true;n.jam=e.p;n.crowd=dogCrowd(d);}
 bool sheltered=n.phase==N::Hidden||n.phase==N::Escape;
 bool resting=n.phase==N::Rest||sheltered;
 if(escape){d.danger.pending=false;d.danger.shelter=false;}
 n.points.clear();n.waypoint=0;n.stale=0;n.stall=0;n.nearest=FLT_MAX;
 n.goal=j.p;n.goalY=j.y;n.target=d.target;n.planAge=0;n.revision++;
 n.layout=dogLayout(e.room);n.obstacle=0;n.align=false;n.following=false;
 // Search over body centres. Each edge is tested with the live SCA
 // and floor data, including both ends of a stair. No portal is a warp.
 struct Node{Pt p;float y;int ix,iz,g,parent;bool visited=false;};
 vector<Node> nodes;
 nodes.reserve(2048);
 unordered_map<U,int> byPos;
 priority_queue<pair<int,int>> open;
 auto key=[](int x,int z){return U(x)<<16|U(z&65535);};
 auto push=[&](Pt p,float y,int x,int z,int g,int parent){
  int id=int(nodes.size());
  byPos[key(x,z)]=id;nodes.push_back({p,y,x,z,g,parent});
  open.push({-g-int(dist(p,j.p)),id});
 };
 Pt source=d.haveBody&&dist(d.body,e.p)<900?d.body:e.p;
 float sourceY=locomotion::ground(0,e.room,source,e.y);
 if(abs(sourceY-e.y)>650){source=e.p;sourceY=e.y;}
 // A turn or an impact can leave the forward probe pressed into a
 // corner. Start the graph on its own side of the contact plane, or
 // every outgoing edge can be rejected by the same initial overlap.
 // This corrects the search seed only. The actor has to walk out.
 if(dogs.size()>1&&!d.lift.top&&d.lift.action==Lift::Free&&
    d.mode!=Canine::Leap&&!d.airborne){
  Pt probe=source;
  for(int pass=0;pass<4;++pass){
   auto hit=e.room==Hall?locomotion::collision2(e.p,probe,e.room,600):
            locomotion::collision3(e.p,probe,e.room,e.y,{},600,d.barred?0xc000:0x4000);
   if(dist(hit.p,probe)<=3||dist(hit.p,source)>600||(hit.flags&0x100)||dist(hit.p,e.p)>720)break;
   float floor=locomotion::ground(0,e.room,hit.p,e.y);
   if(abs(floor-e.y)>650)break;
   if(dogLane(d,hit.p,hit.p,floor,floor,false)){source=hit.p;sourceY=floor;break;}
   probe=hit.p;
  }
 }
 push(source,sourceY,0,0,0,-1);
 int dest=-1,retreat=-1;float away=-FLT_MAX;
 int best=-1,grade=0;
 float safety=dist(e.p,h().p);
 constexpr int stride=160;
 float loX=min(source.x,j.p.x),hiX=max(source.x,j.p.x),loZ=min(source.z,j.p.z),hiZ=max(source.z,j.p.z);
 for(auto&s:assets.rooms.at(e.room).shapes){
  loX=min(loX,float(s.x));loZ=min(loZ,float(s.z));hiX=max(hiX,float(s.r));hiZ=max(hiZ,float(s.b));
 }
 constexpr int dx[]={1,0,-1,0,1,-1,-1,1},dz[]={0,1,0,-1,1,1,-1,-1};
 vector<int> launches;
 while(!open.empty()){
  int idx=open.top().second;open.pop();
  if(nodes[idx].visited)continue;
  nodes[idx].visited=true;
  auto cur=nodes[idx];
  float gap=dist(cur.p,j.p);
  if(escape){
   // Exhaust all reachable nodes before choosing exposed ground. Search
   // from this body with the other actors still occupying their space.
   float range=dist(cur.p,h().p);
   if(range>=dist(e.p,h().p)&&dist(cur.p,e.p)>800){
    int rank=dogShielded(d,cur.p,cur.y)?2:dogObscured(d,cur.p,cur.y)?1:0;
    float score=range-(rank?.2f*cur.g:0.f);
    if(rank>grade||(rank==grade&&score>safety)){
     best=idx;grade=rank;safety=score;
    }
   }
  // A recovering pursuit can come back as far as the normal 4000-unit
  // attack corridor even if another actor now occupies its final metres.
  }else if(!retreatOnly&&dogNearGoal(d,cur.p,cur.y,j,resting?3400.f:2650.f)){dest=idx;break;}
  if(!n.leapDone&&cur.y-j.y>=320&&cur.y-j.y<=1120&&gap>1250&&gap<7800)launches.push_back(idx);
  if(cur.g<=4800&&idx>0){
   float score=gap-dist(e.p,j.p)+min(2700.f,dist(cur.p,e.p))-.3f*cur.g;
   if(score>away&&dist(cur.p,e.p)>720){away=score;retreat=idx;}
  }
  if(retreatOnly&&cur.g>=4800)continue;
  for(int side=0;side<8;++side){
   int x=cur.ix+dx[side],z=cur.iz+dz[side],g=cur.g+(side>=4?226:160);
   auto found=byPos.find(key(x,z));
   if(found!=byPos.end()&&(nodes[found->second].visited||nodes[found->second].g<=g))continue;
   Pt q{source.x+x*stride,source.z+z*stride};
   if(q.x<loX||q.z<loZ||q.x>hiX||q.z>hiZ)continue;
   float floor=0;
   if(!dogLane(d,cur.p,q,cur.y,floor))continue;
   if(found!=byPos.end()){
    auto&prior=nodes[found->second];prior.g=g;prior.parent=idx;
    open.push({-g-int(dist(q,j.p)),found->second});
   }else push(q,floor,x,z,g,idx);
  }
 }
 n.phase=N::Detour;
 if(escape){
  n.obstacle=grade?4:5;
  if(best<0){n.phase=N::Hidden;n.quiet=0;return;}
  n.phase=N::Escape;dest=best;d.danger.shelter=grade>0;
 }else if(dest<0&&!n.leapDone&&!retreatOnly){
  for(int idx:launches){
   auto&site=nodes[idx];
   if(dogLaunchSite(d,site.p,site.y,j,n.launchYaw,n.landing,n.landingStep)){
    n.phase=N::Launch;dest=idx;break;
   }
  }
 }
 // A neighbour can occupy the last 160-unit search cell in front
 // of the player. Keep a second, reachable attack sector instead of
 // treating this as a disconnected floor. The final corridor still
 // needs line of sight and space for the dog before the takeoff.
 if(dest<0&&d.pack.group&&!retreatOnly&&!escape&&abs(e.y-j.y)<=650){
  float score=FLT_MAX;
  for(int i=0;i<int(nodes.size());++i){
   const auto&v=nodes[i];float gap=dist(v.p,j.p);
   if(!v.visited||gap>3450||abs(v.y-j.y)>240)continue;
   float cost=v.g+abs(gap-2150)*.55f;
   if(cost>=score||!dogNearGoal(d,v.p,v.y,j,3700.f))continue;
   score=cost;dest=i;
  }
 }
 // A moving body is a temporary obstruction, not an impassable room.
 // The graph above includes every live actor. Keep the closest reachable
 // approach to the far side if a static lane continues beyond the crowd.
 // Only the reachability test ignores actors; every actual step checks them.
 auto occupied=[&](){
  auto blocks=[&](int i,const Enemy&a){
   return i!=d.index&&a.room==e.room&&a.state!=9&&a.alive()&&abs(a.y-e.y)<1250;
  };
  for(int i=0;i<w.enemyCount;++i)if(blocks(i,w.enemies[i]))return true;
  for(auto&[i,a]:practice.actors)if(!a.hidden&&!a.riding&&a.parent<0&&blocks(i,a.body))return true;
  return false;
 };
 if(dest<0&&!retreatOnly&&!escape&&abs(e.y-j.y)<320&&!d.lift.top&&occupied()){
  float closest=FLT_MAX;
  for(int i=0;i<int(nodes.size());++i){
   const auto&v=nodes[i];float gap=dist(v.p,j.p);
   if(!v.visited||gap<1400||abs(v.y-j.y)>240)continue;
   float cost=gap+v.g*.16f;
   if(cost>=closest)continue;
   if(i==0&&gap>4000)continue;
   Pt tip=pointAt(v.p,direction(v.p,j.p),gap-1000);
   float floor=v.y;
   if(!dogLane(d,v.p,tip,v.y,floor,false)||abs(floor-j.y)>240||
      !dogOpenLine(e.room,tip,floor,j.p,j.y))continue;
   if(dogLane(d,v.p,tip,v.y,floor))continue;
   closest=cost;dest=i;
  }
  if(dest>=0){n.following=true;n.obstacle=6;n.jammed=false;}
 }
 if(dest<0&&!retreatOnly&&!escape){
  dest=dogLiftPlan(d,j,nodes);
  if(dest>=0)n.phase=N::Stage;
 }
 if(dest<0){
  n.obstacle=retreatOnly?3:e.y-j.y>1120?2:1;
  if(!resting&&retreat>=0){dest=retreat;n.phase=N::Withdraw;}
  else{n.phase=sheltered?N::Hidden:N::Rest;n.quiet=0;return;}
 }
 vector<Pt> back;
 for(int node=dest;node>=0;node=nodes[node].parent){
  auto&c=nodes[node];
  if(n.phase==N::Detour&&abs(c.y-e.y)>120)n.phase=N::Stair;
  back.push_back(c.p);
 }
 // Preserve corners even when the actor initially faces the opposite way.
 Pt current=source;float floor=sourceY;
 for(int at=int(back.size())-1;at>0;){
  int k=at-1;float next=0;
  while(k>0&&dogLane(d,current,back[k-1],floor,next))--k;
  current=back[k];floor=locomotion::ground(0,e.room,current,floor);
  n.points.push_back(current);at=k;
 }
 if(n.phase==N::Stage){
  // The graph travels at the OBA centre. On final alignment the root,
  // instead, must coincide with the motion's first point.
  if(!n.points.empty())n.points.pop_back();
  n.points.push_back(d.lift.start);
 }else if(n.points.empty())n.points.push_back(source);
}
// A slope and a stair both support a continuous foot path. A raised
// slab has a top face but does not permit the same lateral manoeuvre.
bool dogSlopeAt(int room,Pt p,float floor){
 using namespace locomotion;
 if(room==Hall)return hallIncline(p)!=nullptr;
 for(auto&b:assets.rooms.at(room).shapes){
  int kind=b.id&15;
  if(!(b.id&0x8000)||(kind!=9&&kind!=10))continue;
  auto q=local(b,p);
  if(inside(b,int(q.x),int(q.z),0)&&abs(riseAt(b,q)-floor)<=80)return true;
 }
 return false;
}
// The front cylinder stops 1050 units short of the target. On a slope
// the root is 500 farther back and its height cannot converge to the
// target height. Preserve that separation and the real mouth test.
bool dogStairContact(Dog&d,const Person&j,float range){
 auto&e=combatant(d.index);
 if(range>2200||abs(e.y-j.y)>1700)return false;
 if(!dogSlopeAt(e.room,e.p,e.y)&&!dogSlopeAt(e.room,j.p,j.y))return false;
 // Integer floor IDs can change halfway along a continuous flight.
 // Reject a ledge or a missing tread between the two positions.
 float y=e.y;
 for(int k=1;k<=12;k++){
  Pt p{e.p.x+(j.p.x-e.p.x)*k/12,e.p.z+(j.p.z-e.p.z)*k/12};
  float floor=locomotion::ground(0,e.room,p,y);
  if(abs(floor-y)>320)return false;
  y=floor;
 }
 return abs(y-j.y)<=80&&dogOpenLine(e.room,e.p,e.y,j.p,j.y);
}
bool dogPursuit(Dog&d,const Person&j,float range){
 using enum Canine;
 using N=DogPath;
 auto&e=combatant(d.index);auto&n=d.path;
 if(dogFatal>=0||d.waitingSignal||d.airborne||d.entered||(d.returnWalk&&d.mode==Wander))return false;
 if(!d.danger.pending&&d.mode!=Run&&d.mode!=Approach&&d.mode!=Wait&&d.mode!=Skid&&n.phase==N::Direct)return false;
 if(j.room!=e.room)return false;
 if(dogLiftPivot(d,j))return true;
 bool changed=n.target!=d.target||dist(j.p,n.goal)>550||abs(j.y-n.goalY)>300;
 if(d.lift.site>=0&&abs(j.y-e.y)>1400&&dist(j.p,n.goal)>176)changed=true;
 if(changed){d.lift.aborts=0;n.leapDone=false;n.failures=0;n.jammed=false;}
 if(!d.danger.pending&&(n.phase==N::Stair||n.phase==N::Detour)&&dogStairContact(d,j,range)){
  n.points.clear();n.waypoint=0;n.phase=N::Direct;n.probe=0;n.failures=0;
  n.align=true;d.stuck=d.fix=0;d.speed=0;d.turn=d.re3?108:96;
  if(d.mode!=Run)d.enter(Run);
 }
 if(d.danger.pending){
  dogFindPath(d,j,false,true);
 }else if(n.phase==N::Direct){
  // Finish the landing on its support. Reacquire the target before
  // accelerating around a small platform, using ordinary turn limits.
  if(n.align){
   if(!changed&&range<3600&&(abs(e.y-j.y)<=240||dogStairContact(d,j,range))){
    int turn=locomotion::delta(locomotion::angle(direction(e.p,j.p))-locomotion::angle(e.yaw));
    int limit=d.lift.top?clamp((d.tick-1)*32,32,96):96;
    int step=clamp(turn,-limit,limit);
    if(dogLiftBackstep(d,step))return true;
    e.yaw=locomotion::rad(locomotion::angle(e.yaw)+step);
    if(abs(turn)>limit){d.speed=0;dogRunPose(d,step);return true;}
    d.turn=d.re3?108:96;d.fix=d.stuck=0;
   }
   n.align=false;
  }
  // A wall contact is not proof of failure. Native skids, attack
  // recoveries and scripted entries can carry old contact counts.
  if(n.probeTick+1!=frame)n.probe=0;
  n.probeTick=frame;
  if(!n.probe){n.anchor=e.p;n.lastRange=range;}
  ++n.probe;
  bool stalled=n.probe>=48&&n.lastRange-range<350&&
     (range>4000||!dogOpenLine(e.room,e.p,e.y,j.p,j.y));
  if(n.probe>=48)n.probe=0;
  if(!stalled){
   if(abs(e.y-j.y)<=320)return false;
   if(dogStairContact(d,j,range)){
    int turn=locomotion::delta(locomotion::angle(direction(e.p,j.p))-locomotion::angle(e.yaw));
    if(d.mode!=Skid&&abs(turn)>96){
     e.yaw=locomotion::rad(locomotion::angle(e.yaw)+clamp(turn,-96,96));
     d.speed=0;dogRunPose(d,turn);return true;
    }
    return false;
   }
   if(j.y-e.y>320&&j.y-e.y<=650&&range<3000&&dogOpenLine(e.room,e.p,e.y,j.p,j.y))return false;
  }
  dogFindPath(d,j);
 }else if(n.phase==N::Rest||n.phase==N::Hidden){
  bool modified=changed||dogLayout(e.room)!=n.layout;
  if(n.jammed&&(modified||dist(j.p,n.goal)>120||dogCrowd(d)!=n.crowd)){
   modified=true;n.jammed=false;n.failures=0;
  }
  if(modified||(!n.jammed&&++n.quiet>=(abs(e.y-j.y)<320?30:120))){
   n.quiet=0;dogFindPath(d,j);
  }
 }else if((changed&&n.planAge>=6)||dogLayout(e.room)!=n.layout){
  // When the target runs along a landing, retain a usable approach
  // to the current tread. A moving neighbour in the distant search
  // cells must not reverse the pursuer already entering the flight.
  bool follow=n.phase==N::Stair&&n.target==d.target&&n.layout==dogLayout(e.room)&&
              n.stall==0&&n.stale<5&&abs(n.goalY-j.y)<=320&&abs(j.y-e.y)>500&&
              n.waypoint<int(n.points.size())&&
              (dist(e.p,n.points[n.waypoint])>1050||dogSlopeAt(e.room,e.p,e.y));
  if(!follow){
   bool escaping=n.phase==N::Escape;
   dogFindPath(d,j);
   if(escaping&&n.phase==N::Hidden)dogFindPath(d,j,false,true);
  }
 }
 ++n.planAge;
 if(d.lift.action==Lift::Queue)return dogLiftBack(d,j);
 if(n.phase==N::Stage&&dogLiftScout(d,j))return true;
 if(n.phase==N::Rest||n.phase==N::Hidden){
  d.stuck=0;d.speed=0;d.choice=0;
  if(d.mode!=Wait)d.enter(Wait);
  dogPose(d,0,d.tick%action::find({1,d.token,0}).count(),15);return true;
 }
 bool leave=n.phase==N::Withdraw,escape=n.phase==N::Escape;
 auto hide=[&](){
  if(++d.danger.retry<3&&((d.danger.shelter&&dogFireVisible(d))||n.stall>=9)){
   dogFindPath(d,j,false,true);
  }else{
   d.danger.shelter=!dogFireVisible(d);
   n.obstacle=d.danger.shelter?4:5;
   n.phase=N::Hidden;n.quiet=0;d.stuck=d.speed=d.choice=0;
   d.enter(Wait);dogPose(d,0,0);
  }
 };
 int last=int(n.points.size())-1;
 if(last<0){n.phase=N::Direct;n.following=false;return false;}
 Pt body=pointAt(e.p,e.yaw,500.f);
 while(n.waypoint<last&&dist(body,n.points[n.waypoint])<260){
  ++n.waypoint;n.nearest=FLT_MAX;n.stale=0;
 }
 Pt goal=n.points[n.waypoint];
 float remaining=dist(e.p,goal);
 if(n.following&&n.phase==N::Detour){
  bool reached=n.waypoint==last&&dist(body,goal)<340;
  if(n.planAge>=18||n.stall>=6||reached){
   // As the next space opens let ordinary steering close the last gap.
   if(n.planAge>=18||n.stall>=6){
    dogFindPath(d,j);return true;
   }
   if(reached){
    int turn=locomotion::delta(locomotion::angle(direction(e.p,j.p))-locomotion::angle(e.yaw));
    float face=locomotion::rad(locomotion::angle(e.yaw)+clamp(turn,-72,72));
    if(abs(turn)>12&&dogCrowds(d,e.p,face,e.y)<0){
     e.yaw=face;d.speed=0;dogRunPose(d,turn);return true;
    }
    d.speed=0;dogPose(d,0,d.tick%action::find({1,d.token,0}).count(),7,true);return true;
   }
  }
 }
 bool launch=n.phase==N::Launch&&n.waypoint==last;
 bool stage=n.phase==N::Stage&&n.waypoint==last;
 if(stage&&(remaining<(d.lift.action==Lift::Scout?490:d.lift.descending?8:185)||d.lift.action==Lift::Wait))return dogLiftAdvance(d,j);
 if(stage&&dogLiftAlignDown(d,remaining))return true;
 bool precise=stage||launch||(!leave&&!escape&&abs(e.y-j.y)>300);
 if(!n.following&&n.waypoint==last&&(precise?remaining<140:remaining<720)){
  if(leave){n.phase=N::Rest;n.quiet=0;d.enter(Wait);dogPose(d,0,0);return true;}
  if(escape){hide();return true;}
  if(launch){
   int turn=locomotion::delta(n.launchYaw-locomotion::angle(e.yaw));
   e.yaw=locomotion::rad(locomotion::angle(e.yaw)+clamp(turn,-96,96));
   if(abs(turn)>96){dogRunPose(d,turn);return true;}
   if(dogArc(d,e.p,e.y,n.launchYaw,j,n.landing,n.landingStep)){
    n.phase=N::Flight;n.elapsed=0;n.peak=0;n.steps=0;n.attempt++;
    d.enter(Leap);dogTransit(d);return true;
   }
   n.leapDone=true;dogFindPath(d,j);return true;
  }
  if(abs(e.y-j.y)>300||!dogOpenLine(e.room,e.p,e.y,j.p,j.y)){
   if(++n.failures>=3)dogFindPath(d,j,true);else dogFindPath(d,j);
   return true;
  }
  n.phase=N::Direct;n.probe=0;n.failures=0;d.stuck=d.fix=0;
  n.waypoint=0;n.points.clear();
  d.turn=d.re3?108:96;
  // A completed path transfers to pursuit on the current stride.
  // Starting Run again would spend two steps stationary and reset the feet.
  if(d.mode==Run&&d.lift.action==Lift::Free&&d.pack.pace){
   d.speed=min(d.speed,d.pack.pace);return false;
  }
  d.enter(Run);d.speed=80;dogRunPose(d,0);return true;
 }
 if(remaining+40<n.nearest){n.nearest=remaining;n.stale=0;}
 else ++n.stale;
 if(n.stale>=36||n.stall>=9){
  if(leave){n.phase=N::Rest;n.quiet=0;return true;}
  if(escape){hide();return true;}
  ++n.failures;dogFindPath(d,j,n.failures>=3);return true;
 }
 d.aimPoint=goal;
 int diff=locomotion::delta(locomotion::angle(direction(e.p,goal))-locomotion::angle(e.yaw));
 // The path follows the front cylinder. At a tight turn an actor can
 // briefly obstruct the root, 500 units behind it. Pass tangentially,
 // keeping the same speed limits, collision and turn rate.
 if(n.stall){
  int facing=locomotion::angle(e.yaw);
  for(int delta:{0,96,-96,192,-192,288,-288,384,-384,480,-480,576,-576,672,-672,768,-768,864,-864,960,-960}){
   int yaw=facing+diff+delta;
   auto root=dogAhead(e.p,yaw,leave?48:240);
   if(!practiceFree(root,e.y,600,d.index,&e.p))continue;
   float support=e.y;
   if(!dogLane(d,dogAhead(e.p,yaw,500),dogAhead(root,yaw,500),e.y,support))continue;
   diff=locomotion::delta(yaw-facing);break;
  }
 }
 // A turn is part of the pursuit. A dog leaving Rest must join
 // its pack again even if its first step is all rotation.
 if(d.mode==Wait&&(n.phase==N::Stair||n.phase==N::Detour))d.enter(Run);
 bool pursuing=(n.phase==N::Stair||n.phase==N::Detour)&&!d.lift.top&&d.lift.action==Lift::Free;
 if(pursuing&&n.phase==N::Detour&&d.pack.group&&abs(diff)>320&&
    (d.walkContact&0x20)&&abs(d.pack.pivot)<22&&dogPackPivot(d,j,diff))return true;
 int step=clamp(diff,-96,96);
 if(pursuing&&abs(diff)>20&&step*d.pack.angular<0){
  step=clamp(step,d.pack.angular-64,d.pack.angular+64);
  if((d.walkContact&0x10)&&step*d.pack.angular<0)step=0;
 }
 e.yaw=locomotion::rad(locomotion::angle(e.yaw)+step);
 if(abs(diff)>(pursuing?768:214)){
  d.speed=0;dogRunPose(d,step);return true;
 }
 int speed=leave?48:240;
 if(pursuing){
  // Steering through an incline is ordinary running. Replanning the
  // next segment must not turn a single curved step into stop/full run.
  speed=min(d.pack.pace+40,clamp(240-max(0,abs(diff)-160)/3,64,240));
 }
 speed=min(speed,max(24,int(remaining)-(precise&&n.waypoint==last?0:470)));
 if(d.mode!=(leave?Wander:Run))d.enter(leave?Wander:Run);
 d.speed=speed;
 Pt old=e.p;
 bool ok=dogMove(d,speed);
 bool moved=ok&&dist(old,e.p)>=speed*.4f;
 if(stage&&d.lift.action==Lift::Approach&&!d.lift.descending){
  auto&l=d.lift;
  if(moved&&abs(locomotion::delta(l.yaw-locomotion::angle(e.yaw)))<160&&speed>=220){
   ++l.run;l.momentum=int(dist(old,e.p));
  }else if(remaining>420)l.run=l.momentum=0;
 }
 if(moved){n.stall=0;n.travel+=int(dist(old,e.p));}else ++n.stall;
 d.stuck=n.stall;
 if(leave&&dogs.size()>1&&dist(old,e.p)<1&&dist(d.pack.previous,e.p)<1&&
    abs(locomotion::delta(locomotion::angle(e.yaw)-locomotion::angle(d.pack.previousYaw)))<1)
  dogPose(d,0,d.tick%action::find({1,d.token,0}).count(),7,true);
 else if(leave)dogPose(d,1,d.tick%action::find({1,d.token,1}).count(),15);
 else dogRunPose(d,step);
 return true;
}
