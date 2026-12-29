// Included in Game. SLUS-00923 Pl_wep_data, Em_ck and Weapon_at_ck.
// The shot uses the selected hand's matrix and tests the actual bodies
// along the wedge. The actor selected when raising the gun need not be hit.
struct WeaponTable{
 int origin,width,height,nearLimit,midLimit,range;
 int damage[3],count[3],kind[3];
};
static const WeaponTable&weaponTable(int id,int type){
 static const auto data=[]{
  ifstream f(dataDir/"weapons.tsv");
  map<pair<int,int>,WeaponTable> result;int gun,actor,a,b,c;
  while(f>>gun>>actor>>a>>b>>c){
   WeaponTable t{};
   f>>t.origin>>t.width>>t.height>>t.nearLimit>>t.midLimit>>t.range;
   for(auto&v:t.damage)f>>v;
   for(auto&v:t.count)f>>v;
   for(auto&v:t.kind)f>>v;
   if(!f||t.range<1||!result.emplace(make_pair(gun,actor),t).second)throw runtime_error("SLUS damage table");
  }
  if(!f.eof()||result.size()!=5*48)throw runtime_error("Missing SLUS weapon records");
  return result;
 }();
 return data.at({id,type});
}
struct GunContact{
 int index=-1,side=0,radius=0,dist=INT_MAX;
 V hand{},body{},blood{};
};
struct Impact{
 int first=-1,index=-1,size=0,roll=0,sign=1;
 V at{};float yaw=0;
};
array<Impact,16> impacts{};
int nextImpact=0,aimTarget=-1;
bool objectTarget=false;
int damageCount[enemyMax]{};
GunContact lastShot;
static bool prone(const Enemy&e){return e.state==10||e.state==11;}
bool availableTarget(const Enemy&e)const{
 if(e.room!=w.jill.room||!e.hostile()||!e.alive()||e.state==9||e.state==7||e.state==8)return false;
 if(e.room==0x10d&&(e.slot==2||e.slot>=4))return false;
 if(e.room==0x104&&!w.flags[3][27])return false;
 if(e.room==0x109&&e.slot==2&&(!w.flags[3][29]||e.state==12&&e.age<16))return false;
 if(e.room==0x108&&!w.flags[3][37])return false;
 return true;
}
void aimWeapon(Input in){
 auto&j=h();
 const int n=action::find({0,100+weaponId(),0}).count();
 if(aim==1){
  aimTarget=-1;
  int low=-1;float standingRange=1e9f,lowRange=1e9f;
  for(int i=0;i<w.enemyCount;i++){
   auto&e=w.enemies[i];
   if(!availableTarget(e))continue;
   if(!clearShot(j.room,j.p,height()-1950,e.p,e.y-(prone(e)?300.f:2050.f)))continue;
   float d=dist(e.p,j.p);
   if(prone(e)||e.room==0x108&&(e.slot==5||e.slot==6)){
    if(d<lowRange){lowRange=d;low=i;}
   }else if(d<standingRange){standingRange=d;aimTarget=i;}
  }
  if(beforePractice)for(auto&[i,a]:practice.actors){
   auto&e=a.body;if(!e.alive()||a.riding||a.hidden||a.spec().part())continue;
   if(!clearShot(j.room,j.p,height()-1950,e.p,e.y-a.spec().bodyHeight*.65f))continue;
   float d=dist(e.p,j.p);
   if(e.state==5||prone(e)){if(d<lowRange){lowRange=d;low=i;}}
   else if(d<standingRange){standingRange=d;aimTarget=i;}
  }
  if(aimTarget<0)aimTarget=low;
  objectTarget=aimBarrel(aimTarget<0?nullptr:&combatant(aimTarget),(in.held&Run)!=0);
 }
 // pl_mv05_w1_t0 calls Goto00 during the raise. Holding the stance
 // does not snap back to a moving actor or auto-track another target.
 if(aim<=n){
  auto*b=intactBarrel(w);
  if((objectTarget&&b)||aimTarget>=0){
   Pt p=objectTarget&&b?b->center:combatant(aimTarget).p;
   int here=locomotion::angle(j.yaw);
   int turn=locomotion::delta(locomotion::angle(direction(j.p,p))-here);
   int step=weaponId()==1?256:196;
   j.yaw=locomotion::rad(here+clamp(turn,-step,step));
  }
 }else if(fireAge<0)j.yaw=wrap(j.yaw+in.x*locomotion::rad(weaponId()==4||weaponId()==19?24:32));
}
GunContact lineOfFire(int id, bool&drum){
 GunContact hit;
 Mat handRot[MaxParts];V handPos[MaxParts];
 locomotion::skeleton(assets.actor(),playerPose.pose,{h().p.x,height(),h().p.z},h().yaw,handRot,handPos);
 V source=handPos[4];Mat inv=locomotion::transposeM(handRot[4]);
 hit.hand=source;
 auto wedge=[&](V at,float radius,int width,int back){
  auto local=inv*V{at.x-source.x,0,at.z-source.z};
  return local.y>=back&&abs(local.z)<=width+radius+local.y*.25f;
 };
 auto*b=intactBarrel(w);
 drum=b&&id!=1&&wedge({b->center.x,-900,b->center.z},400,400,-300)&&
      clearToDrum(*b,{source.x,source.z},source.y);
 for(int i=0;i<w.enemyCount;i++){
  auto&e=w.enemies[i];
  if(!availableTarget(e)||damageCount[i]||!cast.contains(i))continue;
  if(prone(e)){
   const auto fall=e.state==11?3:1;
   int until=frontWalker(e)?action::find({2,e.type,fall}).count()-(fall==3?15:10)+3:52;
   if(e.age<until)continue;
  }
  const auto&t=weaponTable(id,e.type);
  auto&sp=cast.at(i);if(sp.token<0||!sp.pose.ready)continue;
  const auto&m=assets.models.at(sp.token);
  Mat rot[MaxParts];V p[MaxParts];
  locomotion::skeleton(m,sp.pose,{e.p.x,e.y-dogAir(i),e.p.z},e.yaw,rot,p);
  if(e.type==32){
   dogContact(hit,i,t,source,inv,wedge,p[1]);continue;
  }
  int dx=(int(source.x)-int(p[0].x))>>1,dz=(int(source.z)-int(p[0].z))>>1;
  int d=2*int(sqrt(double(dx)*dx+double(dz)*dz));
  int radius=e.type==52?500:400;
  if(d>t.range+radius||d>hit.dist)continue;
  if(!wedge(p[0],float(radius),t.width,t.origin))continue;
  if(!firearmRay(e.room,{source.x,source.z},source.y,{p[0].x,p[0].z},p[0].y,height(),e.y))continue;
  // Hit_area_parts_set: two vertical limits in hand-local space.
  float top=e.zombie()?p[1].y-600.f:e.y-3350.f;
  float bottom=e.zombie()?p[6].y+1200.f:e.y;
  if(frontWalker(e))swap(top,bottom);
  auto a=inv*(V{p[0].x,top+radius/2.f,p[0].z}-source);
  auto z=inv*(V{p[0].x,bottom-radius/2.f,p[0].z}-source);
  float lo=min(a.x,z.x),hi=max(a.x,z.x);
  if(lo>t.height||hi< -t.height)continue;
  if(frontWalker(e)&&prone(e)&&sp.id.family==2&&(sp.id.move==9||sp.id.move==10)&&sp.frame+1<55&&z.x<0)continue;
  int side=lo+(hi-lo)*110/256>0?1:lo+(hi-lo)*200/256<0?3:2;
  hit={i,side,radius,d,source,p[0],p[1]};
 }
 if(beforePractice)practiceContact(hit,id,source,inv,wedge);
 return hit;
}
void sprayBlood(int i,V point,int size,int first,bool twist){
 auto&e=combatant(i);
 constexpr int tilt[]={24,0,-24,0,-12,0,12,0};
 U seed=unsigned(nextImpact+1)*0x9e3779b9u+unsigned(e.pc)*0x85ebca6bu;
 auto rng=[&](){seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;return int(seed&255);};
 if(!size){
  point=point+V{float(64-(rng()&127)),float(228-rng()),float(64-(rng()&127))};
  size=2048+(rng()<<4);
 }
 impacts[nextImpact++%int(impacts.size())]={first,twist?i:-1,size,tilt[rng()&7],
    cosf(direction(e.p,h().p)-e.yaw)<0?-1:1,point,e.yaw};
}
void hitPose(int i,Performer&sp){
 using namespace locomotion;
 for(auto&hit:impacts)if(hit.index==i&&hit.first>=0){
  int t=propAge-hit.first;if(t<0||t>20)continue;
  int k=hit.sign*(t<4?t*8:20-t);
  Mat root=rotation(0,{0,rad(-k*hit.roll),rad(-12*k)});
  auto&joint=sp.pose.joints;
  joint[0]=compose(joint[0],root);
  joint[6]=compose(transposeM(root),joint[6]);
  if(t<4){
   Mat upper=rotation(0,{0,0,rad(-64*t*hit.sign)});
   joint[6]=compose(joint[6],upper);
   for(int q:{7,9})joint[q]=compose(transposeM(upper),joint[q]);
  }
 }
}
void collapse(Enemy&e){
 // Em10_mv06. A living actor has a distinct fall, wait, rise sequence.
 constexpr int wait[]={100,30,200,160,10,40,150,50,150,60,35,110,30,180,50,300};
 // Em10_Damage redraws Dm_cnt before Em10_mv06 selects the fall.
 // Enemy::phase packs (remaining+1) in the upper byte.
 int newLimit=0;
 if(frontWalker(e))newLimit=(16+int(w.random()&15))+1;
 int variant=w.random()&1;
 e.state=10+variant;e.age=0;
 auto r=w.random();int shift=w.random()&3;
 int timer=wait[(r>>shift)&15]+(w.random()&15);
 e.phase=(e.phase&7)|int((w.random()&3)<<3)|(newLimit<<8);
 e.delay=action::find({2,e.type,variant?3:1}).count()-(10+5*variant)+timer+action::find({2,e.type,9+variant}).count()+3;
}
// Em10_mv06 case 7, em16 Em10_Die and Em10_die05. The ray has already
// used the preceding skeleton. Dispatch damage from the counter AFTER
// Joint_move on this update. The final key clears the rising flag and
// wraps Move_cnt to zero, so a hit there is a normal standing hit.
struct RiseHit {
 int up=0,next=0;
 constexpr int deathMove()const{
  if(!next)return 0;
  if(up==9)return next<40?24:1;
  return next<55?23:1;
 }
};
static constexpr RiseHit riseCounter(int move,int count,int delay){
 return delay>0&&delay<=count?RiseHit{move,(count-delay+1)%count}:RiseHit{};
}
RiseHit riseOnHit(int i){
 auto&e=w.enemies[i];
 if((!prone(e)&&!thrown(e))||!cast.contains(i))return {};
 auto&sp=cast.at(i);
 action::Id id{2,e.type,e.state==10?9:10};
 int count=action::find(id).count();
 auto hit=riseCounter(id.move,count,e.delay);
 if(!hit.up)return {};
 sp.state=e.state;
 sp.set(assets.models.at(sp.token),id,count-e.delay,15,e.p,e.yaw,e.room);
 if(!hit.next)e.delay=0;
 return hit;
}
void bulletHit(const GunContact&hit,int gun){
 if(hit.index<0)return;
 if(hit.index>=enemyMax){practiceHit(hit,gun);return;}
 int i=hit.index;auto&e=w.enemies[i];
 auto&t=weaponTable(gun,e.type);int band=hit.dist>t.midLimit?2:hit.dist>t.nearLimit?1:0;
 damageCount[i]=t.count[band];
 if(e.type==32){dogDamage(i,t.damage[band],hit.blood,false,!band,gun,band);return;}
 int left=e.hp-t.damage[band];
 // Only the negative result is lethal. Zero is still a living actor.
 e.hp=max(0,left);
 if(e.type==52&&left<400&&!e.phase){
  e.phase=1;e.hp=400;e.state=4;e.age=0;e.delay=95;note("nemesis-down");return;
 }
 bool light=false;
 auto rise=riseOnHit(i);
 bool handoff=releaseInjury(i);
 auto&r=injuries[i];
 bool pistol=frontWalker(e)&&(gun==3||gun==18)&&cast.contains(i);
 if(r.stagger&&e.state==2&&e.age>0&&e.delay>0&&cast.contains(i))
  staggerKey(i,r.stagger,e.age-1);
 r={};
 if(handoff||rise.up)r.poseTick=frame;
 if(left<0){
  r.finishMove=rise.deathMove();
  e.state=3;e.age=e.delay=0;
  if(e.key>=0&&e.key<255)w.flags[5][e.key]=1;
  if(e.type==52){w.reward=1;w.nemesis=4;w.flags[5][68]=1;}
  note("defeated-"+to_string(e.type));
 }else if(rise.next){
  // Em10_dm07 blends back into the same rise without restarting its clock.
  auto&sp=cast.at(i);sp.period=16;sp.blend=15;light=true;
 }else if(e.zombie()){
  // The upper bits of Enemy::phase persist the damage threshold across
  // room transitions and RCS1 saves without changing the saved record.
  int level=e.phase>>8;
  if(!level)level=(16+(w.random()&15))+1;
  int remaining=level-1;
  if(!remaining&&(e.phase&32))collapse(e);
  else if(remaining>0&&(gun==3||gun==18)&&!prone(e)&&e.state<=1){
   light=true;remaining=max(0,remaining-12);
   if(pistol&&e.state==1){
    const auto&sp=cast.at(i);
    // On the first stride after mv06 the ray still sees the last rise key.
    // walkEntry advances once this tick. dm00 continues that walk next tick.
    bool stride=!e.age&&sp.id.family==2&&(sp.id.move==9||sp.id.move==10)&&sp.frame+1==sp.count();
    if(handoff||stride||(sp.id.family==1&&sp.id.move<8))r.remaining=4+17;
   }
   e.phase=(e.phase&255)|((remaining+1)<<8);
  }else if(!prone(e)){
   e.phase=(e.phase&255)|32|(1<<8);
   if(pistol){
    auto&sp=cast.at(i);
    if(e.state==1&&sp.id.family==1)walkEntry(e,sp,assets.models.at(sp.token));
    r.stagger=cosf(direction(e.p,h().p)-e.yaw)>=0?5:4;
   }
   e.state=2;e.age=0;e.delay=action::find({2,e.type,r.stagger?r.stagger:5}).count()+int(r.stagger!=0);
  }
 }else{e.state=2;e.age=0;e.delay=e.type==52?4:14;}
 if(e.zombie()){
  sprayBlood(i,hit.blood,0,propAge+1,light);
  if(!light&&hit.side!=1)for(int j=0;j<(left<0?6:5);j++)
    sprayBlood(i,hit.blood+V{0,float(200+j*45),0},left<0?4050:6000,propAge+3+j*2,false);
 }
}
