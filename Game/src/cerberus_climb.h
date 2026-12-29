// AN-CERBERUS 8 NEW. The upper and lower supports come from the live
// type-7 surface and its type-8 exits. No room, camera or player event IDs.
using Lift=Dog::Lift;
struct LiftKey {
 int x,y;
 V root{};
 array<int,4> paws{};
 array<V,17> angles{};
};
static const vector<LiftKey>&dogLiftTrack(bool descending){
 static const auto bank=[]{
  array<vector<LiftKey>,2> result;
  for(int s=0;s<2;s++){
   ifstream f(dataDir/(s?"cerberus-down.tsv":"cerberus-up.tsv"));
   string head;getline(f,head);
   int key;
   while(f>>key){
    LiftKey k{};
    f>>k.x>>k.y>>k.root.x>>k.root.y>>k.root.z;
    for(auto&paw:k.paws)f>>paw;
    for(auto&joint:k.angles){
     int x=0,y=0,z=0;f>>x>>y>>z;
     joint={locomotion::rad(x),locomotion::rad(y),locomotion::rad(z)};
    }
    if(!f||key!=int(result[s].size()))throw runtime_error("Cerberus platform key");
    result[s].push_back(k);
   }
   if(result[s].size()!=(s?56:64))throw runtime_error("Cerberus platform motion");
  }
  return result;
 }();
 return bank[descending];
}
// Blend the two approved clips over the faster crossing. Lead with the
// front paws on the way out and match the last descent keys on contact.
static LiftKey dogCoastPose(int key){
 auto&up=dogLiftTrack(false);auto&down=dogLiftTrack(true);
 auto mix=[](LiftKey a,const LiftKey&b,float f){
  a.root=a.root*(1-f)+b.root*f;
  for(int n=0;n<17;++n){
   auto v=a.angles[n],u=b.angles[n];
   a.angles[n]=v+V{wrap(u.x-v.x)*f,wrap(u.y-v.y)*f,wrap(u.z-v.z)*f};
  }
  return a;
 };
 if(key<39)return mix(up.at(key),down.at(key-26),(key-30)/9.f);
 float sample=min(25.f,13+(key-39)*1.2f);
 return mix(down.at(int(sample)),down.at(int(sample)+1),sample-floorf(sample));
}
// Fit the two reviewed tracks as rigid paths. Cache the original skin's
// footprint in the clip coordinates. Include the crossings of mesh edges
// and consecutive frames, not just vertices at integer timestamps.
struct LiftEnvelope {
 vector<Pt> below,above;
 vector<array<Pt,4>> feet;
 vector<V> nose;
 map<int,int> fits,limit;
};
template<class Sample>
static V dogLiftVertex(const Model&m,Sample&v,Mat*rot,V*p){
 auto world=[&](int i){return p[i]+rot[i]*(v.p+(v.skin?m.bones[i].bias:V{}));};
 if(!v.w||v.a==v.b)return world(v.a);
 return world(v.a)*(1-v.w)+world(v.b)*v.w;
}
LiftEnvelope&dogEnvelope(Dog&d,bool down){
 static map<pair<int,bool>,LiftEnvelope> stored;
 auto token=modelOf(combatant(d.index));
 auto&out=stored[{token,down}];if(!out.feet.empty())return out;
 auto&m=assets.models.at(token);
 array<vector<V>,17> previous{};
 constexpr int parts[]={7,10,13,16};
 for(auto&t:dogLiftTrack(down)){
  Pose pose{};pose.origin=t.root;pose.ready=true;
  for(int n=0;n<17;n++)pose.joints[n]=locomotion::rotation(0,t.angles[n]);
  Mat rot[MaxParts];V p[MaxParts];
  locomotion::skeleton(m,pose,{float(t.x),float(t.y),0},0,rot,p);
  auto&feet=out.feet.emplace_back();
  auto&nose=out.nose.emplace_back(V{-FLT_MAX,0,0});
  auto cross=[&](V a,V b){
   constexpr float edge=-1793;
   if((a.y>edge)==(b.y>edge))return;
   float f=(edge-a.y)/(b.y-a.y);
   out.below.push_back({a.x+(b.x-a.x)*f,a.z+(b.z-a.z)*f});
  };
  for(int i=0;i<17;i++){
   auto&part=m.bones[i];
   vector<V> verts;verts.reserve(part.vert.size());
   V toe{0,-FLT_MAX,0};
   for(auto&v:part.vert){
    auto q=dogLiftVertex(m,v,rot,p);
    if(q.y>toe.y)toe=q;
    if(i==4&&q.x-t.x>nose.x)nose={q.x-t.x,q.y-t.y,q.z};
    if(q.y>-1793)out.below.push_back({q.x,q.z});
    if(!previous[i].empty())cross(previous[i][verts.size()],q);
    verts.push_back(q);
   }
   for(auto&face:part.face)for(int n=0;n<3;n++)cross(verts[face.t[n].idx],verts[face.t[(n+1)%3].idx]);
   previous[i]=move(verts);
   for(int n=0;n<4;n++)if(parts[n]==i){
    feet[n]={toe.x-t.x,toe.z};
    if(t.paws[n]==2)out.above.push_back({toe.x,toe.z});
   }
  }
 }
 return out;
}
int dogLiftInset(Dog&d,bool down,int tilt){
 auto&env=dogEnvelope(d,down);
 if(env.fits.contains(tilt))return env.fits.at(tilt);
 float s=sinf(locomotion::rad(tilt)),c=cosf(locomotion::rad(tilt));
 auto depth=[&](Pt p){return (p.x*c+p.z*s)*(down?-1.f:1.f);};
 float lip=FLT_MAX,below=-FLT_MAX;
 for(auto&v:env.above)lip=min(lip,depth(v));
 for(auto&v:env.below)below=max(below,depth(v));
 env.limit[tilt]=int(ceilf(8-lip));
 int offset=max(0,env.limit.at(tilt));
 return env.fits[tilt]=below+offset<=-5?offset:-1;
}
Pt dogLiftPoint(const Lift&l,int key){
 auto&t=dogLiftTrack(l.descending).at(key);
 auto p=dogAhead(l.edge,l.yaw,t.x);
 // Finish lining up during the approach, before any paw reaches the lip.
 float f=max(0.f,1-key/(l.descending?8.f:15.f));
 p.x+=roundf(l.offset.x*f);p.z+=roundf(l.offset.z*f);
 return p;
}
bool dogLiftBody(Dog&d,Pt p,float y,int r,bool people=true,const Pt*prior=nullptr){
 auto&e=combatant(d.index);
 if(people){
  if(!practiceFree(p,y,r,d.index))return false;
  // A body already in contact can leave the player disc over several
  // steps, but every step must strictly increase the clearance.
  auto hit=[&](Pt q,float z){
   float gap=dist(p,q);
   return abs(z-y)<1200&&gap<r+450&&(!prior||gap<=dist(*prior,q));
  };
  if(hit(h().p,height())||dogBuddy.active&&dogBuddy.death<0&&hit(dogBuddy.p,dogBuddy.y))return false;
  for(auto&[other,b]:dogs)if(other!=d.index&&dogOnStage(b)){
   auto&o=combatant(other);
   if(abs(o.y-b.air-y)<1200&&dist(p,dogFront(o.p,o.yaw))<r+600)return false;
  }
 }
 return max(abs(p.x),abs(p.z))<32700&&dist(avoidBarrel(w,e.p,p,y,r),p)<4;
}
// Keep the collision disc when crossing the lip. Only the exact supporting
// slab may meet the rising forelegs. Walls, neighbouring cars and ceilings
// are tested in the shape's own coordinates, including slanted diamonds.
bool dogLiftHull(Dog&d,Pt p,float y,int r,const Lift&l,bool crossing=false,Pt*wall=nullptr){
 auto&e=combatant(d.index);
 for(auto&b:assets.rooms.at(e.room).shapes){
  int kind=b.id&15;
  if(!(b.id&0x4000)||kind==7||kind==8||kind==11||kind==12||
     b.top>=y||-1800*b.lo<=y-1000)continue;
  if(crossing&&kind==1&&!(b.type&0xf00)&&b.top==l.bottom-1800&&
     (locomotion::inside(b,int(l.edge.x),int(l.edge.z),192)||
      l.leaving&&locomotion::inside(b,int(e.p.x),int(e.p.z),1470)))continue;
  auto q=locomotion::local(b,p);
  if(!locomotion::inside(b,int(q.x),int(q.z),r))continue;
  float x=q.x-b.x,z=q.z-b.z,dx=float(b.r-b.x),dz=float(b.b-b.z);
  if(dx<=0||dz<=0)continue;
  if(kind==9||kind==10){if(locomotion::riseAt(b,q)>=y)continue;}
  if(kind==4){
   float side=abs(x*2-dx)*dz+abs(z*2-dz)*dx;
   if(side>=dx*dz+2*r*length(dx,dz))continue;
  }else if(kind==2||kind==3||kind==0){
   float a=min(dx,dz)*.5f;
   if(length(x-clamp(x,a,dx-a),z-clamp(z,a,dz-a))>=r+a)continue;
  }else if(kind==6){
   if(!(b.id&16))x=dx-x;
   if(!(b.id&32))z=dz-z;
   if(x*dz+z*dx>=dx*dz+r*length(dx,dz))continue;
  }else if(length(x-clamp(x,0.f,dx),z-clamp(z,0.f,dz))>=r)continue;
  if(wall){
   if(kind==4)*wall={x>dx*.5f?-dz:dz,z>dz*.5f?-dx:dx};
   else{
    float a=kind==2||kind==3||kind==0?min(dx,dz)*.5f:0;
    *wall={clamp(x,a,dx-a)-x,clamp(z,a,dz-a)-z};
   }
   if(b.type&4096)*wall={wall->x-wall->z,wall->x+wall->z};
  }
  return false;
 }
 return true;
}
bool dogLiftFit(Dog&d,const Lift&l,int k,bool people=true){
 auto&e=combatant(d.index);
 auto&t=dogLiftTrack(l.descending).at(k);
 float y=float(l.bottom+t.y);
 auto root=dogLiftPoint(l,k),center=dogAhead(root,l.yaw,500);
 bool passing=l.descending?k>=10&&k<25:k>=14&&k<31;
 if(!dogLiftHull(d,center,y,600,l,passing)||!dogLiftHull(d,root,y,240,l,passing)||
    !dogLiftBody(d,center,y,600,people)||!dogLiftBody(d,root,y,310,people))return false;
 auto&env=dogEnvelope(d,l.descending);auto&feet=env.feet[k];
 auto axis=locomotion::bodyYaw(0,locomotion::rad(l.yaw));
 auto muzzle=axis*env.nose[k];
 if(!dogLiftHull(d,{root.x+muzzle.x,root.z+muzzle.z},y+muzzle.y,36,l,passing))return false;
 for(int i=0;i<4;i++)if(t.paws[i]){
  V offset=axis*V{feet[i].x,0,feet[i].z};
  Pt foot{root.x+offset.x,root.z+offset.z};
  float expected=float(l.bottom-(t.paws[i]==2?1800:0));
  if(abs(locomotion::ground(0,e.room,foot,expected)-expected)>40)return false;
 }
 if(!passing){
  if(locomotion::ground(0,e.room,root,y)!=y||locomotion::ground(0,e.room,center,y)!=y)return false;
 }
 return true;
}
int dogLiftOwner(Dog&d,int site){
 for(auto&[other,b]:dogs)if(other!=d.index&&b.lift.site==site&&b.pending<0&&dogOnStage(b)){
  auto&e=combatant(other);
  if(b.lift.reserve()||b.lift.top&&e.alive())return other;
 }
 return -1;
}
bool dogLiftValid(Dog&d,const Lift&l){
 auto&e=combatant(d.index);auto&r=assets.rooms.at(e.room);
 if(l.site<0||l.site>=int(r.shapes.size()))return false;
 auto&b=r.shapes[l.site];
 return (b.id&0x800f)==0x8007&&b.top==l.bottom-1800;
}
int dogLid(Dog&d){
 auto&e=combatant(d.index);
 if(e.room==Hall)return -1;
 auto&r=assets.rooms.at(e.room);
 for(int i=0;i<int(r.shapes.size());++i){
  auto&b=r.shapes[i];
  if((b.id&0x800f)==0x8007&&b.top==e.y&&locomotion::inside(b,int(e.p.x),int(e.p.z),0)&&
     locomotion::ground(0,e.room,e.p,e.y)==e.y)return i;
 }
 return -1;
}
void dogLiftStop(Dog&d,bool retry=false){
 auto&e=combatant(d.index);
 auto&l=d.lift;
 int failures=retry?l.aborts+1:0;
 l={};l.aborts=failures;
 l.site=dogLid(d);l.top=l.site>=0;if(l.top)l.bottom=int(e.y)+1800;
 d.path.phase=DogPath::Direct;d.path.points.clear();d.path.probe=0;
 d.stuck=d.fix=d.speed=d.vy=d.air=0;d.airborne=false;
 d.noBite=false;d.enter(Canine::Run);d.turn=d.re3?108:96;
 e.state=1;d.body=dogFront(e.p,e.yaw);d.haveBody=true;
}
// If every usable line is occupied by packmates, the foremost dog
// gets first use of the lip. The rest make room in order, backing out
// along the passage without pushing a neighbour or displacing the hero.
bool dogLiftQueue(Dog&d,const Person&j,int site){
 if(dogs.size()<2||site<0)return false;
 auto&e=combatant(d.index);auto&r=assets.rooms.at(e.room);auto&b=r.shapes[site];
 if(e.y!=b.top+1800||abs(j.y-b.top)>240||!locomotion::inside(b,int(j.p.x),int(j.p.z),240))return false;
 float best=FLT_MAX;int axis=-1;
 Pt lip{};
 for(auto&exit:r.shapes){
  if((exit.id&0x800f)!=0x8008||exit.lo!=b.lo+1)continue;
  for(int side=0;side<4;side++){
   bool along=side&1;
   int lo=along?max(b.x,exit.x):max(b.z,exit.z),hi=along?min(b.r,exit.r):min(b.b,exit.b);
   int gap=side==0?exit.x-b.r:side==1?b.z-exit.b:side==2?b.x-exit.r:exit.z-b.b;
   if(hi-lo<1200||abs(gap)>320)continue;
   float lateral=clamp(along?e.p.x:e.p.z,lo+600.f,hi-600.f);
   Pt edge{along?lateral:float(side?b.x:b.r),along?float(side==1?b.z:b.b):lateral};
   if(dist(e.p,edge)>=best)continue;
   best=dist(e.p,edge);axis=side*1024;lip=edge;
  }
 }
 if(axis<0||best>12500)return false;
 auto unit=dogAhead({},axis,1);
 vector<pair<int,int>> line;
 for(auto&[index,member]:dogs){
  if(!dogOnStage(member)||member.house||member.pending>=0||member.target!=d.target||member.entered)continue;
  auto&other=combatant(index);
  if(abs(other.y-e.y)>100||(!dogMember(member)&&member.lift.action==Lift::Free&&member.path.phase==DogPath::Direct))continue;
  float x=other.p.x-lip.x,z=other.p.z-lip.z;
  int ahead=int(x*unit.x+z*unit.z);
  if(ahead<0||ahead>12500||abs(x*unit.z-z*unit.x)>1950)continue;
  line.emplace_back(member.lift.reserve()?-1:ahead,index);
 }
 if(line.size()<2)return false;
 sort(line.begin(),line.end());
 int rank=0;while(rank<int(line.size())&&line[rank].second!=d.index)rank++;
 if(rank==int(line.size()))return false;
 auto&l=d.lift;
 int failures=l.aborts;
 l={};l.action=Lift::Queue;l.actor=line[0].second;l.site=site;l.aborts=failures;
 l.normal=axis;l.yaw=(axis+2048)&4095;l.edge=lip;l.bottom=b.top+1800;
 l.start=dogAhead(lip,axis,3630+rank*2240);
 return true;
}
bool dogLiftBack(Dog&d,const Person&j){
 auto&e=combatant(d.index);auto&l=d.lift;
 // A hunter may have taken the opposite lip while this approach was
 // clearing. The active reservation supersedes the earlier local order.
 int owner=dogLiftOwner(d,l.site);
 if(owner>=0&&!dogs.at(owner).lift.descending)l.actor=owner;
 bool first=l.actor==d.index;
 if(!dogLiftValid(d,l)||!dogs.contains(l.actor)||!dogOnStage(dogs.at(l.actor))||
    dogs.at(l.actor).pending>=0){dogLiftStop(d);return true;}
 Pt u=dogAhead({},l.normal,1);
 float gap=(l.start.x-e.p.x)*u.x+(l.start.z-e.p.z)*u.z;
 int old=locomotion::angle(e.yaw),turn=locomotion::delta(l.yaw-old);
 float face=locomotion::rad(old+clamp(turn,-72,72));
 if(dogCrowds(d,e.p,face,e.y)<0)e.yaw=face;
 ++l.clock;
 if(gap>115&&l.clock<100){
  int step=min(94,int(gap));
  if(!dogMove(d,step,l.normal-locomotion::angle(e.yaw)))d.speed=0;
  else d.speed=step;
  dogPose(d,d.speed?9:0,l.clock%action::find({1,d.token,d.speed?9:0}).count(),5,true);
  return true;
 }
 d.speed=0;
 // The staging slot is only a clearance point. Once the leader has
 // picked a run-up, search the free floor outside that lane immediately.
 auto&lead=dogs.at(l.actor).lift;
 if(!first&&(lead.reserve()||lead.top)&&!lead.descending){
  l.action=Lift::Scout;l.ring=int(dist(e.p,j.p));l.clock=0;l.start=e.p;
  return dogLiftScout(d,j);
 }
 if(first||dogs.at(l.actor).lift.action==Lift::Free&&!dogs.at(l.actor).lift.top||
    dogs.at(l.actor).lift.descending){
  if(++l.wait>=10){dogLiftStop(d,true);return true;}
 }
 dogPose(d,0,l.clock%action::find({1,d.token,0}).count(),7,true);
 return true;
}
// Called only after the floor graph and ordinary jump have both failed.
// Score complete reachable approaches, not just the nearest corner.
template<class Nodes>
int dogLiftPlan(Dog&d,const Person&j,const Nodes&nodes){
 auto&e=combatant(d.index);auto&r=assets.rooms.at(e.room);
 if(e.room==Hall||d.house||d.entered||d.waitingSignal)return -1;
 auto&l=d.lift;
 if(l.aborts>=3)return -1;
 if(d.overshot>=0&&(dist(j.p,d.overshotGoal)>1650||abs(j.y-e.y)<280))d.overshot=-1;
 float best=FLT_MAX;int dest=-1,waiting=-1,guard=-1;
 Lift plan{};
 // Index the reachable subset of this search. Rebuilt for each dog
 // on every plan, so occupancy, masks and changes of target are live.
 // A takeoff farther than 650 from all reachable body centres cannot
 // connect to the path, regardless of how well the animation fits.
 auto bucket=[](float x){return clamp(int(floorf(x/1024.f))+32,0,63);};
 array<int,64*64> head;head.fill(-1);
 vector<int> next(nodes.size(),-1);
 float minX=FLT_MAX,minZ=FLT_MAX,maxX=-FLT_MAX,maxZ=-FLT_MAX;
 for(int i=0;i<int(nodes.size());++i){
  auto&v=nodes[i];if(!v.visited||abs(v.y-e.y)>100)continue;
  minX=min(minX,v.p.x);minZ=min(minZ,v.p.z);maxX=max(maxX,v.p.x);maxZ=max(maxZ,v.p.z);
  auto&first=head[bucket(v.p.x)+64*bucket(v.p.z)];
  next[i]=first;first=i;
 }
 auto connected=[&](Pt center,float cost){
  for(int z=bucket(center.z-650);z<=bucket(center.z+650);++z)
   for(int x=bucket(center.x-650);x<=bucket(center.x+650);++x)
    for(int i=head[x+64*z];i>=0;i=next[i]){
     auto&v=nodes[i];float gap=dist(v.p,center);
     if(gap<=650&&v.g+gap+cost<best)return true;
    }
  return false;
 };
 auto choose=[&](const Lift&test,Pt center,float cost,int&common){
  if(center.x<minX-650||center.x>maxX+650||center.z<minZ-650||center.z>maxZ+650)return;
  float lower=cost+dist(center,nodes[0].p);
  if(lower>=best||common<0||!connected(center,cost))return;
  auto&bank=dogLiftTrack(test.descending);
  // Side offsets decay to exactly zero by key 15. The suffix is
  // identical for all approaches to this lip with this heading.
  if(!common){
   common=-1;
   for(int k:{34,47,19,24,16,21,28,31,40})if(!dogLiftFit(d,test,k))return;
   for(int k=15;k<int(bank.size());++k){
    if(k==16||k==19||k==21||k==24||k==28||k==31||k==34||k==40||k==47)continue;
    if(!dogLiftFit(d,test,k))return;
   }
   common=1;
  }
  for(int k=0;k<15;++k)if(!dogLiftFit(d,test,k))return;
  for(int i=0;i<int(nodes.size());++i){
   auto&v=nodes[i];
   float gap=dist(v.p,center);
   if(!v.visited||gap>650||v.g+gap+cost>=best||abs(v.y-e.y)>100)continue;
   float floor=e.y;
   if(!test.descending&&!dogLane(d,v.p,center,v.y,floor))continue;
   if(test.descending&&abs(locomotion::ground(0,e.room,v.p,v.y)-test.bottom+1800)>20)continue;
   best=v.g+gap+cost;dest=i;plan=test;
  }
 };
 for(int i=0;i<int(r.shapes.size());++i){
  auto&b=r.shapes[i];
  if((b.id&0x800f)!=0x8007||(b.type&4096)||b.top!=-1800*(b.lo+1))continue;
  bool down=e.y==b.top&&locomotion::inside(b,int(e.p.x),int(e.p.z),16);
  if(down?abs(j.y-b.top-1800)>280:e.y!=b.top+1800)continue;
  bool over=!down&&abs(j.y-e.y)<=280;
  if(!down&&!over&&(abs(j.y-b.top)>280||!locomotion::inside(b,int(j.p.x),int(j.p.z),250)))continue;
  int owner=dogLiftOwner(d,i);
  if(owner>=0&&!down){waiting=owner;guard=i;continue;}
  for(auto&exit:r.shapes){
   if((exit.id&0x800f)!=0x8008||exit.lo!=b.lo+1||(exit.type&4096))continue;
   for(int side=0;side<4;side++){
    bool vertical=side&1;
    int x=side==0?b.r:side==2?b.x:0,z=side==1?b.z:side==3?b.b:0;
    int start=vertical?max(b.x,exit.x):max(b.z,exit.z);
    int end=vertical?min(b.r,exit.r):min(b.b,exit.b);
    int delta=side==0?exit.x-b.r:side==1?b.z-exit.b:side==2?b.x-exit.r:exit.z-b.b;
    if(abs(delta)>320||end-start<1200)continue;
    int yaw=(side^(down?0:2))*1024;
    int face=vertical?z:x;
    constexpr int shifts[]={256,-256,512,-512,768,-768};Pt offsets[6]{};
    for(int n=0;n<6;++n)offsets[n]=dogAhead({},yaw+1024,shifts[n]);
    for(int lane=start+246;lane<=end-246;lane+=48){
     // A trigger can overlap the physical support by a small amount.
     // Anchor the paw choreography to the actual edge of the floor.
     int sideFace=face;
     for(auto&support:r.shapes){
      if((support.id&0x800f)!=0x8001||(support.type&0xf00)||support.top!=b.top)continue;
      int edge=side==0?support.r:side==1?support.z:side==2?support.x:support.b;
      if(abs(edge-face)>192)continue;
      if(vertical?(lane<support.x||lane>support.r):(lane<support.z||lane>support.b))continue;
      sideFace=edge;break;
     }
     Pt lip{float(vertical?lane:sideFace),float(vertical?sideFace:lane)};
     int preferred=locomotion::delta(locomotion::angle(down?direction(lip,j.p):direction(e.p,lip))-yaw);
     preferred=clamp(preferred,-400,400);
     bool quiet=down&&(dist(e.p,j.p)>12000||d.mode==Canine::Wander);
     if(!quiet&&(down||over)&&dist(dogAhead(lip,yaw,300),j.p)>=dist(lip,j.p))continue;
     int options[]={preferred,preferred*3/4,preferred/2,preferred/4,0,-80,80,-160,160,-240,240,-330,330};
     int tested[13]{},count=0;
     for(int tilt:options){
      if(find(tested,tested+count,tilt)!=tested+count)continue;
      tested[count++]=tilt;
      int inset=dogLiftInset(d,down,tilt);if(inset<0)continue;
      Lift test{};test.site=i;test.bottom=b.top+1800;test.descending=down;
      test.normal=yaw;test.yaw=(yaw+tilt)&4095;test.over=over;test.inset=inset;test.calm=quiet;
      int limit=dogEnvelope(d,down).limit.at(tilt);
      for(int clearance=0;clearance<(limit<-8&&!down?2:1);clearance++){
      test.offset={};
      test.inset=clearance?max(-142,limit):inset;
      test.edge=dogAhead(lip,yaw,down?-test.inset:test.inset);
      auto&seq=dogLiftTrack(down);
      test.start=dogAhead(test.edge,test.yaw,seq.front().x);
      test.end=dogAhead(test.edge,test.yaw,seq.back().x);
      if(locomotion::ground(0,e.room,test.start,e.y)!=e.y||
         locomotion::ground(0,e.room,test.end,float(b.top))!=(down?b.top+1800:b.top))continue;
      float cost=(down?1.f:.12f)*dist(test.end,j.p)+abs(tilt-preferred)*2.f+clearance*415;
      auto start=test.start;
      auto center=down?start:dogAhead(start,test.yaw,500);
      if(center.x<minX-1418||center.x>maxX+1418||center.z<minZ-1418||center.z>maxZ+1418)continue;
      int common=0;
      choose(test,center,cost,common);
      if(!down&&dest<0){
       for(int n=0;n<6&&common>=0;++n){
        Pt offset=offsets[n];test.offset=offset;
        test.start={start.x+offset.x,start.z+offset.z};
        choose(test,{center.x+offset.x,center.z+offset.z},cost+abs(shifts[n])*.3f,common);
       }
      }
      }
     }
    }
   }
  }
  if(guard<0&&!over)guard=i;
 }
 if(dest>=0){
  plan.action=Lift::Approach;plan.top=plan.descending;plan.aborts=l.aborts;
  plan.attempt=l.attempt+1;l=plan;
  return dest;
 }
 bool occupied=waiting>=0&&dogs.at(waiting).lift.top&&!dogs.at(waiting).lift.reserve();
 if(guard>=0&&occupied&&e.y==r.shapes[guard].top+1800&&abs(j.y-r.shapes[guard].top)<240){
  l={};l.action=Lift::Scout;l.site=guard;l.actor=waiting;l.bottom=int(e.y);l.start=e.p;l.ring=int(dist(e.p,j.p));
  return 0;
 }
 if(guard>=0&&l.aborts<2&&dogLiftQueue(d,j,guard))return 0;
 if(guard>=0&&l.aborts<2&&dist(e.p,j.p)<12500){
  auto&b=r.shapes[guard];
  float score=-FLT_MAX;
  for(int i=1;i<int(nodes.size());++i){
   const auto&v=nodes[i];float travel=dist(v.p,e.p);
   if(!v.visited||v.g>4700||travel<620||abs(v.y-e.y)>100)continue;
   float sep=dist(v.p,j.p);
   if(sep<2200||sep>10000)continue;
   if(waiting>=0){
    auto&o=dogs.at(waiting).lift;
    if(dist(v.p,o.start)<2200||dist(v.p,o.edge)<2000||dist(v.p,o.end)<1700)continue;
   }
   float rate=-abs(sep-(waiting>=0?6700.f:3350.f))+.1f*travel-.11f*v.g;
   if(rate>score){score=rate;dest=i;}
  }
  if(dest>=0){
   int retry=l.aborts;l={};l.action=Lift::Scout;l.site=guard;l.aborts=retry;l.actor=waiting;
   l.start=nodes[dest].p;l.bottom=b.top+1800;l.top=e.y==b.top;
  }
 }
 return dest;
}
// The run-up is a reservation, not a parking place. Once a hunter
// occupies the lid, the others search along the free floor around it.
// Check both body ends for real travel and preserve a short turning arc.
bool dogLiftScout(Dog&d,const Person&j){
 using namespace locomotion;
 auto&e=combatant(d.index);auto&l=d.lift;
 if(l.action!=Lift::Scout||l.actor<0||l.top)return false;
 if(!dogLiftValid(d,l)||dogLiftOwner(d,l.site)!=l.actor||
    dogs.at(l.actor).lift.descending||abs(j.y-e.y+1800)>240){
  dogLiftStop(d);return true;
 }
 auto&lead=dogs.at(l.actor).lift;
 if(!lead.top&&!lead.reserve())return false;
 // A scout arriving along a planned path must finish clearing it first.
 if(!l.ring){
  if(dist(e.p,l.start)>=490)return false;
  l.ring=int(dist(e.p,j.p));l.clock=0;
 }
 auto clearance=[&](Pt p){
  Pt v{lead.edge.x-lead.start.x,lead.edge.z-lead.start.z};
  float t=clamp(((p.x-lead.start.x)*v.x+(p.z-lead.start.z)*v.z)/max(1.f,v.x*v.x+v.z*v.z),0.f,1.f);
  return dist(p,{lead.start.x+t*v.x,lead.start.z+t*v.z});
 };
 if(d.mode!=Canine::Run){d.enter(Canine::Run);d.tick=1;}
 int face=angle(e.yaw);Pt front=dogFront(e.p,e.yaw);
 auto fits=[&](Pt p,int f){
  auto center=dogFront(p,rad(f));
  if(lead.reserve()&&(clearance(p)<min(1600.f,clearance(e.p))||
                      clearance(center)<min(1450.f,clearance(front))))return false;
  float floor=e.y;
  if(!dogLane(d,front,center,e.y,floor)||abs(floor-e.y)>90||
     abs(ground(0,e.room,p,e.y)-e.y)>90||!practiceFree(p,e.y,600,d.index,&e.p)||
     dogCrowds(d,p,rad(f),e.y)>=0)return false;
  auto h=collision3(e.p,p,e.room,e.y,{},270,d.barred?0xc000:0x4000);
  return !(h.flags&0x100)&&dist(h.p,p)<4;
 };
 if(l.clock<=0||dist(e.p,l.start)<180){
  float best=-FLT_MAX;
  for(int n=0;n<16;++n){
   int yaw=face+n*256;float y=e.y;
   for(int r:{1800,1020,560}){
    auto p=dogAhead(e.p,yaw,r);
    if(!dogLane(d,front,dogFront(p,rad(yaw)),e.y,y)||abs(y-e.y)>90||
       !fits(p,yaw))continue;
    int turn=delta(yaw-face);
    // Space the scouts by their approach distances. A single shared
    // ring would jam the same narrow entrance a second time.
    float ring=max(4300.f,l.ring-(lead.reserve()?0.f:1100.f));
    float score=r*.62f-abs(turn)*.26f-abs(dist(p,j.p)-ring)*1.1f;
    if(turn*d.pack.angular<0)score-=210;
    if(score>best){best=score;l.start=p;}
    break;
   }
  }
  l.clock=24;
 }
 --l.clock;
 int turn=delta(angle(direction(e.p,l.start))-face);
 d.aimPoint=l.start;d.pack.wish=l.start;
 int steer=clamp(turn,-80,80);
 if(d.pack.angular*steer<0&&abs(turn)>96)steer=clamp(steer,d.pack.angular-48,d.pack.angular+48);
 int speed=min(88,d.pack.pace+24);
 if(abs(turn)>740)speed=0;
 if(abs(turn)<96)d.pack.pivot=0;
 for(int k:{speed,speed/2,0}){
  if(k==0&&!steer)continue;
  auto p=dogAhead(e.p,face+steer,k);
  if(!fits(p,face+steer))continue;
  if((d.pack.pace<8&&abs(steer)<8)||abs(steer)>48)d.pack.pivot=0;
  dogLiftSet(d,p,e.y,e.y,rad(face+steer));
  d.speed=k;d.stuck=d.fix=0;dogRunPose(d,steer);return true;
 }
 l.clock=0;
 if(dogPackPivot(d,j,turn))return true;
 d.speed=0;dogPose(d,0,d.tick%action::find({1,d.token,0}).count(),7,true);
 return true;
}
void dogLiftSet(Dog&d,Pt p,float floor,float y,float yaw){
 auto&e=combatant(d.index);
 e.p=p;e.y=floor;e.yaw=yaw;d.air=int(floor-y);
 d.body=dogFront(p,yaw);d.haveBody=true;
}
bool dogLiftAdvance(Dog&d,const Person&j){
 auto&e=combatant(d.index);auto&l=d.lift;
 if(!dogLiftValid(d,l)){dogLiftStop(d,true);return true;}
 if(l.action==Lift::Wait){
  bool busy=l.actor>=0&&dogLiftOwner(d,l.site)>=0;
  if(++l.wait>=(busy?16:22)){dogLiftStop(d,l.actor<0);return true;}
  int yaw=locomotion::angle(e.yaw);
  int diff=locomotion::delta(locomotion::angle(direction(e.p,j.p))-yaw);
  float a=locomotion::rad(yaw+clamp(diff,-80,80));
  if(dogCrowds(d,e.p,a,e.y)<0)e.yaw=a;
  dogPose(d,0,l.clock++%action::find({1,d.token,0}).count(),7,true);return true;
 }
 if(l.action==Lift::Scout){
  l.action=Lift::Wait;d.speed=0;d.enter(Canine::Wait);dogPose(d,0,0);return true;
 }
 int yaw=locomotion::angle(e.yaw);
 int diff=locomotion::delta(l.yaw-yaw);
 float a=locomotion::rad(yaw+clamp(diff,-96,96));
 if(dogCrowds(d,e.p,a,e.y)>=0||++l.clock>100){dogLiftStop(d,true);return true;}
 e.yaw=a;
 if(abs(diff)>96){d.speed=0;dogRunPose(d,diff);return true;}
 if(l.action==Lift::Approach){
  auto real=dogAhead(l.edge,l.yaw,dogLiftTrack(l.descending)[0].x);
  l.offset={e.p.x-real.x,e.p.z-real.z};
  l.action=Lift::Threat;l.time=0;
  d.enter(Canine::Snarl);
 }
 int warning=l.descending?4:l.run>=8&&d.overshot!=l.site?1:26;
 if(l.time<warning){
  if(!l.time&&!l.descending)dogCue(d.index,d.re3,4);
  d.speed=0;dogPose(d,l.descending?0:3,l.time++,5,true);return true;
 }
 auto&bank=dogLiftTrack(l.descending);
 for(int k=0;k<int(bank.size());++k){
  if(!dogLiftFit(d,l,k)){dogLiftStop(d,true);return true;}
 }
 l.action=l.descending?Lift::Down:Lift::Up;l.key=-1;l.time=0;
 d.enter(Canine::Run);d.hit=d.fix=d.blood=0;d.noBite=true;
 dogLiftMotion(d);return true;
}
// A type-8 descent interaction is not a wall to the forepaws.
// Complete a short final sidestep on the real surface, keeping all
// neighbouring hulls and occupied places solid.
bool dogLiftAlignDown(Dog&d,float remaining){
 auto&e=combatant(d.index);auto&l=d.lift;
 if(l.action!=Lift::Approach||remaining>(l.descending?1400:560))return false;
 if(!l.descending){
  int facing=locomotion::angle(e.yaw);
  int turn=locomotion::delta(l.yaw-facing);
  e.yaw=locomotion::rad(facing+clamp(turn,-96,96));
  int angle=locomotion::angle(direction(e.p,l.start));
  bool moved=dogMove(d,min(85,int(remaining)),angle-locomotion::angle(e.yaw));
  if(!moved&&++l.clock>=14){dogLiftStop(d,true);return true;}
  d.speed=moved?85:0;
  dogRunPose(d,turn);return true;
 }
 auto a=direction(e.p,l.start);
 int yaw=locomotion::angle(e.yaw);
 int error=locomotion::delta(l.yaw-yaw);
 float turn=locomotion::rad(yaw+clamp(error,-96,96));
 auto p=pointAt(e.p,a,min(75.f,remaining));
 p={roundf(p.x),roundf(p.z)};
 auto clear=[&](Pt at,float facing){
  return dogLiftFoot(d,at,facing)&&dogLiftBody(d,dogFront(at,facing),e.y,600)&&
         dogLiftBody(d,at,e.y,310)&&dogCrowds(d,at,facing,e.y)<0;
 };
 if(l.sideArc||!clear(p,turn)){
  // An early attack can finish near a wall. A simultaneous turn and
  // approach may be obstructed even though the descent itself is clear.
  // Find space for a complete turn before walking to the lip.
  auto arc=[&](Pt at,int sweep){
   if(!clear(at,locomotion::rad(l.yaw)))return false;
   for(int a=48;a<abs(sweep);a+=48)
    if(!clear(at,locomotion::rad(yaw+(sweep<0?-a:a))))return false;
   return true;
  };
  if(!l.sideArc&&error){
   int best=INT_MAX;
   for(int course=0;course<4096;course+=256){
    Pt at=e.p;
    for(int count=0;count<=14;count++){
     if(count){
      at=dogAhead(at,course,65);
      if(!clear(at,e.yaw))break;
     }else if(course)continue;
     int cost=count*65+int(dist(at,l.start));
     if(cost+abs(error)/2>=best)continue;
     int sweep=error;
     if(!arc(at,sweep)){
      sweep+=sweep<0?4096:-4096;
      if(cost+abs(sweep)/2>=best||!arc(at,sweep))continue;
     }
     bool ok=true;int n=max(1,int(ceilf(dist(at,l.start)/65.f)));
     for(int k=1;k<=n;k++){
      Pt q{roundf(at.x+(l.start.x-at.x)*k/n),roundf(at.z+(l.start.z-at.z)*k/n)};
      if(!clear(q,locomotion::rad(l.yaw))){ok=false;break;}
     }
     if(!ok)continue;
     best=cost+abs(sweep)/2;l.sideSteps=count;l.sideHeading=course;l.sideArc=sweep;
    }
   }
  }
  if(l.sideArc){
   int step=l.sideSteps?0:clamp(l.sideArc,-96,96);
   auto next=l.sideSteps?dogAhead(e.p,l.sideHeading,65):e.p;
   float heading=locomotion::rad(yaw+step);
   if(clear(next,heading)){
    dogLiftSet(d,next,e.y,e.y,heading);d.speed=l.sideSteps?65:0;
    if(l.sideSteps)--l.sideSteps;
    else l.sideArc-=step;
    dogRunPose(d,step);return true;
   }
   l.sideSteps=l.sideArc=0;
  }
  d.speed=0;
  if(++l.clock>18)dogLiftStop(d,true);
  else dogPose(d,0,l.clock,5);
  return true;
 }
 dogLiftSet(d,p,e.y,e.y,turn);
 d.speed=75;dogRunPose(d,error);return true;
}
// A top does not grant permission to carry a normal attack off its edge.
bool dogLiftFoot(Dog&d,Pt root,float yaw){
 auto&e=combatant(d.index);
 auto center=dogFront(root,yaw);
 if(d.lift.top&&d.lift.action==Lift::Free&&e.room!=Hall){
  auto hit=locomotion::collision3(center,center,e.room,e.y,{},600,d.barred?0xc000:0x4000);
  if((hit.flags&0x100)||dist(hit.p,center)>3)return false;
 }
 if(locomotion::ground(0,e.room,root,e.y)!=e.y||
    locomotion::ground(0,e.room,center,e.y)!=e.y)return false;
 // The muzzle extends considerably beyond the forward OBA disc
 // on a turning jump. Reserve its arc even after a blocked overshoot.
 return dogLiftHull(d,center,e.y,600,d.lift)&&dogLiftHull(d,root,e.y,260,d.lift)&&
        dogLiftHull(d,pointAt(root,yaw,1550),e.y-850,90,d.lift);
}
// An impact travels in the shooter's world direction. Collisions remove
// only the component into the obstructing surface. No weapon scatter or
// turn of the dog may change this vector.
void dogLiftImpact(Dog&d,bool shot){
 auto&e=combatant(d.index);auto&l=d.lift;
 bool strong=d.blast||(d.re3?(d.weapon==4||d.weapon==19):d.weapon==7);
 bool released=l.track()&&!l.top||l.tilted;
 bool raised=l.action==Lift::Up&&l.key>=14&&l.key<31;
 int direction=shot?locomotion::angle(d.shotYaw):(l.normal+2048)&4095;
 int speed=shot?(strong?240:released?120:70):120;
 Pt vector=dogAhead({},direction,speed);
 l.follow=0;l.action=Lift::Impact;l.vector=direction;l.velocity=speed;
 l.impact=shot?(strong?2:1):3;l.braked=0;l.tilted=raised||l.tilted;
 l.dx=int(vector.x);l.dz=int(vector.z);l.time=0;l.lift=0;
 d.path.phase=DogPath::Direct;d.path.points.clear();
 d.speed=speed;d.vy=l.top&&strong?-140:0;
 d.airborne=d.air>0||d.vy<0;
 d.enter(Canine::Hit);d.hit=d.blood=0;d.noBite=true;
}
void dogLiftDamp(Lift&l,int amount){
 int speed=int(roundf(length(float(l.dx),float(l.dz))));
 l.velocity=max(0,speed-amount);
 if(speed){
  l.dx=int(roundf(float(l.dx)*l.velocity/speed));
  l.dz=int(roundf(float(l.dz)*l.velocity/speed));
 }
}
// As the grip releases, keep the low vertices of 17/0..2 on the solid
// face for as long as a limb still overlaps it. This tests the same
// animated vertices as the renderer, including skin weights.
int dogLiftClearance(Dog&d,const Model&m,Mat*rot,V*p){
 auto&l=d.lift;
 if(l.action!=Lift::Impact||!(l.tilted||l.leaving)||!dogLiftValid(d,l))return 0;
 auto&b=assets.rooms.at(combatant(d.index).room).shapes.at(l.site);
 auto normal=dogAhead({},l.normal,1);
 float depth=0;
 for(auto&bone:m.bones)for(auto&vertex:bone.vert){
  V q=dogLiftVertex(m,vertex,rot,p);
  float covered=(q.x-l.edge.x)*normal.x+(q.z-l.edge.z)*normal.z+l.inset;
  if(!l.leaving&&covered<=1||!locomotion::inside(b,int(q.x),int(q.z),l.leaving?0:192))continue;
  depth=max(depth,q.y-l.bottom+1800);
 }
 return int(ceilf(depth));
}
void dogLiftBlend(Dog&d,Performer&sp,const Model&m,action::Id id,int k,int fade){
 auto&e=combatant(d.index);
 // Keep the longest natural blend whose legs clear the edge. A short
 // mix can still arc through the lip as the rear feet curl into 17/2.
 Performer prior=sp;int least=INT_MAX;
 int remaining=sp.id!=id?fade:sp.blend;
 for(int n=remaining;n>=0;--n){
  Performer sample=prior;sample.blend=n;
  sample.set(m,id,k,n,e.p,e.yaw,e.room);
  Mat rot[MaxParts];V pts[MaxParts];
  locomotion::skeleton(m,sample.pose,{e.p.x,e.y-d.air,e.p.z},e.yaw,rot,pts);
  int depth=dogLiftClearance(d,m,rot,pts);
  if(depth<least){least=depth;sp=sample;}
  if(depth<=4)break;
 }
}
void dogLiftSlide(Dog&d){
 auto&e=combatant(d.index);auto&l=d.lift;
 bool impact=l.action==Lift::Impact;
 auto k=l.time++;
 if(impact)k=d.tick++;
 float y=e.y-d.air;
 if(!impact||k){
  Pt normal{};
  auto floorAt=[&](Pt p){return locomotion::ground(0,e.room,p,e.y);};
  auto free=[&](Pt q){
   auto center=dogFront(q,e.yaw);
   // Reserve a real landing place below the body even while it clears
   // the top of a low obstacle. Do not ignore a wall in the descent.
   float floor=floorAt(q);
   float check=max(y,min(floor,float(l.bottom-1800)));
   normal={};
   if(!dogLiftHull(d,center,check,600,l,l.tilted||l.leaving,&normal)||
      !dogLiftHull(d,q,check,310,l,l.tilted||l.leaving,&normal)||
      !dogLiftBody(d,center,y,600)||!dogLiftBody(d,q,y,310))return false;
   if(!impact&&!dogLiftHull(d,dogAhead(q,l.vector,1500),check-300,120,l,false,&normal))return false;
   if(floor>e.y+320&&(!dogLiftBody(d,q,floor,420)||!dogLiftBody(d,center,floor,600)))return false;
   return true;
  };
  auto project=[&](Pt n){
   float drag=(l.dx*n.x+l.dz*n.z)/max(1.f,n.x*n.x+n.z*n.z);
   if(drag<=0)return false;
   l.dx-=int(roundf(n.x*drag));l.dz-=int(roundf(n.z*drag));
   l.braked=1;
   return true;
  };
  // Below the top the front face stops an incoming hit from behind.
  // It cannot reverse the shot and throw the dog back at the shooter.
  if(l.tilted&&floorAt(e.p)==l.bottom)project(dogAhead({},l.normal,1));
  Pt p=e.p;
  for(int tries=0;tries<3;tries++){
   Pt q{e.p.x+l.dx,e.p.z+l.dz};
   if(free(q)){p=q;break;}
   if(tries==2||!project(normal)){l.dx=l.dz=0;l.braked=1;break;}
  }
  float floor=floorAt(p);
  if(floor>e.y+320)l.leaving=true;
  dogLiftDamp(l,0);
  bool perched=l.tilted&&floor<e.y;
  if(floor>e.y||floor>y){
   d.airborne=true;
   if(!impact)l.over=true;
  }
  if(perched&&l.velocity&&l.time<20){
   // The centre may be a little beyond the lip while the rear paws
   // still hang free (up[27..30]). Arrest gravity at the supporting
   // surface until the impulse has carried the centre back outside.
   y=min(y,floor);floor=e.y;d.vy=0;d.airborne=true;
  }else if(d.airborne){
   y+=d.vy;d.vy+=40;
   if(y>=floor){y=floor;d.vy=0;d.airborne=false;}
  }else y=floor;
  if(!d.airborne)dogLiftDamp(l,10);
  l.top=floor==l.bottom-1800&&!l.tilted;
  dogLiftSet(d,p,floor,y,e.yaw);d.speed=l.velocity;
 }
 if(impact)dogPose(d,17,min(2,k),l.tilted?3:7);
 else{
  l.key=d.airborne?max(39,l.key+1):l.over?49:min(l.key+1,38);
  dogPose(d,l.key>=39?16:15,0,0);
 }
 if(!d.airborne&&(!l.velocity||e.y==l.bottom)){
  bool upper=e.y==l.bottom-1800;
  l.top=upper;l.action=Lift::Free;l.velocity=l.dx=l.dz=0;d.speed=0;
  if(!upper)dogCue(d.index,d.re3,d.re3?9:10);
  if(impact){d.tick=3;d.noBite=false;}
  else if(!upper){
   d.overshot=l.site;d.overshotGoal=d.path.goal;
   l.action=Lift::Down;l.descending=true;l.key=25;l.offset={};
   l.edge=dogAhead(e.p,l.yaw,-dogLiftTrack(true)[25].x);
   d.airborne=false;d.noBite=true;
  }else dogLiftStop(d);
 }
}
// A descending dog carries the momentum of the last paw off the
// platform. Branch after both hind feet are down, before the idle tail.
bool dogLiftDepart(Dog&d){
 auto&e=combatant(d.index);auto&l=d.lift;
 bool calm=l.calm;
 int n=l.follow++;
 if(!n){
  dogLiftStop(d);
  l.calm=calm;l.follow=1;
  d.enter(calm?Canine::Wander:Canine::Run);
  d.tick=calm?25:1;d.runKey=7;
  if(calm){d.walkPhase=1;d.heading=locomotion::angle(e.yaw);d.walkGoal=pointAt(e.p,e.yaw,2400);}
 }
 constexpr int correction[]={26,38,29,0};
 int speed=calm?30:min(240,97+40*n+(d.re3?0:correction[min(3,n)]));
 if(!dogMove(d,speed)){
  l.follow=0;d.speed=0;dogPose(d,0,0,3,true);return true;
 }
 d.speed=speed;
 if(calm){l.follow=0;dogPose(d,1,24,3);return true;}
 dogPose(d,2,d.runKey,3,true);
 d.runKey=(d.runKey+1)%action::find({1,d.token,2}).count();
 if(n>=3)l.follow=0;
 return true;
}
// A turn-only step can run out of room for the muzzle even though
// the body has landed safely. Make room with the original 9 backstep,
// keeping the same clearance for both the current and next heading.
bool dogLiftBackstep(Dog&d,int turn){
 auto&e=combatant(d.index);auto&l=d.lift;
 if(!l.top||!d.path.align||turn==0)return false;
 int facing=locomotion::angle(e.yaw);
 float wanted=locomotion::rad(facing+turn);
 // Finish opening the gap before control returns to normal pursuit.
 // Otherwise the first 40-unit run step can trigger a large player-disc
 // separation all at once, even though the muzzle cleared the wall.
 auto&person=d.target&&dogBuddy.active?dogBuddy:h();
 bool tight=l.clock&&abs(e.y-person.y)<1200&&dist(dogFront(e.p,wanted),person.p)<1050;
 if(dogLiftFoot(d,e.p,wanted)&&!tight)return false;
 if(l.clock>=12){d.path.align=false;return false;}
 int speed=l.clock<8?50:30;
 for(int bias:{0,160,-160,320,-320}){
  Pt root=dogAhead(e.p,facing+2048+bias,speed);
  auto from=dogFront(e.p,e.yaw),to=dogFront(root,e.yaw);
  // A turn may have already put the muzzle's disc close to Jill. Allow
  // a strictly separating backstep, never a step further into a person.
  auto clear=[&](Pt p,float floor){
   return abs(floor-e.y)>1200||dist(to,p)>=1050||dist(to,p)>dist(from,p);
  };
  if(!dogLiftFoot(d,root,e.yaw)||!dogLiftBody(d,root,e.y,310)||
     !dogLiftBody(d,to,e.y,600,false)||!practiceFree(to,e.y,600,d.index,&from)||
     !clear(h().p,height())||dogBuddy.active&&!clear(dogBuddy.p,dogBuddy.y)||
     dogCrowds(d,root,e.yaw,e.y)>=0)continue;
  dogLiftSet(d,root,e.y,e.y,e.yaw);
  d.speed=speed;d.stuck=d.fix=0;
  dogPose(d,9,l.clock++,3,true);return true;
 }
 d.path.align=false;
 return false;
}
// Only count real pursuit steps. Run and Skid share the same collision
// history here even when a native turn resets the PS1 contact counter.
// This is sampled after movement and pack arbitration, never on a UI tick.
void dogLiftProgress(Dog&d){
 auto&e=combatant(d.index);auto&l=d.lift;
 // Preparation for a descent reserves a collision-free turning arc.
 // Only the pursuit counter should be reset outside active pursuit.
 if(l.top&&l.descending&&l.action==Lift::Approach){
  l.blockedRun=l.pivotDelay=0;return;
 }
 if(!l.pursuing||d.pack.yield>=0||d.mode!=Canine::Run&&d.mode!=Canine::Skid){
  l.blockedRun=l.pivotDelay=l.sideSteps=l.sideArc=l.sideSweep=0;return;
 }
 // Measure net travel, not the length of a series of alternating
 // contact corrections. A turn in place without running does not count.
 if(!l.blockedRun)l.pivotAnchor=d.pack.previous;
 if(l.sideSteps||l.sideArc||l.sideSweep||d.speed<=0||
    dist(e.p,l.pivotAnchor)>=128)l.blockedRun=l.pivotDelay=0;
 else ++l.blockedRun;
}
// Find a supported step and a continuous turning arc. Prefer the normal
// backstep. If its arc is blocked, try the other direction, a lateral
// approach or a short turn before shifting. No movement of the target.
bool dogLiftPivot(Dog&d,const Person&j){
 auto&e=combatant(d.index);auto&l=d.lift;
 if(!l.top||l.action!=Lift::Free||!dogLiftValid(d,l)||abs(e.y-j.y)>240||
    d.mode!=Canine::Run&&d.mode!=Canine::Skid||d.danger.pending||d.path.align||
    d.path.phase!=DogPath::Direct||dogFatal>=0||d.pack.flank||
    d.pack.group&&dogOtherAttack(d)>=0)return false;
 using namespace locomotion;
 l.pursuing=true;
 int face=angle(e.yaw);
 auto fits=[&](Pt p,int a){
  float yaw=rad(a);
  return dogLiftFoot(d,p,yaw)&&dogLiftBody(d,p,e.y,310)&&
         dogLiftBody(d,dogFront(p,yaw),e.y,600)&&dogCrowds(d,p,yaw,e.y)<0;
 };
 auto canStep=[&](Pt from,Pt p,int a){
  float yaw=rad(a);auto front=dogFront(from,yaw);
  return dogLiftFoot(d,p,yaw)&&dogLiftBody(d,p,e.y,310,true,&from)&&
         dogLiftBody(d,dogFront(p,yaw),e.y,600,true,&front)&&dogCrowds(d,p,yaw,e.y)<0;
 };
 auto clearArc=[&](Pt p,int from,int sweep){
  if(!fits(p,from+sweep))return false;
  for(int a=48;a<abs(sweep);a+=48)if(!fits(p,from+(sweep<0?-a:a)))return false;
  return true;
 };
 // On a miss, line up again before committing to the normal leap.
 // A valid heading alone is insufficient if the next stride would
 // leave the support or drive the muzzle into a neighbouring wall.
 bool retry=l.retry&&dist(l.sideTarget,j.p)<260;l.retry=false;
 auto runway=[&](Pt p,int heading){
  // Use the real forward-cylinder projection. A model can fit at
  // both endpoints yet make no forward progress against a guide wall.
  auto trial=e;trial.p=p;trial.yaw=rad(heading);
  Dog sample=d;sample.mode=Canine::Leap;sample.airborne=false;
  sample.body=dogFront(p,trial.yaw);sample.haveBody=true;
  // Even within reach, a close wall can force a large correction on
  // takeoff. Require a supported first step before choosing this lane.
  sample.pack.previous=p;sample.pack.previousYaw=trial.yaw;
  dogMove(sample,40,0,&trial);
  if(dist(trial.p,p)>105)return false;
  if(!retry)return true;
  for(int n=0;n<8&&dist(trial.p,j.p)>1760;++n){
   auto q=trial.p;sample.pack.previous=q;sample.pack.previousYaw=trial.yaw;
   if(!dogMove(sample,65,0,&trial)||dist(q,j.p)-dist(trial.p,j.p)<20)return false;
  }
  return true;
 };
 if(retry){
  d.path.goal=j.p;d.path.goalY=j.y;d.path.target=d.target;d.path.probe=0;
  int heading=angle(direction(e.p,j.p));
  if(clearArc(e.p,face,delta(heading-face))&&runway(e.p,heading)){
   d.path.align=true;return false;
  }
 }
 if((l.sideSteps||l.sideArc)&&dist(l.sideTarget,j.p)>260){
  l.sideSteps=l.sideArc=l.sideSweep=0;return false;
 }
 if(!l.sideSteps&&!l.sideArc){
  // A persistent native wall contact can still warrant the old early
  // backstep while sliding. Only actual XZ stall activates recovery.
  bool stalled=l.blockedRun>=12||retry;
  if(!stalled&&(d.mode!=Canine::Run||d.stuck!=12))return false;
  if(l.pivotDelay>0){--l.pivotDelay;return false;}
  int best=INT_MAX;
  auto probe=[&](int before,int off,int bend=0){
   int yaw=face+before,course=(yaw+2048+off)&4095;Pt p=e.p;
   for(int step=1;step<=28;step++){
    int cost=step*50+abs(off)/4+abs(before)/4;
    if(cost>=best)break;
    auto previous=p;p=dogAhead(p,course,50);
    if(!canStep(previous,p,yaw))break;
    if(bend){
     if(!clearArc(p,yaw,bend))break;
     yaw+=bend;
    }
    float gap=dist(p,j.p);
    if(gap<1530||gap>3400||step<2)continue;
    int sweep=delta(angle(direction(p,j.p))-yaw);
    if(cost+abs(sweep)/8>=best||!dogOpenLine(e.room,p,e.y,j.p,j.y))continue;
    int extra=0;
    if(!clearArc(p,yaw,sweep)){
     if(!stalled)continue;
     extra=sweep<0?sweep+4096:sweep-4096;
     if(!sweep||cost+abs(extra)/8>=best||!clearArc(p,yaw,extra))continue;
    }
     if(!runway(p,yaw+sweep))continue;
    best=cost+abs(extra?extra:sweep)/8;
    l.sideSteps=step;l.sideHeading=course;l.sideTarget=j.p;
    l.sideArc=before;l.sideSweep=extra;l.sideTurn=bend;
   }
  };
  probe(0,0);
  for(int off=128;off<=1024;off+=128){probe(0,off);probe(0,-off);}
  if(!l.sideSteps&&!stalled)return false;
  if(!l.sideSteps){
   // A narrow free sector may lie between the normal 1/32 turns.
   for(int off=0;off<2048;off+=64){
    if(off<=1024&&off%128==0)continue;
    probe(0,off);probe(0,-off);
   }
  }
  if(!l.sideSteps){
   // Give a native skid a few active steps to expose a different sector.
   if(l.blockedRun<20&&!retry){l.pivotDelay=7;return false;}
   for(int sign:{1,-1})for(int a=96;a<=960;a+=96){
    if(!clearArc(e.p,face,sign*a))break;
    for(int off=-1024;off<=1024;off+=128)probe(sign*a,off);
    if(l.sideSteps)break;
   }
   if(!l.sideSteps){
    // Near an inside corner the muzzle can only turn while moving
    // away. Verify the whole curved exit, including each 50-unit
    // translation and its sweep, before committing to the retreat.
    for(int off=0;off<4096;off+=128)
     for(int bend:{-32,32,-64,64,-96,96})probe(0,off,bend);
   }
   if(!l.sideSteps&&retry){d.path.align=true;return false;}
   if(!l.sideSteps&&l.blockedRun<68){l.pivotDelay=7;return false;}
   if(!l.sideSteps){
    // No collision-free local turn. Yield to the room's existing search
    // and quiet wait for a change of target, support or occupation.
    dogFindPath(d,j,true);d.speed=0;dogPose(d,0,0,5,true);return true;
   }
  }
  l.clock=0;
  if(d.mode==Canine::Skid){d.mode=Canine::Run;d.tick=1;d.offset=0;}
 }
 if(l.sideArc){
  int step=clamp(l.sideArc,-96,96);
  if(!clearArc(e.p,face,step)){l.sideSteps=l.sideSweep=l.sideArc=0;return false;}
  e.yaw=rad(face+step);l.sideArc-=step;
  d.speed=d.stuck=d.fix=0;dogRunPose(d,step);
 }else{
  auto p=dogAhead(e.p,l.sideHeading,50);
  if(!canStep(e.p,p,face)||(l.sideTurn&&!clearArc(p,face,l.sideTurn))){
   l.sideSteps=l.sideSweep=l.sideTurn=0;return false;
  }
  dogLiftSet(d,p,e.y,e.y,rad(face+l.sideTurn));d.speed=50;d.fix=d.stuck=0;
  dogPose(d,9,l.clock++%action::find({1,d.token,9}).count(),3,true);
  if(!--l.sideSteps){l.sideArc=l.sideSweep;l.sideSweep=0;}
 }
 if(!l.sideSteps&&!l.sideArc){
  d.path.align=true;d.path.goal=j.p;d.path.goalY=j.y;d.path.target=d.target;
  d.path.probe=0;l.clock=0;d.turn=d.re3?108:96;
 }
 return true;
}
void dogLiftTurn(Dog&d){
 auto&e=combatant(d.index);auto&l=d.lift;
 if(!l.top||l.action==Lift::Impact||l.track()||!e.alive()||dogFatal>=0)return;
 if(!dogLiftFoot(d,e.p,e.yaw)){
  float start=d.pack.previousYaw;
  float diff=wrap(e.yaw-start);
  for(int n=7;n>=0;n--){
   float yaw=wrap(start+diff*n/8.f);
   if(!dogLiftFoot(d,e.p,yaw))continue;
   e.yaw=yaw;
   auto&sp=cast.at(d.index);
   Mat rot[MaxParts];V pts[MaxParts];
   locomotion::skeleton(assets.models.at(sp.token),sp.pose,{e.p.x,e.y-d.air,e.p.z},e.yaw,rot,pts);
   d.neckRoot=pts[2];d.neckPos=pts[3];d.jaw=pts[4];d.gap=dist({d.jaw.x,d.jaw.z},h().p);
   break;
  }
 }
 d.body=dogFront(e.p,e.yaw);d.haveBody=true;
}
void dogLiftMotion(Dog&d){
 auto&e=combatant(d.index);auto&l=d.lift;
 auto&seq=dogLiftTrack(l.descending);
 int k=l.key+1;
 if(l.descending){
  auto&j=d.target&&dogBuddy.active?dogBuddy:h();
  float distance=dist(e.p,j.p);
  // A sprint can carry the target out of reach during the four gaining
  // strides. Use measured outward motion, never the state of a key.
  float outward=l.observedTick==frame-1?clamp(distance-dist(e.p,l.observed),0.f,260.f):0.f;
  l.observed=j.p;l.observedTick=frame;
  if(k>=30){
   l.calm=distance+4*outward>12000||(distance>7600&&!dogOpenLine(e.room,e.p,e.y,j.p,j.y));
   if(!l.calm||k>=31){dogLiftDepart(d);return;}
  }
 }
 if(k==int(seq.size())){
  dogLiftStop(d);d.path.align=true;
  dogPose(d,0,0,7,true);return;
 }
 if(!dogLiftValid(d,l)||!dogLiftFit(d,l,k)){
  if(d.airborne){dogLiftImpact(d,false);dogLiftSlide(d);}
  else dogLiftStop(d,true);
  return;
 }
 if(!l.descending&&k==31&&l.run>=8&&d.overshot!=l.site){
  // Transfer the speed of a sustained, aligned run to the free edge.
  // Snarl and standing starts use the approved braking profile instead.
  l.action=Lift::Coast;l.top=true;l.momentum=l.velocity=min(240,l.momentum);
  l.vector=l.yaw;l.time=0;
  auto vector=dogAhead({},l.yaw,l.velocity);
  l.dx=int(vector.x);l.dz=int(vector.z);d.airborne=false;d.vy=0;
  dogLiftSet(d,e.p,float(l.bottom-1800),float(l.bottom-1800),e.yaw);
  dogLiftSlide(d);return;
 }
 l.key=k;
 auto&t=seq[k];
 Pt p=dogLiftPoint(l,k);
 l.top=l.descending?k<=13:k>=31;
 d.speed=int(dist(p,e.p));d.vy=k?t.y-seq[k-1].y:0;
 d.airborne=!l.top&&t.y!=0;
 dogLiftSet(d,p,float(l.bottom-(l.top?1800:0)),float(l.bottom+t.y),locomotion::rad(l.yaw));
 dogPose(d,l.descending?16:15,0,0);
 if(k==14)dogCue(d.index,d.re3,d.re3?8:9);
 if(k==(l.descending?23:19)||k==(l.descending?29:34))dogCue(d.index,d.re3,d.re3?9:10);
}
