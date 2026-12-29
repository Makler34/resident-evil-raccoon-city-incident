// Em10_mv03 pairs attacker and player against one initial reference.
// Both actors keep independent corrections when they hit solid scenery.
Pt grabBase{},victimBase{};
int gripPhase=0,gripKey=0,gripSide=0,releaseAge=0,hanare=0;
bool legBite=false,lifeGuard=false;
bool thrown(const Enemy&e)const{return e.zombie()&&e.state==5;}
bool crawler(const Enemy&e)const{return e.room==0x108&&(e.slot==5||e.slot==6);}
void resetContact(){grabber=-1;hanare=0;lifeGuard=false;}
// Pl_life_down's two bite modes. Save_life includes the playable value 0.
// The 0x800 status latch is not part of the save payload.
enum class BiteResult { Hold,Release,Death };
BiteResult biteDamage(bool leg,int power=30,bool western=false){
 int life=h().hp-(leg?5:power);h().hp=max(0,life);
 if(life>=0)return BiteResult::Hold;
 if(leg||(life>=(western?-14:-10)&&!lifeGuard)){lifeGuard=true;return BiteResult::Release;}
 return BiteResult::Death;
}
// Em10_pldm00 / Em10_pldm02 bind ESP00 to the neck or lower leg on
// the pose immediately preceding Joint_move2. Cosmetic RNG is independent.
void bloodAtJoint(const Model&m,const Pose&pose,V origin,float yaw,int bone,V offset,int size,int spread){
 if(!pose.ready||bone>=int(m.bones.size()))return;
 Mat r[MaxParts];V p[MaxParts];locomotion::skeleton(m,pose,origin,yaw,r,p);
 U salt=(unsigned(propAge)+1)*0x9e3779b9u^(unsigned(nextImpact)+1)*0x85ebca6bu;
 int jitter=(int(salt>>24)-128)*spread;
 impacts[nextImpact++%int(impacts.size())]={propAge,-1,size,0,1,
   p[bone]+locomotion::mulQ(r[bone],offset),yaw+locomotion::rad(jitter)};
}
void biteBlood(int size){
 auto&j=h();
 if(!playerPose.pose.ready)return;
 V offset=legBite?(gripSide?V{200,-100,0}:V{-400,-100,0}):(gripSide?V{-100,100,-200}:V{0,200,100});
 bloodAtJoint(assets.actor(),playerPose.pose,{j.p.x,j.y,j.p.z},j.yaw,legBite?10:1,offset,size,2);
 if(gripSide&&nextImpact)impacts[(nextImpact-1)%int(impacts.size())].yaw+=pi;
}
// Em10_mv06. A knocked-down zombie must first complete the fall, remain
// prone through the delay, then finish the rise before steering again.
// Use the game's own random stream for the timer and the breathing cycle.
void fallAfterThrow(Enemy&e){
 constexpr int timer[]={100,30,200,160,10,40,150,50,150,60,35,110,30,180,50,300};
 auto r=w.random();auto shift=w.random()&3;
 int waiting=timer[(r>>shift)&15]+int(w.random()&15)+1;
 const int fall=action::find({2,e.type,gripMove(e.type,3)}).count()-20;
 const int up=action::find({2,e.type,gripMove(e.type,10)}).count();
 e.phase=(e.phase&~24)|int((w.random()&3)<<3);
 // Both actor loops decrement before choosing the pose. Keep every
 // ground tick between the final fall key and the first rise key.
 e.state=5;e.age=0;e.delay=fall+waiting+up;
}
V holdDisplacement(float yaw,int family,int type,int move,int k){
 auto&seq=action::find({family,type,move});
 // Null_pos_set resolves a compressed root from the next physical key.
 // Null_pos_set2 instead uses the interpolated root in the export.
 if(family==3&&(move==1||move==4))while(k+1<seq.count()&&(seq.at(k).sequence&0x100))++k;
 return locomotion::mulQ(locomotion::bodyYaw(0,yaw),seq.at(k).travel);
}
// RE2 EM10 and RE3 EM10/16 pair the same player keys with different
// attacker slots. Resolve the bank before both displacement and drawing.
static int gripMove(int token,int move){
 return token>=lab::firstToken&&token<3000000?move-1:move;
}
void startGrip(int n){
 auto&e=combatant(n);grabber=n;gripPhase=gripKey=0;releaseAge=-1;
 legBite=crawler(e);struggle=hanare?74:148;
 e.yaw=direction(e.p,h().p);
 gripSide=cosf(h().yaw-e.yaw)<0?0:1;
 if(legBite)h().yaw=wrap(e.yaw+(gripSide?0:pi));
 e.state=6;e.age=0;aim=0;fireAge=lower=-1;pullTrigger=false;
 V v=holdDisplacement(e.yaw,2,e.type,gripMove(e.type,legBite?15:12),0);
 victimBase=grabBase={e.p.x-v.x,e.p.z-v.z};
 note("grab");
}
Pt gripPoint(Pt&base,Pt old,V offset,float blend,int room,float floor,int radius){
 Pt goal{base.x+offset.x,base.z+offset.z};
 goal={goal.x+(old.x-goal.x)*blend,goal.z+(old.z-goal.z)*blend};
 Pt hit=locomotion::resolve(0,room,old,goal,floor,{},radius).p;
 base.x+=hit.x-goal.x;base.z+=hit.z-goal.z;
 return hit;
}
void grapple(Input in){
 auto&e=combatant(grabber);auto&j=h();
 int k=gripKey,phase=gripPhase;
 const int emStart=legBite?15:12,jillStart=legBite?(gripSide?10:6):3*gripSide;
 int em=emStart+min(2,phase),ek=phase>=2?releaseAge:k;
 int pl=phase==3?9:jillStart+phase;
 bool detach=false;
 if(phase==0){
  int delta=locomotion::delta(locomotion::angle(e.yaw)+(gripSide?0:2048)-locomotion::angle(j.yaw));
  int turn=legBite?128:208;
  j.yaw=wrap(j.yaw+locomotion::rad(clamp(delta,-turn,turn)));
 }else if(phase==1){
  struggle-=2+((in.pressed&(Use|Aim|Run|Up|Down|Left|Right))?5:0);
  detach=struggle<0;
  if(legBite&&k==3)biteBlood(0x17d0);
  if(k==(legBite?0:15)){
   biteBlood(legBite?0xfd0:0x17d0);
   int power=grabber>=enemyMax?practice.actors.at(grabber).spec().power:30;
   auto loss=biteDamage(legBite,power,grabber>=enemyMax&&practice.actors.at(grabber).spec().game==2);
   if(loss==BiteResult::Death){
    pausePage(Screen::GameOver);note("game-over");return;
   }
   if(loss==BiteResult::Release)detach=true;
   sound=j.hp<=50?Hurt2:j.hp<=100?Hurt1:Hurt;
   note("damage-"+to_string(legBite?5:power));
  }
  // The victim sees the request in this update. The attacker begins
  // its release in the next update, retaining the current hold key.
  if(detach){gripPhase=phase=2;gripKey=k=0;pl=jillStart+2;}
 }
 const int fade=phase==0?(legBite?7:3):phase==2?7:0;
 V step=holdDisplacement(e.yaw,3,e.type,pl,k);
 j.p=gripPoint(victimBase,j.p,step,float(max(0,fade-k))/(fade+1),j.room,j.y,450);
 j.y=height();follow();
 playerPose.set(assets.actor(),{3,e.type,pl},k,fade,j.p,j.yaw,j.room,true);
 auto&z=cast[grabber];z.token=modelOf(e);z.roll=z.pitch=0;
 auto&m=assets.models.at(z.token);
 int efade=em==emStart?15:em==emStart+2?7:0;
 if(em==emStart+2&&!legBite&&ek==22){
  if(w.random()%4){
   fallAfterThrow(e);if(!hanare)hanare=150;
  }else{
   // The attacker can recover without a knockdown.
   e.state=12;e.age=0;e.delay=action::find({2,e.type,gripMove(e.type,em)}).count()-ek;
  }
 }
 if(e.state==6){
  if(em==17&&ek>=action::find({2,e.type,17}).count()){
   e.hp=0;e.state=3;e.phase|=128;e.age=e.delay=0;
  }else{
   V d=holdDisplacement(e.yaw,2,e.type,gripMove(e.type,em),ek);
   if(em==14&&ek>=7)d=d+locomotion::mulQ(locomotion::bodyYaw(0,e.yaw),V{-10.f*(ek-6),0,0});
   e.p=gripPoint(grabBase,e.p,d,em==emStart+2?float(max(0,7-ek))/8:0,e.room,e.y,410);
   e.y=locomotion::ground(0,e.room,e.p,e.y);
   if(em==17&&ek+1>=23&&ek+1<42&&((ek+1)&1))
    bloodAtJoint(m,z.pose,{e.p.x,e.y,e.p.z},e.yaw,1,{0,100,0},4096,4);
   z.set(m,{2,e.type,gripMove(e.type,em)},ek,efade,e.p,e.yaw,e.room);
  }
  ++e.age;
 }else if(e.state==3){
  if(e.key>=0&&e.key<255)w.flags[5][e.key]=1;
  z.set(m,{2,e.type,24},e.age-1,7,e.p,e.yaw,e.room);++e.age;
 }
 if(e.state==5||e.state==12){
  ++e.age;--e.delay;
  z.set(m,{2,e.type,e.state==5?3:gripMove(e.type,14)},(e.state==5?20:22)+e.age-1,e.state==5?15:7,e.p,e.yaw,e.room);
 }
 if(phase>=2)++releaseAge;
 if(++gripKey<action::find({3,e.type,pl}).count())return;
 gripKey=0;
 if(phase==0){gripPhase=1;return;}
 if(phase==1)return;
 if(legBite&&phase==2){
  if(gripSide)j.yaw=wrap(j.yaw+pi);
  gripPhase=3;return;
 }
 // The final paired key has already been applied above. After dropping
 // grabber, animateLive must not blend the attacker's pose a second time.
 if(grabber<enemyMax&&(e.state==5||e.state==12))injuries[grabber].poseTick=frame;
 grabber=-1;hurt=3;driver.start(0,j,assets.actor(),weaponId());driver.pose=playerPose.pose;
 note("break-free");
}
