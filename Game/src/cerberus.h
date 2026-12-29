// Included by Game. EM20 lives outside the serialized Enemy records.
// Angles use 4096 units/turn. One simulation step is one 30 Hz game tick.
// Motion numbers below refer to the unflattened base EMD, never EMD3.
enum class Canine {
 Run,Wander,Approach,Sleep,Wake,Watch,Eat,Snarl,Back,Wait,Skid,Flee,
 Kennel,Circle,Rush,Charge,Leap,Land,Rebound,Hit,Down,Rise,Quick,Dead,
 Pin,Howl,HoldHowl,Feed,Entry
};
struct DogStart{Canine mode;int motion;const wchar_t*title;bool farStart;};
static constexpr DogStart dogStarts[]={
 {Canine::Run,2,L"Погоня",false},
 {Canine::Wander,1,L"Прогулка",true},
 {Canine::Approach,1,L"Подкрадывается",false},
 {Canine::Sleep,6,L"Спит",true},
 {Canine::Eat,14,L"Ест",true},
 {Canine::Snarl,3,L"Угрожает",false},
 {Canine::Kennel,11,L"Вольер",true},
 {Canine::Rush,20,L"Прыжок без укуса",true},
 {Canine::Charge,20,L"Бросок в преграду",true},
 {Canine::Entry,20,L"Вход с огнём (RE3)",true}
};
// The navigation and particle state belongs to this instance. Snapshots used
// by F2/F3 copy it with the actor. Neither save slots nor global AI use it.
struct DogPath{
 enum Step{Direct,Detour,Stair,Launch,Flight,Withdraw,Rest,Escape,Hidden,Stage};
 Step phase=Direct;
 vector<Pt> points;
 int waypoint=0,stale=0,failures=0,probe=0,attempt=0,target=-1,revision=0;
 int quiet=0,probeTick=-1,steps=0,elapsed=0,obstacle=0,launchYaw=0,stall=0,travel=0,planAge=0,landingStep=0;
 float goalY=0,lastRange=0,nearest=FLT_MAX,baseY=0,peak=0,landingY=0;
 Pt goal{},takeoff{},landing{},anchor{},jam{};
 bool align=false,leapDone=false,jammed=false,following=false;
 U layout=0,crowd=0;
};
struct Dog {
 DogPath path{};
 int overshot=-1;Pt overshotGoal{};
 struct Lift {
  enum Action {Free,Approach,Threat,Up,Down,Wait,Impact,Coast,Scout,Queue};
  Action action=Free;
  Pt edge{},start{},end{},offset{},observed{},sideTarget{},pivotAnchor{};
  int ring=0,sideSteps=0,sideHeading=0,sideArc=0,sideSweep=0,sideTurn=0,blockedRun=0,pivotDelay=0;
  bool pursuing=false,leavingTop=false,retry=false;
  int site=-1,yaw=0,normal=0,inset=0,bottom=0,key=-1,time=0,clock=0,actor=-1,run=0,momentum=0;
  int impact=0,vector=0,velocity=0,braked=0,dx=0,dz=0,lift=0,observedTick=-1,follow=0,aborts=0,attempt=0,wait=0;
  bool descending=false,top=false,over=false,tilted=false,calm=false,leaving=false;
  bool track()const{return action==Up||action==Down;}
  bool reserve()const{return action>=Approach&&action<=Down||action==Coast;}
 } lift;
 struct Pack{
  U group=0;
  int role=0,leader=-1,born=0,expires=0,release=0,wait=0,yield=-1,blocked=0,planned=-1;
  bool flank=false,arrived=false;
  float axis=0,previousYaw=0;
  Pt goal{},origin{},previous{},wish{},push{},muzzle{};
  int action=0,arc=0,steer=0,commit=0,roomCheck=-1,roomUntil=-1,backUntil=0,pivot=0;
  Pt stop{};int stopYaw=0,held=0,brace=0;
  int lean=0,angular=0,pace=0;
  Pt shift{},releaseStep{};
  int trapped=0,lastBack=-1;
  // Compare the actual projected step, not the desired facing. The
  // same shoulder may be using a different movement routine next tick.
  bool reverses(Pt move)const{
   auto oppose=[](Pt a,Pt b){
    float dot=a.x*b.x+a.z*b.z;
    return dot<0&&dot*dot>.49f*(a.x*a.x+a.z*a.z)*(b.x*b.x+b.z*b.z);
   };
   if(oppose(move,releaseStep))return true;
   return pace>8&&pace<=110&&oppose(move,shift);
  }
  bool open=false,againstWall=false;
 } pack;
 struct Danger {
  V hand{};
  int fired=-1,kind=0,seen=-1,retry=0;
  float aimError=FLT_MAX,shooterFloor=0;
  bool pending=false,shelter=false;
 } danger;
 struct Contact {
  int frame=-1,stage=0,reason=0,hp=0,after=0,limit=0,protectedNow=0,blocked=0;
  V jaw{},origin{};
  Pt adjust{};
 } contact;
 struct Dot{int born=-1;V at{};float yaw=0;};
 array<Dot,32> saliva{};
 array<Dot,6> wounds{};
 int pool=0,drips=0,hits=0;
 Canine mode=Canine::Run;
 int index=0,token=0,tick=0,speed=0,vy=0,air=0;
 int deflect=0,deflectHeading=0;
 bool neckTrack=false;
 int blockedFrame=-1,stepsThisTick=0;
 int neck=0,pitch=0,stress=0,stuck=0,fix=0,turn=0,heading=0,drift=0;
 int timer=0,loops=0,offset=0,runKey=0,anim=0,initial=0;
 int pending=-1,stamp=-1,hit=0,lastShot=0,biteDistance=-1,highGap=-1,lowGap=-1;
 bool re3=true,noBite=false,house=false,combo=false,airborne=false,skidding=false,blast=false;
 bool closeShot=false,bang=false,fire=false,entered=false,detached=false;
 bool returnWalk=false;
 int walkPhase=0,walkArea=0,rootCount=0,fromArea=-1,toArea=-1,via=-1;
 int sense=0,choice=0,bank=0,tilt=0,sideTilt=0,neck3=0,warning=0;
 int variant=0,target=0,weapon=0,band=-1,reaction=0,blood=0,drops=0,element=0;
 int elementTime=0,elementBirth=0,impactTime=0,bloodMark=0,ice=0,bodyHit=0,partnerHit=0;
 U pieces=0;
 bool direct=false,waitingSignal=false,ignoreShot=false,released=false,barred=false,corpse=false;
 Pt aimPoint{},body{},previous{},lookPoint{};
 bool haveBody=false;
 U walkContact=0;
 Pt walkGoal{},walkCenter{};
 int shine=0,flyTime=0;
 V fragments{};float fragmentYaw=0;
 // Render-only anchors. ESP 03/15 copies the part matrix at birth.
 V mistRoot[2]{};int mistYaw=0,mistCount=0,mistSub=0;
 Pose fragmentPose{};
 V jaw{},neckPos{},neckRoot{},flatRoot{},heroFocus{};
 float gap=0,shotYaw=0;
 void enter(Canine next){
  if(mode==Canine::Wander||mode==Canine::Approach||mode==Canine::Snarl||mode==Canine::Rebound)blood=0;
  if(next!=Canine::Wander&&next!=Canine::Approach)returnWalk=false;
  if(next==Canine::Wander){walkPhase=0;walkContact=0;}
  mode=next;tick=0;anim=0;
 }
 bool lowered()const{return mode==Canine::Down||mode==Canine::Rise||mode==Canine::Hit&&!airborne||mode==Canine::Quick;}
};
int dogStart=0,dogFatal=-1,dogStagger=0,dogBusy=0,dogStriker=-1;
bool dogProtected=false;
int dogEvadeMove=0,dogEvadeTicks=0,dogReactionTime=0,dogDeathElapsed=0;
float dogEvadeYaw=0;
int dogEvadeDirection=0,dogEvadeCode=0,dogEvadeSpeed=0,dogEvadeActor=-1;
#include "cerberus_lab.h"
bool dogAlert=false,dogWake=false,dogPaired=false;
map<int,Dog> dogs;
#include "cerberus_pan.h"
struct DogCue{
 int actor,number,wave,gain;
 int bank=0,pan=0,distance=0,left=127,right=127,priority=0,mask=0,voice=-1;
 bool lock=false,accepted=false,occluded=false;
 int cut=0,attenuation=0,sourceX=0,sourceY=0,sourceZ=0;
};
vector<DogCue> dogSounds;
int dogAir(int i)const{auto p=dogs.find(i);return p==dogs.end()?0:p->second.air;}
Dog&dogInit(int i,Canine mode){
 auto&e=combatant(i);
 auto&d=dogs[i];d={};d.index=i;d.token=e.type;
 d.re3=i<enemyMax||e.type>=3000000;
 d.lastShot=shotCount;d.heading=locomotion::angle(e.yaw);
 if(i>=enemyMax){
  d.variant=dogLab.variant;d.bank=d.re3?dogLab.bank:0;
  d.ignoreShot=d.re3&&d.variant==3;
  d.waitingSignal=d.variant==4&&mode==Canine::Entry;
  if(mode==Canine::Eat&&d.variant==5)d.released=false;
 }
 d.house=mode==Canine::Kennel||mode==Canine::Charge;
 d.enter(mode);
 // Jill's return to play after F2 supplies the launch signal for this
 // isolated start. There is no edit to the R20B trigger or room bits.
 if(mode==Canine::Entry){d.entered=true;practice.actors.at(i).hidden=true;}
 if(i<enemyMax&&e.state==12&&e.y<0){
  // The R109 entry jump uses world Y until it hands an airborne hit to EM20.
  d.air=int(-e.y);d.vy=-320+40*(e.age-8);d.speed=280;d.airborne=true;e.y=0;
 }
 return d;
}
int dogPause(bool waking=false){
 constexpr int idle[]={10,20,30,20,30,20,10,20};
 constexpr int delay[]={15,30,45,60,60,45,30,15};
 return (waking?delay:idle)[w.random()&7];
}
void dogCue(int i,bool re3,int n){
 // R109 and R311 use the same waves as RE2, renumbered after id 8.
 // effects.py already applied the third game's program gain to the PCM.
 constexpr int gain2[]={95,110,100,110,110,110,105,100,80,85,105,80};
 constexpr int gain3[]={74,86,78,86,86,86,82,78,62,66,82,62};
 int id=re3?n:n==9?-1:n>9?n-1:n;
 if(id<0||id>=12){dogSounds.push_back({i,n,-1,0});return;}
 auto&e=combatant(i);
 int bank=dogs.contains(i)?dogs.at(i).bank:0;
 if(re3&&!bank)bank=e.room==0x115?1:e.room==0x121?2:e.room==0x124?3:0;
 bool alt=bank!=0;
 constexpr int gainAlt[]={82,95,86,95,95,95,90,86,69,73,90,69};
 int gain=(!re3?gain2:alt?gainAlt:gain3)[id];
 DogCue s{i,n,id,alt&&(id==3||id==11)?100:(100*gain+gain3[id]/2)/gain3[id]};
 s.bank=!re3?2:bank==1?0x115:bank==2?0x121:bank==3?0x124:0x109;
 // EDT tone_pri & 15 matches the low nibble of RE3 Tone. RE2 assigns a
 // fixed channel. RE3 selects from a mask starting at channel 2.
 constexpr int tone[]={1,2,11,11,10,11,2,2,9,2,1,2};
 constexpr int channel[]={3,3,3,3,3,4,4,4,2,2,2,2};
 s.priority=tone[id]&7;s.lock=tone[id]&8;
 s.mask=re3?(alt?31:63):0;s.voice=re3?2:channel[id];
 s.cut=h().cut;
 auto&cam=room().pics.at(s.cut);
 s.sourceX=int(e.p.x);s.sourceY=int(e.y)-dogAir(i);s.sourceZ=int(e.p.z);
 int dx=int(cam.eye.x)-s.sourceX,dy=int(cam.eye.y)-s.sourceY,dz=int(cam.eye.z)-s.sourceZ;
 auto length=[](int x,int y,int z){
  int scale=1;
  while(1LL*x*x+1LL*y*y+1LL*z*z>INT_MAX){x>>=1;y>>=1;z>>=1;scale*=2;}
  int r=original::SquareRoot0(x*x+z*z);
  return original::SquareRoot0(r*r+y*y)*scale;
 };
 s.distance=length(dx,dy,dz);
 auto angle=[](float x,float z){return locomotion::angle(atan2f(-z,x));};
 s.pan=(angle(float(-dx),float(-dz))-angle(cam.forward.x,cam.forward.z))&4095;
 int d=s.pan&2047,pan=dogLRVT[min(d,2048-d)>>3];
 if(s.pan<2048)s.left=pan;else s.right=pan;
 s.attenuation=dogPANVT[min(127,s.distance/250)];
 s.occluded=!clearShot(e.room,{cam.eye.x,cam.eye.z},cam.eye.y,e.p,s.sourceY-1500.f,0x8400);
 for(int*v:{&s.left,&s.right}){
  if(*v>s.attenuation)*v-=s.attenuation;
  if(s.occluded)*v=*v*65/100;
 }
 if(re3){
  int distance=abs(int(short(min(59999,2*length(dx>>1,dy>>1,dz>>1)))));
  int vol=(gain*gain*0x2080f)>>17;
  int l=vol*s.left/127*(60000-distance)/60000;
  int r=vol*s.right/127*(60000-distance)/60000;
  if(!distance)l=r=vol;
  int sum=l+r;
  if(sum<1024){
   if(l==r)l=r=512;
   else if(l<r){l+=(1024-sum)/sum*l;r=1024-l;}
   else{r+=(1024-sum)/sum*r;l=1024-r;}
  }
  s.left=(l*127+vol/2)/vol;s.right=(r*127+vol/2)/vol;
 }
 dogSounds.push_back(s);
}
void dogKeyCue(const Dog&d,bool encoded3,U word){
 // Read cue flags from the playing clip, but keep the attacker's voice bank.
 auto cue=[&](int wave){dogCue(d.index,d.re3,!d.re3&&wave>=9?wave+1:wave);};
 if(encoded3){
  int s=int((word>>12)&15);
  if(s)cue(s-1);
 }else{
  if(word&0x40000)cue(8);
  if(word&0x8000000){
   int id=int(word>>28);
   if(id==9)dogCue(d.index,false,id);
   else cue(id>9?id-1:id);
  }
 }
}
// Clips 2, 12 and 13 are the same stride viewed at three steering
// angles. Blend the current key of each, never the previous footfall.
void dogStride(Dog&d,Performer&sp,action::Id id,int k,int fade){
 using namespace locomotion;
 auto running=[](int n){return n==2||n==12||n==13;};
 if(!running(sp.id.move)||sp.id.family!=id.family){
  sp.period=fade+1;sp.blend=sp.pose.ready?fade:0;
 }
 sp.id=id;sp.frame=k;
 auto&straight=action::find({1,d.token,2}).at(k);
 auto&turn=action::find({1,d.token,d.pack.lean>0?12:13}).at(k);
 int lean=abs(d.pack.lean)*4096/96;
 int w=sp.blend*4096/sp.period;
 auto&pose=sp.pose;
 V root=straight.origin*(1-lean/4096.f)+turn.origin*(lean/4096.f);
 if(auto q=action::rootScale.find(sp.token);q!=action::rootScale.end())root.y*=q->second/4096.f;
 pose.origin=root*((4096-w)/4096.f)+pose.origin*(w/4096.f);
 pose.anklesFromBody=false;
 for(int i=0;i<17;++i){
  auto a=lean==0?straight.rot[i]:lean==4096?turn.rot[i]:hokan(turn.rot[i],straight.rot[i],lean,false);
  if(w)a=hokan(pose.angles[i],a,w,false);
  pose.angles[i]=a;pose.joints[i]=rotation(0,a);
 }
 pose.ready=true;if(sp.blend)--sp.blend;
}
void dogPose(Dog&d,int move,int k,int fade=7,bool look=false,int pair=0,bool stride=false){
 auto&e=combatant(d.index);auto&sp=cast[d.index];
 sp.token=modelOf(e);sp.state=e.state;
 auto&m=assets.models.at(sp.token);
 action::Id id{1,pair?pair:d.token,move};auto&seq=action::find(id);
 k=clamp(k,0,seq.count()-1);
 bool changed=sp.id!=id||sp.frame!=k||d.stamp<0;
 auto running=[](int n){return n==2||n==12||n==13;};
 if(d.stamp>=0)sp.pose.origin=d.flatRoot;
 if(!stride)d.pack.lean=0;
 if(!stride&&sp.id!=id&&running(sp.id.move)&&running(move)&&sp.blend>=7){
  // Set_run_motion preserves both the stride and the remaining hokan.
  sp.id=id;
 }
 if(d.lift.action==Lift::Impact&&(d.lift.tilted||d.lift.leaving)){
  dogLiftBlend(d,sp,m,id,k,fade);
 }else if(stride)dogStride(d,sp,id,k,fade);
 else sp.set(m,id,k,fade,e.p,e.yaw,e.room);
 if(d.lift.track()||d.lift.action==Lift::Coast){
  auto pose=d.lift.track()?dogLiftTrack(d.lift.descending).at(d.lift.key):dogCoastPose(d.lift.key);
  sp.pose.origin=pose.root;sp.blend=0;
  for(int n=0;n<17;n++){
   sp.pose.angles[n]=pose.angles[n];
   sp.pose.joints[n]=locomotion::rotation(0,pose.angles[n]);
  }
  d.tilt=d.sideTilt=d.neck=d.neck3=0;
 }
 d.flatRoot=sp.pose.origin;
 if(d.fire&&d.shine<16){
  U tone=(++d.shine)*8u*0x010101u;
  for(int b=0;b<17;++b)sp.pose.polyLevel[b]=tone;
 }
 dogEffects(d,sp);
 if(changed&&!d.lift.track())dogKeyCue(d,pair?(pair==32||pair>=3000000):d.re3,seq.at(k).sequence);
 if(d.index>=enemyMax){
  auto&a=practice.actors.at(d.index);a.move=1000+move;a.altitude=float(d.air);
 }
 using namespace locomotion;
 // Contact and rendering consume exactly the same inclined transform.
 int roll=0,pitch=0;
 if(!d.lift.track()&&d.re3&&!d.airborne&&flight(e.room,e.p)){
  auto slope=[&](float a){
   auto l=ground(0,e.room,pointAt(e.p,a,-400),e.y);
   auto r=ground(0,e.room,pointAt(e.p,a,400),e.y);
   return clamp(delta(angle(atan2f(r-l,800))),-512,512);
  };
  roll=slope(e.yaw);pitch=slope(e.yaw+pi*.5f);
 }
 d.tilt+=clamp(roll-d.tilt,-50,50);
 d.sideTilt+=clamp(pitch-d.sideTilt,-50,50);
 if(d.tilt||d.sideTilt){
  Mat a=rotation(0,{rad(d.sideTilt),0,rad(d.tilt)});
  sp.pose.origin=mulQ(a,d.flatRoot);
  sp.pose.joints[0]=compose(a,sp.pose.joints[0]);
 }
 Mat r[MaxParts];V p[MaxParts];
 auto update=[&](){skeleton(m,sp.pose,{e.p.x,e.y-d.air,e.p.z},e.yaw,r,p);};
 update();
 d.lift.lift=dogLiftClearance(d,m,r,p);
 if(d.lift.lift){
  if(d.airborne&&d.lift.velocity&&d.vy>0){
   // Support on a limb also arrests the vertical speed. Releasing it
   // resumes gravity from the contact, never a one-frame height drop.
   d.air+=d.lift.lift;d.vy=min(d.vy,100);
   if(d.index>=enemyMax)practice.actors.at(d.index).altitude=float(d.air);
  }else sp.pose.origin.y-=d.lift.lift;
  update();
 }
 bool buddy=d.target&&dogBuddy.active;
 auto&person=buddy?static_cast<Person&>(dogBuddy):h();
 int model=buddy?dogBuddy.model:dogHero;
 auto hero=model?dogActorPose(model,buddy):playerPose.pose;
 Mat driverBones[MaxParts];V joints[MaxParts];
 skeleton(assets.dogActor(model),hero,{person.p.x,person.y,person.p.z},person.yaw,driverBones,joints);
 V focus=joints[model&&model!=3?8:1];d.lookPoint={focus.x,focus.z};
 d.heroFocus=buddy?V{h().p.x,height()-950,h().p.z}:focus;
 // Em20 attack locks body yaw before the first 20/0. Non-biting
 // rushes retain tracking through landing, except the scripted entry.
 bool rush=d.mode==Canine::Rush||d.mode==Canine::Charge||
     (d.noBite&&!d.entered&&(d.mode==Canine::Land||d.mode==Canine::Rebound));
 d.neckTrack=!d.detached&&((look&&d.mode!=Canine::Wander)||rush);
 if(!d.detached&&!d.lift.track())for(int b:{2,3}){
  auto a=sp.pose.angles[b];
  auto&current=b==2?d.neck:d.neck3;
  int want=0;
  if(d.neckTrack){
   int yaw=angle(direction({p[b].x,p[b].z},d.lookPoint))-angle(e.yaw)-ticks(sp.pose.angles[0].y);
   want=delta(clamp(delta(yaw),-384,384)-ticks(a.y));
  }
  current+=clamp(d.neckTrack?delta(want-current):-current,-32,32);
  a.y+=rad(current);sp.pose.joints[b]=rotation(0,a);
  update();
 }
 d.neckRoot=p[2];d.neckPos=p[3];d.jaw=p[4];d.gap=dist({d.jaw.x,d.jaw.z},h().p);
 d.stamp=frame;
 if(changed&&move==1&&!d.airborne&&!d.blood){
  // Particle cadence is local to this actor, not the campaign's loot RNG.
  U n=(U(frame)*0x9e3779b9u+U(d.index)*0x6c078965u);
  n^=n>>13;
  if(!(n&63)){constexpr int time[]={7,31,15,15,15,15,7,31};d.blood=time[(n>>7)&7];}
 }
 if(d.blood&&!d.detached&&(d.mode==Canine::Wander||d.mode==Canine::Approach||d.mode==Canine::Snarl)){
  // Type 6 is a small drop from the muzzle, not another wound.
  d.saliva[d.drips++%d.saliva.size()]={propAge,d.jaw,e.yaw};
  --d.blood;
 }else if(d.blood&&d.mode==Canine::Rebound&&move==22&&!d.detached){
  dogBlood(d,4);--d.blood;
 }
}
// Horizontal motion uses the room's collision masks and fixed-point body
// rotation. The floor is stored separately so a jump cannot select a stair
// above the creature or leave a stale height in the campaign snapshot.
bool dogMove(Dog&d,int speed,int offset=0,Enemy*sample=nullptr){
 if(!speed)return true;
 if(!d.pack.group&&d.pack.againstWall){d.pack.againstWall=false;d.pack.pivot=0;}
 auto&e=sample?*sample:combatant(d.index);
 auto v=locomotion::mulQ(locomotion::bodyYaw(0,e.yaw+locomotion::rad(offset)),{float(speed),0,0});
 // EM20_Init places the 600-unit OBA cylinder 500 ahead, with the
 // lower body only 1000 high. Test its center before translating the root.
 using namespace locomotion;
 auto front=[](const Enemy&b){
  auto off=mulQ(bodyYaw(0,b.yaw),{500,0,0});return Pt{b.p.x+off.x,b.p.z+off.z};
 };
 Pt start=front(e),q{start.x+v.x,start.z+v.z};
 int r=600;
 Body obstacle{};
 d.bodyHit=0;
 float nearest=FLT_MAX;
 auto offer=[&](Pt p,float foot,int radius,int high,int who){
  float y=e.y-d.air;
  if(y-(d.lowered()?1000:2000)>=foot||foot-high>=y)return;
  float separation=dist(q,p)-radius;
  if(separation<nearest&&separation<r){
   nearest=separation;obstacle={int(p.x),int(p.z),radius};d.bodyHit=who;
  }
 };
 // A missed leap may go over a player. While descending into a
 // narrow landing, however, reserve their footprint before scenery
 // can push the dog underneath the player on the next step.
 bool narrowLanding=false;
 if(d.airborne&&(d.mode==Canine::Land||d.mode==Canine::Leap)&&d.pack.group&&dist(q,h().p)<1050){
  auto hit=e.room==Hall?collision2(h().p,h().p,e.room,1450):
           collision3(h().p,h().p,e.room,h().y,{},1450,d.barred?0xc000:0x4000);
  if(dist(hit.p,h().p)>4){
   float floor=h().y;
   narrowLanding=!dogLane(d,h().p,pointAt(h().p,e.yaw,1200),floor,floor,false);
  }
 }
 bool floorContact=!d.airborne||d.mode==Canine::Charge||narrowLanding;
 // During the final paired howl the prone victim is already under
 // this dog's paws. Reapplying her standing capsule would eject the
 // actor from the pair. Keep scenery and all other actors active.
 bool pairedHowl=dogPaired&&dogFatal==d.index&&d.mode==Canine::Howl;
 if(floorContact&&!pairedHowl)offer(h().p,height(),450,1800,-1);
 if(floorContact&&dogBuddy.active&&dogBuddy.death<0&&d.index>=enemyMax)offer(dogBuddy.p,dogBuddy.y,450,1800,-2);
 for(auto&[other,b]:dogs)if(other!=d.index){
  auto&a=combatant(other);
  if(a.room==e.room&&a.alive()&&!b.waitingSignal)offer(front(a),a.y-b.air,r,b.lowered()?1000:2000,other);
 }
 Pt old=d.haveBody?d.body:start;
 if(dist(old,start)>1000)old=start;
 auto hit=e.room==Hall?collision2(old,q,e.room,r):
           collision3(old,q,e.room,e.y-d.air,obstacle,r,d.barred?0xc000:0x4000);
 if(e.room==Hall&&obstacle.radius&&dist(hit.p,{float(obstacle.x),float(obstacle.z)})<r+obstacle.radius){
  Pt c{float(obstacle.x),float(obstacle.z)};
  auto p=pointAt(c,direction(c,hit.p),float(r+obstacle.radius+1));
  hit=collision2(old,{floorf(p.x),floorf(p.z)},e.room,r);hit.flags|=0x10;
 }
 // In RE2 projecting the intended stride onto a wall can enter the
 // player's disc even if the free endpoint was outside it. Shorten
 // that projected stride before the next tick has to eject the dog.
 if(e.room==Hall&&d.mode==Canine::Run&&!d.airborne&&!d.lift.top&&
    d.lift.action==Lift::Free&&(hit.flags&0x20)&&abs(height()-e.y)<1200){
  float limit=min(1050.f,dist(start,h().p));
  if(dist(hit.p,h().p)<limit){
   auto end=hit.p;bool found=false;
   for(int n=7;n>=0;--n){
    Pt q{start.x+roundf((end.x-start.x)*n/8.f),start.z+roundf((end.z-start.z)*n/8.f)};
    auto projected=collision2(old,q,e.room,r);
    if(!(projected.flags&0x100)&&dist(projected.p,h().p)>=limit){
     hit.p=projected.p;hit.flags|=0x10;d.bodyHit=-1;found=true;break;
    }
   }
   if(!d.pack.group)d.pack.againstWall=true;
   if(!found)return false;
  }
 }
 // A player can crowd an existing contact while the dog pivots or
 // recovers. Never apply the whole separation as a single running step.
 // Relieve only an existing overlap, along the actual contact normal,
 // retaining full scenery and peer checks for every part of the move.
 if(!d.airborne&&d.bodyHit==-1&&(hit.flags&0x10)&&d.lift.action==Lift::Free&&!d.lift.top&&
    (d.mode==Canine::Run||d.mode==Canine::Leap||d.mode==Canine::Land)){
  float length=dist(start,hit.p),gap=dist(start,h().p);
  int limit=min(abs(speed)+52,128);
  if(gap<1050&&length>limit){
   auto p=pointAt(start,direction(start,hit.p),float(limit));
   p={roundf(p.x),roundf(p.z)};
   auto block=e.room==Hall?collision2(old,p,e.room,r):
              collision3(old,p,e.room,e.y,{},r,d.barred?0xc000:0x4000);
   if(block.flags&0x100||dist(block.p,p)>3||dist(block.p,h().p)<=gap)return false;
   hit.p=block.p;
  }
 }
 d.walkContact=hit.flags;
 if(!(hit.flags&0x10))d.bodyHit=0;
 if(hit.flags&0x100)return false;
 // On a support the swept hull is checked throughout the turn. The
 // room's forward guide cylinder can nevertheless be behind a seam
 // on the first step. Unwind that pre-existing contact progressively
 // along the wall normal. Never introduce a new or deeper contact.
 if(d.lift.top&&!d.airborne&&d.lift.action==Lift::Free&&
    (d.mode==Canine::Run||d.mode==Canine::Leap)&&speed>0&&
    (hit.flags&0x20)&&dist(start,hit.p)>speed+56){
  auto depth=[&](Pt c){
   auto a=e.room==Hall?collision2(c,c,e.room,r):
         collision3(c,c,e.room,e.y,{},r,d.barred?0xc000:0x4000);
   return dist(c,a.p);
  };
  float prior=depth(start);
  auto pt=pointAt(start,direction(start,hit.p),float(speed+56));
  pt={roundf(pt.x),roundf(pt.z)};
  if(prior>3&&depth(pt)<prior&&dist(pt,h().p)>=min(1050.f,dist(start,h().p))&&
     practiceFree(pt,e.y,r,d.index,&start))hit.p=pt;
 }
 // At a blind turn the shoulder may already be pressing on a wall or
 // a second actor. A collision response is a free endpoint, not extra
 // propulsion. Walk toward it while unwinding the existing overlap.
 bool relief=false;
 if(!d.airborne&&d.lift.action==Lift::Free&&(hit.flags&0x30)&&
    (d.mode==Canine::Run||d.mode==Canine::Wander||d.mode==Canine::Approach||
     d.mode==Canine::Flee||d.mode==Canine::Skid)&&dist(start,hit.p)>max(240,abs(speed)+52)){
  auto wall=[&](Pt from,Pt to,int radius){
   auto c=e.room==Hall?collision2(from,to,e.room,radius):
            collision3(from,to,e.room,e.y,{},radius,d.barred?0xc000:0x4000);
   return (c.flags&0x100)?FLT_MAX:dist(to,c.p);
  };
  float nose=wall(start,start,r),rear=wall(e.p,e.p,270);
  auto clear=[&](Pt at){
   Pt root{e.p.x+at.x-start.x,e.p.z+at.z-start.z};
   float y=ground(0,e.room,root,e.y);
   // An embedded disc cannot be the origin of a new sweep. Check
   // static depth at the two samples while still sweeping the root.
   if(abs(y-e.y)>90||wall(nose>3?at:start,at,r)>max(3.f,nose-.5f)||wall(rear>3?root:e.p,root,270)>max(3.f,rear)||
      dist(avoidBarrel(w,e.p,root,e.y,270),root)>3||!practiceFree(root,y,r,d.index,&e.p)||
      dogCrowds(d,root,e.yaw,y)>=0||d.lift.top&&!dogLiftFoot(d,root,e.yaw))return false;
   if(abs(height()-y)<1200&&(dist(at,h().p)<min(1050.f,dist(start,h().p))||
      dist(root,h().p)<min(800.f,dist(e.p,h().p))))return false;
   return true;
  };
  Pt delta{hit.p.x-start.x,hit.p.z-start.z};
  float limit=float(max(82,abs(speed)+40)),best=FLT_MAX;
  auto probe=[&](float x,float z){
   float t=min(1.f,limit/max(1.f,hypotf(x,z)));
   Pt at{start.x+roundf(t*x),start.z+roundf(t*z)};
   float loss=dist(at,hit.p);
   if(loss>=best||dist(at,start)<1||!clear(at)||
      !clear({(start.x+at.x)*.5f,(start.z+at.z)*.5f}))return;
   best=loss;q=at;
  };
  probe(delta.x,delta.z);
  for(int n=1;n<16;++n){
   float share=n/16.f;
   probe(delta.x+share*(v.x-delta.x),delta.z+share*(v.z-delta.z));
  }
  if(best==FLT_MAX)return false;
  hit.p=q;relief=true;
 }
 // At a junction one SCA response can end inside the preceding wall.
 // A projected slide must not deepen that second contact, or the next
 // turn will undo this step and leave the route seed inside the wall.
 if((hit.flags&0x20)&&(d.mode==Canine::Run||d.mode==Canine::Flee)&&!d.airborne&&
    d.lift.action==Lift::Free&&!d.lift.top){
  auto pressure=[&](Pt p){
   auto check=e.room==Hall?collision2(p,p,e.room,600):
              collision3(p,p,e.room,e.y,{},600,d.barred?0xc000:0x4000);
   return dist(p,check.p);
  };
  float next=pressure(hit.p);
  if(!relief&&next>3&&next>pressure(old)+.5f)return false;
 }
 Pt root{hit.p.x+e.p.x-start.x,hit.p.z+e.p.z-start.z};
 auto p=avoidBarrel(w,e.p,root,e.y,r);
 if(abs(p.x)>=32768||abs(p.z)>=32768||dist(p,e.p)>940||(hit.flags&0x100))return false;
 float ground=locomotion::ground(0,e.room,p,e.y);
 if(d.lift.top&&!dogLiftFoot(d,p,e.yaw))return false;
 if(!d.airborne&&abs(ground-e.y)>650)return false;
 if(d.airborne&&ground<e.y-d.air&&d.vy<0)return false;
 if(!d.airborne){
  if(!pairedHowl&&!d.bodyHit&&dist(p,h().p)<450&&dist(p,h().p)<dist(e.p,h().p)&&abs(e.y-height())<1100)return false;
  if(!practiceFree(p,ground,r,d.index,&e.p))return false;
 }
 // A turn out of a moving pack needs space for the rear feet,
 // particularly when the player was staggered towards a wall. Do
 // not crowd the last free shoulder between that wall and the player.
 if(d.pack.group&&(!d.airborne||narrowLanding)&&!d.lift.top&&d.lift.action==Lift::Free&&
    d.path.phase<=DogPath::Stair&&abs(height()-ground)<900&&
    (d.mode==Canine::Land||d.mode==Canine::Skid||d.mode==Canine::Run)){
  Pt next{p.x+start.x-e.p.x,p.z+start.z-e.p.z};
  auto prior=dogFront(d.pack.previous,d.pack.previousYaw);
  if(min(dist(next,h().p),dist(prior,h().p))<1480){
   auto pressure=[&](Pt c,int radius){
    auto hit=e.room==Hall?collision2(c,c,e.room,radius):
           collision3(c,c,e.room,e.y,{},radius,d.barred?0xc000:0x4000);
    return dist(c,hit.p);
   };
   if(pressure(next,600)>max(4.f,pressure(prior,600)))return false;
   if(pressure(next,870)>max(12.f,pressure(prior,870))&&dist(next,h().p)<dist(prior,h().p)+20)return false;
   if(dist(next,h().p)<min(1048.f,dist(prior,h().p))||
      dist(p,h().p)<min(800.f,dist(e.p,h().p)))return false;
  }
 }
 // During defeat a neighbour and the victim can touch opposite sides
 // of a fleeing dog. Do not resolve one contact deeper into the other.
 if(dogFatal>=0&&d.mode==Canine::Flee&&d.bodyHit&&!d.airborne){
  Pt next{p.x+start.x-e.p.x,p.z+start.z-e.p.z};
  auto closer=[&](Pt at,int radius){return dist(next,at)<radius&&dist(next,at)+1<dist(start,at);};
  if(abs(height()-e.y)<1200&&closer(h().p,1050))return false;
  for(auto&[index,o]:dogs)if(index!=d.index){
   auto&peer=combatant(index);
   if(peer.alive()&&peer.room==e.room&&abs(peer.y-o.air-ground)<1200&&closer(front(peer),1200))return false;
  }
 }
 int peer=dogCrowds(d,p,e.yaw,ground);
 if(peer>=0){
  d.walkContact|=0x10;d.bodyHit=peer;d.pack.yield=peer;return false;
 }
 if(d.airborne)d.air+=int(ground-e.y); // preserve world Y until gravity and contact
 // Collision can leave a correction behind the direction of travel.
 // A hunting dog must turn and choose a new lane before advancing.
 Pt moved{p.x-e.p.x,p.z-e.p.z};
 // Once both the wall and the actor are touching the front disc,
 // alternating tiny side projections are not approach strides.
 if(d.mode==Canine::Leap&&!d.airborne&&d.bodyHit&&speed==65&&
    dist(p,e.p)<25&&d.pack.reverses(moved)&&
    dist(hit.p,h().p)<=dist(start,h().p)+20)return false;
 if(d.pack.group&&d.mode==Canine::Run&&!d.airborne&&!d.lift.top&&d.lift.action==Lift::Free&&
    d.path.phase<=DogPath::Stair&&speed>0&&speed<=110&&d.pack.reverses(moved)&&
    (d.pack.held>=4||d.pack.releaseStep.x||d.pack.releaseStep.z||d.pack.pivot))return false;
 if(d.pack.open&&speed>0&&!d.lift.top&&
    (d.mode==Canine::Run||d.mode==Canine::Skid||d.mode==Canine::Approach||d.mode==Canine::Leap)&&
    (moved.x*(start.x-e.p.x)+moved.z*(start.z-e.p.z))<0)return false;
 d.pack.push={moved.x-v.x,moved.z-v.z};
 bool advanced=dist(p,e.p)>=abs(speed)*.4f;
 d.body={p.x+start.x-e.p.x,p.z+start.z-e.p.z};d.haveBody=true;
 e.p=p;e.y=ground;
 return advanced;
}
bool dogFall(Dog&d){
 d.air-=d.vy;d.vy+=40;
 if(d.air>0)return false;
 d.air=0;d.vy=0;d.airborne=false;return true;
}
// On a flight the target may close the gap during a pivot. The front
// disc is 500 ahead of the feet, so turning about the root alone can
// leave it inside the player until the next forward step. Plant the
// front of the body and swing the feet around it while the tread allows.
void dogPlantTurn(Dog&d){
 using namespace locomotion;
 auto&e=combatant(d.index);auto&s=d.pack;
 if(d.mode!=Canine::Run||d.airborne||d.target||d.lift.top||d.lift.action!=Lift::Free||
    dist(e.p,s.previous)>0)return;
 auto toe=dogFront(e.p,e.yaw);
 Pt prior=dogFront(e.p,s.previousYaw);
 // On a turn in place the forward cylinder sweeps a circle of radius
 // 500. Keep it clear of the wall during the sweep, not just when
 // movement resumes and the first stride would carry all the pressure.
 if(s.previousYaw!=e.yaw&&d.speed==0){
  auto wall=e.room==Hall?collision2(prior,toe,e.room,600):
            collision3(prior,toe,e.room,e.y,{},600,d.barred?0xc000:0x4000);
  if(dist(wall.p,toe)>3&&!(wall.flags&0x100)){
   float step=min(1.f,82.f/dist(wall.p,toe));
   Pt root{e.p.x+roundf((wall.p.x-toe.x)*step),e.p.z+roundf((wall.p.z-toe.z)*step)};
   auto q=dogFront(root,e.yaw);
   auto hit=e.room==Hall?collision2(e.p,root,e.room,270):
            collision3(e.p,root,e.room,e.y,{},270,d.barred?0xc000:0x4000);
   float y=ground(0,e.room,root,e.y);
   if(!(hit.flags&0x100)&&dist(hit.p,root)<4&&abs(y-e.y)<=90&&
      dist(avoidBarrel(w,e.p,root,e.y,270),root)<4&&practiceFree(root,y,600,d.index,&e.p)&&
      dogCrowds(d,root,e.yaw,y)<0&&dist(root,h().p)>=min(800.f,dist(e.p,h().p))&&
      dist(q,h().p)>=min(1050.f,dist(prior,h().p))){
    s.push={root.x-e.p.x,root.z-e.p.z};
    e.p=root;e.y=y;d.body=q;d.haveBody=true;return;
   }
  }
 }
 if(dist(h().p,e.p)>1680||abs(height()-e.y)>=1800)return;
 float gap=dist(toe,h().p);
 // If the flank-clearance check stops a turn, the front disc can
 // still swing into the player. Resolve that contact while turning
 // instead of transferring two turns of pressure to the next stride.
 bool flank=s.group&&s.previousYaw!=e.yaw&&(d.walkContact&0x10)&&d.speed>0;
 if(gap>=1050||gap<1||(!flank&&!dogSlopeAt(e.room,e.p,e.y)&&!dogSlopeAt(e.room,h().p,height())))return;
 if(dist(prior,h().p)<=gap&&gap>1020)return;
 // Bound relief even when the player was propelled by a previous hit.
 float length=min(82.f,1051-gap);
 auto c=pointAt(toe,direction(h().p,toe),length);
 Pt root{e.p.x+roundf(c.x-toe.x),e.p.z+roundf(c.z-toe.z)};
 auto centre=dogFront(root,e.yaw);
 auto blocked=[&](Pt a,Pt b,int radius){
  auto hit=e.room==Hall?collision2(a,b,e.room,radius):
            collision3(a,b,e.room,e.y,{},radius,d.barred?0xc000:0x4000);
  return hit.flags&0x100||dist(hit.p,b)>3||dist(avoidBarrel(w,a,b,e.y,radius),b)>3;
 };
 float y=ground(0,e.room,root,e.y);
 if(flank){
  auto edge=[&](Pt p){auto hit=e.room==Hall?collision2(p,p,e.room,870):
      collision3(p,p,e.room,e.y,{},870,d.barred?0xc000:0x4000);return dist(hit.p,p);};
  if(edge(centre)>max(12.f,edge(prior))&&dist(centre,h().p)<dist(prior,h().p)+20){
   // The shoulder cannot slide along this wall. Turn about the
   // planted forefeet while the rear follows a collision-free arc.
   int face=angle(s.previousYaw),turn=delta(angle(e.yaw)-face);
   if(abs(turn)>108)return;
   for(int n=1;n<=3;++n){
    float yaw=rad(face+turn*n/3);
    auto v=dogFront({},yaw);root={prior.x-v.x,prior.z-v.z};
    y=ground(0,e.room,root,e.y);
    if(abs(y-e.y)>90||blocked(e.p,root,270)||dist(root,h().p)<min(800.f,dist(e.p,h().p))||
       !practiceFree(root,y,600,d.index,&e.p)||dogCrowds(d,root,yaw,y)>=0)return;
   }
   centre=prior;
  }
  if(s.reverses({root.x-e.p.x,root.z-e.p.z})||dist(centre,h().p)<min(1048.f,dist(prior,h().p)))return;
 }
 if(abs(y-e.y)>90||blocked(prior,centre,600)||blocked(e.p,root,270)||
    !practiceFree(root,y,600,d.index,&e.p)||dogCrowds(d,root,e.yaw,y)>=0||
    dist(root,h().p)<min(800.f,dist(e.p,h().p)))return;
 s.push={root.x-e.p.x,root.z-e.p.z};
 e.p=root;e.y=y;d.body=centre;d.haveBody=true;
}
void dogRunPose(Dog&d,int dir){
 dogPlantTurn(d);
 // A turn that could not clear the adjacent actor is not a stride.
 // Keep the frame of the idle clip advancing until the feet can move.
 auto&s=d.pack;
 if((s.group&&d.path.phase<=DogPath::Stair||dogs.size()>1&&d.path.phase==DogPath::Withdraw)&&
    !d.airborne&&!d.lift.top&&d.lift.action==Lift::Free&&d.mode==Canine::Run&&dist(s.previous,combatant(d.index).p)<1){
  auto&e=combatant(d.index);int face=locomotion::angle(s.previousYaw);
  int turn=locomotion::delta(locomotion::angle(e.yaw)-face);
  // A turn on a planned path can press the front disk into a wall.
  // Never leave A* with an embedded starting node on the next step.
  auto overlap=[&](float yaw){
   auto p=dogFront(e.p,yaw);
   auto hit=e.room==Hall?locomotion::collision2(p,p,e.room,600):
       locomotion::collision3(p,p,e.room,e.y,{},600,d.barred?0xc000:0x4000);
   return dist(hit.p,p);
  };
  bool route=d.path.phase==DogPath::Stair||d.path.phase==DogPath::Detour||
             d.path.phase==DogPath::Direct&&dogSlopeAt(e.room,e.p,e.y);
  float allowed=route||s.group?max(3.f,overlap(s.previousYaw)):FLT_MAX;
  while(turn&&(dogCrowds(d,e.p,e.yaw,e.y)>=0||allowed<FLT_MAX&&overlap(e.yaw)>allowed)){
   turn-=clamp(turn,-12,12);e.yaw=locomotion::rad(face+turn);
  }
  if(s.held>=6&&s.brace*turn<0&&s.held%6!=0){
   turn=0;e.yaw=s.previousYaw;
  }
  if(turn)s.brace=turn;
  if(!turn&&d.tick>1){
   dogPose(d,0,d.tick%action::find({1,d.token,0}).count(),7,true);return;
  }
  dir=turn;
 }
 bool stride=(d.mode==Canine::Run||d.mode==Canine::Skid||d.mode==Canine::Flee)&&!d.lift.top&&d.lift.action==Lift::Free&&!d.airborne;
 int move=dir>0?12:dir<0?13:2;
 if(stride){
  // Use the actual turn, including any arc clipped by another body.
  // A one-unit correction is not a request for a full bank.
  int turn=locomotion::delta(locomotion::angle(combatant(d.index).yaw)-locomotion::angle(s.previousYaw));
  int target=abs(turn)<8?0:clamp(turn,-96,96);
  s.lean+=clamp((target-s.lean)/2,-24,24);
  if(abs(target-s.lean)<3)s.lean=target;
  int gate=cast.at(d.index).id.move==2?28:13;
  move=s.lean>=gate?12:s.lean<=-gate?13:2;
 }
 dogPose(d,move,d.runKey,d.lift.leavingTop?7:15,true,0,stride);

 d.lift.leavingTop=false;
 d.runKey=(d.runKey+1)%action::find({1,d.token,2}).count();
}
template<class Cone>
void dogContact(GunContact&hit,int i,const WeaponTable&t,V origin,Mat inv,Cone wedge,V chest){
 auto&e=combatant(i);auto p=dogs.find(i);
 bool low=p!=dogs.end()&&p->second.lowered();
 if(p!=dogs.end()&&(p->second.mode==Canine::Rush||p->second.mode==Canine::Charge||p->second.entered))return;
 int radius=600;
 int dx=(int(origin.x)-int(chest.x))>>1,dz=(int(origin.z)-int(chest.z))>>1;
 int range=2*original::SquareRoot0(dx*dx+dz*dz);
 if(range>=hit.dist||range>t.range+radius||!wedge(chest,float(radius),t.width,t.origin))return;
 if(p!=dogs.end()&&!objectTarget){
  // A low or high miss still has a horizontal line of aim. Evaluate it
  // before the height and obstruction tests, never as a successful hit.
  auto delta=inv*V{chest.x-origin.x,0,chest.z-origin.z};
  float lateral=abs(delta.z);
  if(delta.y>0&&lateral<=radius+range*.1f){
   p->second.danger.seen=frame;
   p->second.danger.aimError=lateral/max(1,range);
  }
 }
 // Upright weapon rays use the physical support heights. While the
 // paws are climbing a lip the lower support is still in e.y. Use the
 // actual airborne root for this check, as for the chest skeleton.
 float targetY=e.y;
 if(p!=dogs.end()&&p->second.lift.action==Lift::Up)targetY-=p->second.air;
 if(!firearmRay(e.room,{origin.x,origin.z},origin.y,{chest.x,chest.z},chest.y,height(),targetY))return;
 // Jill's Weapon_at_ck uses the two ends of Hit_area in hand space.
 // em20.c:62..71,1600..1613 and pl_wep.c:2711..2728.
 auto top=inv*(chest+V{0,(low?-500.f:-1000.f)-radius/2.f,0}-origin);
 auto bottom=inv*(chest+V{0,(low?1700.f:1200.f)+radius/2.f,0}-origin);
 if(min(top.x,bottom.x)>t.height||max(top.x,bottom.x)<-t.height)return;
 if(low&&top.x<0)return;
 hit={i,2,radius,range,origin,chest,chest};
}
void dogDamage(int i,int power,V point,bool blast,bool closeShot=false,int weapon=0,int band=0){
 if(power<=0)return;
 auto&e=combatant(i);
 auto&d=dogs.contains(i)?dogs.at(i):dogInit(i,Canine::Run);
 int hp=e.hp-power;
 e.hp=i<enemyMax?max(0,hp):hp;
 e.state=hp<0?3:2;e.age=e.delay=0;d.pending=frame;
 d.weapon=weapon;d.band=band;d.impactTime=frame;
 d.blood=0;
 if(!e.alive())d.danger={};
 if(d.danger.pending){
  int plan=d.path.revision,travel=d.path.travel;
  d.path={};d.path.revision=plan;d.path.travel=travel;
 }else d.path={};
 if(weapon>0&&weapon<(d.re3?size(dogImpact3):size(dogImpact2))){
  auto&t=d.re3?dogImpact3[weapon]:dogImpact2[weapon];
  d.reaction=hp<0?t.death:t.wound;
  if(d.reaction>=3&&d.reaction<=6){
   d.element=d.reaction;d.elementTime=0;d.elementBirth=propAge;
   if(d.element==4)d.bloodMark=int(w.random()&15);
   if(d.re3&&(d.element==4||d.element==6)){
    // RE3 EM20 Set_blood 9/10 for both deaths. A surviving acid hit
    // uses 9 on the tinted part, a surviving freeze uses 14 twice.
    bool acid=d.element==4;
    d.mistSub=!acid&&hp>=0?0x18:0x15;
    d.mistCount=acid?(hp<0?(band?0:2):1):2;
    d.mistYaw=locomotion::angle(e.yaw);
    d.mistRoot[0]=d.mistRoot[1]=point;
    if(cast.contains(i)&&cast.at(i).pose.ready){
     auto&sp=cast.at(i);Mat rot[MaxParts];V pts[MaxParts];
     locomotion::skeleton(assets.models.at(sp.token),sp.pose,{e.p.x,e.y-d.air,e.p.z},e.yaw,rot,pts);
     U seed=0x9e3779b9u*unsigned(i+1+d.elementBirth);
     for(int n=0;n<d.mistCount;n++){
      seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;
      d.mistRoot[n]=pts[d.mistCount==1?d.bloodMark:(seed&7)+n*8];
     }
    }
   }
  }
 }else d.reaction=0;
 d.shotYaw=h().yaw;d.blast=blast;d.hit=0;d.closeShot=closeShot;
 if(hp<0&&i<enemyMax&&e.key>=0&&e.key<255)w.flags[5][e.key]=1;
 if(i>=enemyMax)note(string(hp<0?"test-defeated-":"test-hurt-")+to_string(i));
 else note(hp<0?"defeated-32":"dog-hurt");
 // Set_blood(0,0) is emitted once at the body on a normal wound.
 // Special weapons retain their own impact and dismemberment effects.
 if(d.reaction==0||d.reaction==1){
  if(cast.contains(i)&&cast.at(i).pose.ready){
   auto&sp=cast.at(i);
   point=V{e.p.x,e.y-d.air,e.p.z}+locomotion::mulQ(locomotion::bodyYaw(0,e.yaw),sp.pose.origin);
  }
  d.wounds[d.hits++%d.wounds.size()]={propAge+1,point,e.yaw};
 }else sprayBlood(i,point,0,propAge+1,false);
}
#include "cerberus_impact.h"
static constexpr U dogFragmentMask=(1<<2)|(1<<3)|(1<<4)|(1<<7)|(1<<8)|(1<<9)|(1<<10);
void dogFlinch(const Enemy&e,int index){
 dogStriker=index;
 dogStagger=dogRear(e)?3:2;
 hurt=dogReactionTime=dogHero?int(assets.dogActor(dogHero).clips.at(dogStagger+1).size()):action::find({0,-1,dogStagger}).count();
 dogProtected=false;dogEvadeMove=0;
 sound=dogStagger==3?Hurt2:Hurt1;
 dodge=aim=0;pullTrigger=false;fireAge=lower=-1;kick=0;
}
void dogKnock(Dog&d){
 auto&e=combatant(d.index);
 constexpr int scatter[]={128,-192,-128,192,-256,256,256,-256};
 d.offset=locomotion::delta(locomotion::angle(d.shotYaw)-locomotion::angle(e.yaw))+scatter[w.random()&7];
 d.pending=-1;
 if(!d.lift.track()&&!d.lift.top&&d.lift.action!=Lift::Coast&&!e.alive()&&d.reaction==1&&d.airborne&&d.bang&&d.closeShot&&(w.random()&5)){
  dogBreak(d,false);
  d.offset=0;d.enter(Canine::Hit);
  if(!d.target)dogFlinch(e,d.index);
  note("dog-bang");return;
 }
 if(!e.alive()&&(d.reaction==7||(d.reaction==2&&
    (!(d.weapon==(d.re3?6:9))||!d.band)))){
  dogBreak(d,d.reaction==7);
  note(d.reaction==7?"dog-tail":"dog-head");
 }
 dogCue(d.index,d.re3,e.alive()?1:7);
 if(d.lift.track()||d.lift.top||d.lift.action==Lift::Coast||d.lift.action==Lift::Impact){
  dogLiftImpact(d,true);return;
 }
 d.lift={};
 if(!d.house&&e.alive()&&(d.mode==Canine::Hit||d.mode==Canine::Rise||d.mode==Canine::Down)){
  d.combo=true;
  e.yaw=wrap(e.yaw+locomotion::rad(int(w.random()&255)-128));
  if(d.mode!=Canine::Hit){
   d.speed=40;dogMove(d,d.speed,d.offset);d.speed=0;
   if(d.mode!=Canine::Down)d.enter(Canine::Down);
  }
  else if(d.airborne)d.offset+=2*int(w.random()&255)-256;
  return;
 }
 d.hit=0;d.combo=false;d.fix=0;
 if(d.airborne)d.speed/=2;
 else if(d.blast||e.alive()&&d.reaction==1&&!d.lowered()&&d.mode!=Canine::Sleep){d.vy=-140;d.speed=120;d.airborne=true;}
 else d.speed=!e.alive()&&(d.mode==Canine::Rise||d.mode==Canine::Down)?0:240;
 d.enter(Canine::Hit);
}
void dogRecover(Dog&d){
 auto&e=combatant(d.index);
 using enum Canine;
 int k=d.tick++;
 if(d.detached){
  int t=d.flyTime++;
  if(t<18){dogBlood(d,2);if(d.pieces&dogTailMask)dogBlood(d,3);}
  if(d.airborne&&dist(e.p,h().p)<1400)d.speed=0;
 }
 if(d.mode==Dead){
  if(!e.alive()&&!d.airborne&&d.pool<90)++d.pool;
  if(!cast[d.index].pose.ready)dogPose(d,18,action::find({1,d.token,18}).count()-1,0);
  return;
 }
 if(d.airborne&&k){
  dogMove(d,d.speed,d.offset);
  bool landing=dogFall(d);
  dogPose(d,17,min(2,k),7);
  if(landing){
   bool quick=((0x404>>(w.random()&15))&1)&&e.alive()&&!d.combo&&!d.house;
   if(!d.detached)dogCue(d.index,d.re3,(quick?9:10)+!d.re3);
   d.speed=0;
   if(quick)d.enter(Quick);else d.tick=3;
  }
  return;
 }
 if(k&&d.speed){dogMove(d,d.speed,d.offset);d.speed=max(0,d.speed-10);}
 int move=d.mode==Hit?17:d.mode==Down?18:d.mode==Rise?7:22;
 int key=k+(d.mode==Quick?15:0);
 dogPose(d,move,key,d.mode==Rise?15:d.mode==Quick?3:7);
 if(key+1<action::find({1,d.token,move}).count())return;
 if(d.mode==Hit)d.enter(Down);
 else if(d.mode==Down)d.enter(e.alive()?Rise:Dead);
 else{
  e.state=1;d.combo=false;
  int diff=locomotion::delta(locomotion::angle(direction(e.p,h().p))-locomotion::angle(e.yaw));
  d.enter(d.house?Circle:d.mode==Quick?Run:diff>=-512&&diff<512?Snarl:Back);
 }
}

// Pl_dm01 uses Jill's own forward/backward PLD tracks. Damage protection
// lasts for the entire track and only the three blend ticks carry impulse.
void dogSlide(){
 auto&j=h();
 int k=dogReactionTime-hurt;
 if(k>3)return;
 auto p=pointAt(j.p,j.yaw,dogStagger==2?-200.f:200.f);
 auto old=j.p;j.p=locomotion::resolve(0,j.room,j.p,p,j.y).p;
 j.p=avoidBarrel(w,old,j.p,j.y,450);
 // A stagger may cross a second dog before normal movement resumes.
 // Clip the existing impulse to its first contact. The struck dog and
 // the player keep their own positions if there is already penetration.
 if(dogs.size()>1){
  Pt v{j.p.x-old.x,j.p.z-old.z};float vv=v.x*v.x+v.z*v.z;
  float fraction=1;
  auto limit=[&](Pt c,float radius){
   float x=old.x-c.x,z=old.z-c.z,proj=x*v.x+z*v.z;
   if(proj>=0||vv<.01f)return;
   float gap=x*x+z*z-radius*radius;
   if(gap<=0){fraction=0;return;}
   float disc=proj*proj-vv*gap;
   if(disc>0)fraction=min(fraction,gap/(-proj+sqrtf(disc)));
  };
  for(auto&[index,d]:dogs){
   if(index==dogStriker||d.airborne||d.air||!dogOnStage(d))continue;
   auto&e=combatant(index);
   if(abs(e.y-j.y)>1100)continue;
   limit(e.p,index<enemyMax?900.f:450.f+practice.actors.at(index).spec().radius);
   limit(dogFront(e.p,e.yaw),1050);
  }
  if(fraction<1){
   Pt q{old.x+v.x*fraction,old.z+v.z*fraction};
   auto fixed=locomotion::resolve(0,j.room,old,q,j.y).p;
   j.p=dist(fixed,q)<2&&dist(avoidBarrel(w,old,q,j.y,450),q)<2?q:old;
  }
 }
 j.y=height();follow();
}
bool dogRear(const Enemy&e){
 return ((locomotion::angle(h().yaw)-locomotion::angle(e.yaw)+1024)&4095)<2048;
}
void dogEvadeTurn(){
 // pl_mv07 takes the first direction of Spl_esc_dir_tbl[code&15].
 // PS1 8009DD34: 1,2,3 / 2,1,3 / 3,1,2. Hit1 wins on a shared edge.
 using namespace locomotion;
 constexpr int move[]={15,15,14,14,14,14,16,16};
 if(dogs.contains(dogEvadeActor))dogEvadeDirection=angle(direction(h().p,combatant(dogEvadeActor).p));
 int sector=((dogEvadeDirection>>9)+4+(dogEvadeCode==0x81?-2:dogEvadeCode==0x82?2:0))&7;
 dogEvadeMove=move[(sector-(angle(dogEvadeYaw)>>9)-1)&7];
 int yaw=(sector<<9)+2048;
 if(dogEvadeMove==15)yaw+=1024;
 if(dogEvadeMove==16)yaw-=1024;
 dogEvadeYaw=h().yaw=rad(yaw&4095);
 dogProtected=dogEvadeMove==19||dogEvadeMove==20;
 dodge=dogEvadeTicks=action::find({0,-1,dogEvadeMove}).count();
}
void dogEvadeStep(){
 using namespace locomotion;
 auto&j=h();
 auto&seq=action::find({0,-1,dogEvadeMove});
 int k=clamp(dogEvadeTicks-dodge,0,seq.count()-1);
 auto v=seq.at(k).travel-(k?seq.at(k-1).travel:V{});
 if(dogEvadeMove==13){dogEvadeSpeed=max(0,dogEvadeSpeed-40);v={float(dogEvadeSpeed),0,0};}
 auto p=mulQ(bodyYaw(0,dogEvadeYaw),v);
 auto old=j.p;j.yaw=dogEvadeYaw;
 j.p=resolve(0,j.room,j.p,{old.x+p.x,old.z+p.z},j.y).p;
 j.p=avoidBarrel(w,old,j.p,j.y,450);
}
bool dogEvade(Dog&d,Input in,int code){
 d.warning=code;
 if(dogBusy||dogHero==1||dogHero==2||hurt||dodge||grabber>=0||practice.attached>=0||h().hp<21||w.equipped<0)return false;
 bool running=driver.fast||driver.wasRunning&&aim==1;
 if(!running&&(weaponId()<2||aim>=5))return false;
 if(!(in.held&Aim)||!(aim||in.pressed&(Aim|Use)))return false;
 dogEvadeActor=d.index;dogEvadeCode=code;dogEvadeYaw=h().yaw;
 dogEvadeDirection=locomotion::angle(direction(h().p,combatant(d.index).p));
 if(running){
  dogEvadeMove=13;dogEvadeSpeed=max(0,int(driver.e.Spd_x));dogProtected=false;
  dodge=dogEvadeTicks=action::find({0,-1,13}).count();
 }else dogEvadeTurn();
 aim=kick=0;lower=-1;pullTrigger=false;note("dodge");return true;
}
void dogBuddyBite(Dog&d){
 if(!dogBuddy.active||dogBuddy.flinch||dogBuddy.death>=0||d.index<enemyMax||d.hit||d.pending>=0||dogFatal>=0)return;
 auto&e=combatant(d.index);auto&j=dogBuddy;
 int shift=d.re3?1:0;
 int dx=(int(j.p.x)-int(d.jaw.x))>>shift,dz=(int(j.p.z)-int(d.jaw.z))>>shift;
 if(abs(dx)>2048||abs(dz)>2048)return;
 int gap=original::SquareRoot0(dx*dx+dz*dz)<<shift;
 if(gap>=(j.hp>=(d.re3?13:21)?1000:700)||d.air>=1800||(int(-j.y/1800)!=int(-e.y/1800)&&!(d.re3&&d.direct)))return;
 auto&m=assets.dogActor(j.model);
 if(d.re3){
  Mat r[MaxParts];V p[MaxParts];
  locomotion::skeleton(m,dogActorPose(j.model,true),{j.p.x,j.y,j.p.z},j.yaw,r,p);
  if(abs(int(p[1].y)-int(d.jaw.y))>=800&&abs(int(p[11].y)-int(d.jaw.y))>=300)return;
 }
 if(!clearShot<true>(e.room,e.p,e.y-950,j.p,j.y-950))return;
 d.stress=0;d.hit=d.partnerHit=1;
 // RE2 SPL_AUTO.C:3054; RE3 em20.c:2108 calls Pl_life_down only for the main player.
 if(!d.re3)j.hp-=20;
 j.reaction=3+(((locomotion::angle(j.yaw)-locomotion::angle(e.yaw)+1024)&4095)<2048);
 if(j.hp<0){j.death=0;d.target=0;}
 else j.flinch=int(m.clips.at(j.reaction).size());
 note("dog-partner-contact");
}
void dogBite(Dog&d){
 auto&c=d.contact;
 c.frame=frame;c.stage=d.tick-1;c.jaw=d.jaw;c.hp=c.after=h().hp;
 c.limit=c.hp>=(d.re3?13:21)?1000:700;
 c.protectedNow=dogBusy||d.hit||d.pending>=0||hurt||grabber>=0||practice.attached>=0||dogFatal>=0||dodge&&dogProtected;
 c.origin={h().p.x,height(),h().p.z};
 if(c.protectedNow){c.reason=1;return;}
 auto&e=combatant(d.index);auto&j=h();
 // hit_ck_main sees the previously evaluated jaw, before Joint_move.
 int shift=d.re3?1:0;
 int dx=(int(j.p.x)-int(d.jaw.x))>>shift,dz=(int(j.p.z)-int(d.jaw.z))>>shift;
 if(abs(dx)>2048||abs(dz)>2048){c.reason=2;return;}
 int gap=d.biteDistance=original::SquareRoot0(dx*dx+dz*dz)<<shift;
 if(gap>=c.limit){c.reason=3;return;}
 if(d.air>=1800||(int(-height()/1800)!=int(-e.y/1800)&&!(d.re3&&d.direct))){c.reason=4;return;}
 bool low=false;
 auto pose=dogHero?dogActorPose(dogHero):playerPose.pose;
 if(d.re3){
  Mat r[MaxParts];V p[MaxParts];
  locomotion::skeleton(assets.dogActor(dogHero),pose,{j.p.x,height(),j.p.z},j.yaw,r,p);
  d.highGap=abs(int(p[1].y)-int(d.jaw.y));
  d.lowGap=abs(int(p[11].y)-int(d.jaw.y));
  low=d.highGap>=800;
  if(low&&d.lowGap>=300){c.reason=5;return;}
 }
 if(!clearShot<true>(e.room,e.p,e.y-950,j.p,height()-950)){d.blockedFrame=frame;c.reason=6;return;}
 bool rear=dogRear(e);
 int angle=locomotion::delta(locomotion::angle(direction(e.p,j.p))-locomotion::angle(e.yaw));
 int power=d.re3?22:d.variant==2?60:30;
 auto result=biteDamage(false,power,!d.re3);
 c.reason=7;c.after=j.hp;
 d.stress=0;d.hit=1;
 note("damage-"+to_string(power));
 aim=0;pullTrigger=false;fireAge=lower=-1;kick=0;
 bloodAtJoint(assets.dogActor(dogHero),pose,{j.p.x,height(),j.p.z},j.yaw,low?11:1,{0,150,0},0x17d0,2);
 if(result!=BiteResult::Death){
  dogFlinch(e,d.index);
  return;
 }
 dogFatal=d.index;dogPaired=!d.target&&!rear&&(!d.re3||(!low&&angle>=-256&&angle<256));
 if(dogPaired){
  d.hit=2;d.speed=0;j.yaw=wrap(e.yaw+pi);
  defeatAge=0;defeatFrames=INT_MAX;
 }
 pausePage(Screen::GameOver);note("game-over");
}
// On a rebound the shoulder turns through the rear half of a circle
// after translation. Resolve this sweep during recovery, before a
// 40-unit run stride can receive the entire accumulated wall response.
void dogReboundWall(Dog&d){
 if(d.lift.top||d.lift.action!=Lift::Free||d.house||d.airborne)return;
 auto&e=combatant(d.index);
 auto wall=[&](Pt p,int radius){
  return e.room==Hall?locomotion::collision2(p,p,e.room,radius):
   locomotion::collision3(p,p,e.room,e.y,{},radius,d.barred?0xc000:0x4000);
 };
 auto toe=dogFront(e.p,e.yaw);auto hit=wall(toe,600);
 float depth=dist(toe,hit.p);
 if(depth<4||depth>850)return;
 for(float scale:{1.f,.5f,.25f}){
  float t=min(1.f,96.f/depth)*scale;
  Pt root{e.p.x+roundf((hit.p.x-toe.x)*t),e.p.z+roundf((hit.p.z-toe.z)*t)};
  auto q=dogFront(root,e.yaw);
  auto y=locomotion::ground(0,e.room,root,e.y);
  if(abs(y-e.y)>100||dist(wall(q,600).p,q)>=depth||
     dist(wall(root,260).p,root)>max(3.f,dist(wall(e.p,260).p,e.p))||
     dist(avoidBarrel(w,e.p,root,e.y,270),root)>3||
     !practiceFree(root,y,600,d.index,&e.p)||dogCrowds(d,root,e.yaw,y)>=0||
     (abs(y-height())<1200&&dist(q,h().p)<min(1050.f,dist(toe,h().p))))continue;
  d.pack.push.x+=root.x-e.p.x;d.pack.push.z+=root.z-e.p.z;
  e.p=root;e.y=y;d.body=q;d.haveBody=true;break;
 }
}
void dogAirStride(Dog&d){
 if(!d.deflect){dogMove(d,d.speed);return;}
 // Reapply forward thrust only once there is ground under the paws.
 if(!d.airborne){
  Pt v=pointAt({},locomotion::rad(d.deflectHeading),float(d.deflect));
  Pt request=pointAt({},combatant(d.index).yaw,float(d.speed));
  float step=min(1.f,40.f/max(1.f,dist(v,request)));
  v.x+=step*(request.x-v.x);v.z+=step*(request.z-v.z);
  d.deflect=max(1,int(roundf(dist({},v))));
  d.deflectHeading=locomotion::angle(direction({},v));
 }
 dogMove(d,d.deflect,d.deflectHeading-locomotion::angle(combatant(d.index).yaw));
}
void dogJump(Dog&d,Input in){
 using enum Canine;
 auto&e=combatant(d.index);
 auto ground=[&](){dogCue(d.index,d.re3,d.re3?9:10);};
 auto&sp=cast.at(d.index);
 int k=d.tick++;
 if(d.mode==Land){
  bool inFlight=d.airborne;
  dogAirStride(d);
  if(inFlight){if(dogFall(d))ground();}
  else d.speed=max(240,d.speed-64);
  if(!inFlight||d.anim<7)++d.anim;
  dogPose(d,21,d.anim,15);
  if(d.anim+1>=sp.count()){
   e.state=1;d.fix=0;d.noBite=d.entered=false;d.enter(d.house?Circle:Run);
   // A miss on a small support is not progress. A new run can fall
   // inside the attack cone yet launch along the same blocked edge
   // indefinitely. Reacquire the actual heading with the supported
   // turn and backstep before deciding about another attempt.
   if(d.lift.top&&d.lift.action==Lift::Free&&!d.house&&!d.hit){
    auto&target=d.target&&dogBuddy.active?dogBuddy:h();
    if(abs(e.y-target.y)<240&&dist(e.p,target.p)<3600){
     d.lift.retry=true;d.lift.sideTarget=target.p;
     d.lift.clock=0;d.drift=0;
    }
   }
  }
  return;
 }
 if(d.mode==Rebound){
  if(!k){if(!d.house){d.speed/=4;d.blood=4;}d.hit=0;}
  if(d.airborne){
   dogMove(d,d.speed,2048);
   if(dogFall(d))ground();
  }
  if(k<(d.house?4:16))e.yaw=wrap(e.yaw+locomotion::rad(d.house?256:128));
  dogReboundWall(d);
  if(d.airborne&&d.anim>16)d.speed=0;
  else dogPose(d,22,d.anim++,15);
  if(d.anim>=sp.count()){
   constexpr int fixed[]={7,31,15,15,15,15,7,31};
   d.fix=fixed[w.random()&7];e.state=1;d.noBite=false;d.enter(d.house?Circle:Run);
  }
  return;
 }
 if(!k){
  if(d.mode==Entry){practice.actors.at(d.index).hidden=false;d.fire=true;d.released=true;}
  // Jump_set selects 20 before the old 12/13 comparison in both
  // donors. Keep the actual launch heading, independent of the bank.
  d.deflect=0;d.hit=d.blood=0;d.speed=65;d.vy=d.mode==Leap?-280:-320;
  d.noBite=d.mode!=Leap;e.state=4;
 }
 if(k<8){
  dogMove(d,d.speed);
  dogPose(d,20,k,7);
  if(k==7){
   d.speed=280;d.airborne=true;dogCue(d.index,d.re3,3);
   d.bang=!d.noBite;
   if(!d.noBite)dogAlert=true;
  }
  // RC-04. Jill carries the early warning check to both donors.
  // A new R1 after takeoff cannot retroactively cancel the bite.
  if(!d.noBite&&k>=2&&abs(int(-e.y/1800)-int(-height()/1800))<2){
   auto p=locomotion::mulQ(locomotion::transposeM(locomotion::bodyYaw(0,e.yaw)),
                  {h().p.x-d.neckPos.x,0,h().p.z-d.neckPos.z});
   bool same=int(-e.y/1800)==int(-height()/1800);
   if(abs(p.x-(same?1300:1200))<=(same?1200:900)&&abs(p.z)<=1200)dogEvade(d,in,!same?0x80:p.z>0?0x81:0x82);
  }
  return;
 }
 dogAirStride(d);
 dogFall(d);
 if(!d.noBite){dogBite(d);dogBuddyBite(d);}
 if(d.mode==Charge&&(d.walkContact&0x20)){
  d.speed=-(d.speed>>1);d.enter(Rebound);dogPose(d,22,d.anim++,15);return;
 }
 if(d.hit==1){
  dogPose(d,20,k,7);d.enter(Rebound);return;
 }
 if(d.vy<0){dogPose(d,20,k,7);return;}
 if(d.hit==2){d.enter(Pin);return;}
 if(!d.noBite)d.stress+=20;
 d.bang=false;
 d.enter(Land);dogPose(d,21,0,15);
}
void dogDefeatPair(Dog&d){
 using enum Canine;
 auto&e=combatant(d.index);auto&j=h();
 if(d.mode==Leap){dogJump(d,{});return;}
 int k=d.tick++;
 int partner=d.index<enemyMax?d.token:dogPartnerToken(dogHero);
 bool claire=partner==2032100;
 bool re3Pair=partner==32||partner>=3000000;
 auto victim=action::Id{3,partner,0};
 auto&hero=action::find(victim);
 auto&pin=action::find({1,partner,23});
 auto victimPose=[&](int v){
  playerPose.set(assets.dogActor(dogHero),victim,v,31,j.p,j.yaw,j.room,true,re3Pair?0:dogHero);
  if(!re3Pair&&v+2>=102)for(int b:{8,0,9,12})playerPose.pose.polyLevel[b]=0x101030;
  if(re3Pair&&d.index>=enemyMax&&v+1>=98)for(int b:{0,1,2,5})playerPose.pose.polyLevel[b]=0x101030;
 };
 if(d.mode==Pin){
  // Set_base_pos + Null_pos_set. The dog's current counter is one
  // ahead of the victim's. Root translation is expressed in dog space.
  if(k>=12||claire)d.corpse=true;
  if(!k){sound=Hurt1;d.blood=0;if(dogHero)playerPose.pose=dogActorPose(dogHero);}
  else{
   int v=k-1;
   auto rel=hero.at(v).travel-pin.at(k).travel;
   auto world=locomotion::mulQ(locomotion::bodyYaw(0,e.yaw),rel);
   auto p=Pt{e.p.x+world.x,e.p.z+world.z};
   j.p=locomotion::resolve(0,j.room,j.p,p,j.y).p;
   j.y=height();follow();
   if(v+1==(re3Pair?98:102))sound=Death;
  }
  if(k+1==98)d.blood=18;
  if(k+1>=98&&d.blood>=3){
   d.blood-=3;
   dogBlood(d,4);
   for(int i=0;i<2;++i){
    bloodAtJoint(assets.dogActor(dogHero),playerPose.pose,{j.p.x,j.y,j.p.z},j.yaw,8,{0,150,0},0x17d0,2);
    ++d.drops;
   }
  }
  // PLD_CLAIRE falls immediately. Other victims follow after twelve keys.
  if(d.airborne&&(claire||k>=12))dogFall(d);
  victimPose(max(0,k-1));
  dogPose(d,23,k,31,false,partner);
  if(!re3Pair&&k+1>=98)cast.at(d.index).pose.polyLevel[4]=0x101030;
  if(k+1>=pin.count())d.enter(Howl);
  return;
 }
 if(d.mode==Howl&&!k)victimPose(hero.count()-1);
 int move=d.mode==Howl?24:d.mode==HoldHowl?25:14;
 auto&track=action::find({1,partner,move});
 if(d.mode==Howl&&k){
  auto v=track.at(k).travel-track.at(k-1).travel;
  dogMove(d,int(v.x));
 }
 dogPose(d,move,k,31,false,partner);
 if(k+1<track.count())return;
 if(d.mode==Howl){d.loops=2;d.enter(HoldHowl);}
 else if(d.mode==HoldHowl)d.enter(--d.loops?HoldHowl:Feed);
 else defeatFrames=defeatAge+1;
}
bool dogDefeat(){
 if(dogFatal<0)return false;
 auto&d=dogs.at(dogFatal);
 // Finish active traversal before the scripted approach to the body.
 // A crate lift or a gap jump has its own support, not a bite arc.
 auto traversing=[&](Dog&other){
  auto&l=other.lift;
  if(!l.follow&&!l.track()&&l.action!=Lift::Impact&&l.action!=Lift::Coast&&other.path.phase!=DogPath::Flight)return false;
  dogStep(other.index,{});return true;
 };
 if(!dogPaired){
  if(d.stamp!=frame&&d.mode==Canine::Rebound)dogJump(d,{});
  if(defeatAge<defeatFrames)for(auto&[index,other]:dogs){
   if(index==dogFatal||other.stepsThisTick||other.stamp==frame||other.waitingSignal||combatant(index).room!=h().room)continue;
   if(traversing(other))continue;
   if(other.airborne||other.mode==Canine::Land||other.mode==Canine::Rebound)dogJump(other,{});
   else if(other.mode==Canine::Run||other.mode==Canine::Flee)dogBrain(other,false);
  }
  return false;
 }
 if(defeatAge>=defeatFrames)return true;
 // The killing slot ends the regular actor loop. Finish later dogs even
 // when the attacker already advanced on the first frame of the hold.
 if(d.stamp!=frame){
  ++defeatAge;++propAge;
  if(defeatAge>=defeatFrames)return true;
  dogDefeatPair(d);
 }
 for(auto&[index,other]:dogs){
  auto&e=combatant(index);
  if(index==dogFatal||other.stepsThisTick||other.stamp==frame||e.room!=h().room||other.house||other.mode==Canine::Dead)continue;
  if(traversing(other))continue;
  if(e.state==2||e.state==3){dogRecover(other);continue;}
  if(other.airborne||other.mode==Canine::Leap||other.mode==Canine::Land||other.mode==Canine::Rebound){dogJump(other,{});continue;}
  if(other.mode==Canine::Sleep||other.mode==Canine::Eat||other.waitingSignal)continue;
  if(!d.corpse){
   if(other.stamp!=frame)dogBrain(other,false);
   continue;
  }
  if(!other.corpse){
   if(other.mode!=Canine::Approach){other.enter(Canine::Approach);other.tick=int(w.random()&63);}
   other.target=0;
   int heading=dogChase(other,h().p,height(),false);
   int turn=locomotion::delta(heading-locomotion::angle(e.yaw));
   e.yaw=wrap(e.yaw+locomotion::rad(clamp(turn,-16,16)));
   dogMove(other,30);
   int diff=locomotion::delta(locomotion::angle(direction(e.p,h().p))-locomotion::angle(e.yaw));
   if((dist(e.p,h().p)<2500&&diff>=-256&&diff<256)||other.bodyHit){
    other.corpse=true;other.tick=0;
   }
  }
  int move=other.corpse?0:1;
  dogPose(other,move,other.tick++%action::find({1,other.token,move}).count(),15,true);
 }
 return true;
}

// A fallback for a blocked portal or a position outside the guide mesh.
int dogRoute(Dog&d,Pt goal){
 auto&e=combatant(d.index);
 auto heading=direction(e.p,goal);
 if(!d.stuck&&!d.drift)return locomotion::angle(heading);
 // Under sustained wall pressure a lane clear of the root can run
 // straight through the corner at the forward cylinder. Test the same
 // starting point and masks as the actual step before changing sides.
 bool corner=(d.walkContact&0x20)&&!d.lift.top&&d.lift.action==Lift::Free&&
             (d.stuck>=16||d.stuck>=6&&d.pack.pace<96&&d.pack.angular);
 Pt anchor=corner?dogFront(e.p,e.yaw):e.p;
 auto clear=[&](int side){
  Pt prev=anchor;
  for(int n=1;n<=4;++n){
   auto p=pointAt(anchor,heading+locomotion::rad(side),240.f*n);
   auto v=corner&&e.room!=Hall?locomotion::collision3(prev,p,e.room,e.y,{},600,d.barred?0xc000:0x4000):
                               locomotion::resolve(0,e.room,prev,p,e.y,{},600);
   if(dist(v.p,p)>10||(v.flags&0x100)||!practiceFree(p,e.y,600,d.index,&prev))return false;
   prev=p;
  }
  return true;
 };
 if(corner&&d.drift&&clear(d.drift))return locomotion::angle(heading)+d.drift;
 if(clear(0))d.drift=0;
 else{
  int sign=d.drift?d.drift>0?1:-1:(d.index&1?1:-1);
  for(int a:{384,768,1024,1280}){
   if(clear(sign*a)){d.drift=sign*a;break;}
   if(clear(-sign*a)){d.drift=-sign*a;break;}
  }
 }
 return locomotion::angle(heading)+d.drift;
}
// R109 +724. EM20_Init and Oba_pos_update place the contact cylinder
// 500 ahead of the origin. Oba_em_hit_ck separates the two dogs before
// the moving one tests the wall. A glancing hit still sets SCA bit 0x20.
void dogDoorStep(Dog&d,int speed){
 using namespace locomotion;
 auto&e=combatant(d.index);
 auto ahead=[](float yaw){return mulQ(bodyYaw(0,yaw),{500,0,0});};
 auto off=ahead(e.yaw);
 auto delta=mulQ(bodyYaw(0,e.yaw),{float(speed),0,0});
 Pt start{e.p.x+off.x,e.p.z+off.z};
 Pt next{start.x+delta.x,start.z+delta.z};
 Body other{};
 for(int i=0;i<w.enemyCount;++i){
  auto&a=w.enemies[i];
  if(a.room!=e.room||a.type!=32||a.pc!=628||!a.alive()||dogAir(i))continue;
  auto shift=ahead(a.yaw);
  Pt center{a.p.x+shift.x,a.p.z+shift.z};
  // The earlier slot tests against the previous frame of the later slot.
  // Its resting body can be pushed a little even while it remains asleep.
  if(d.walkPhase&&dogs.contains(i)){
   auto mode=dogs.at(i).mode;
   if(mode==Canine::Sleep||mode==Canine::Wake||mode==Canine::Watch){
    Body prev{int(d.walkCenter.x),int(d.walkCenter.z),600};
    auto push=collision3(center,center,a.room,a.y,prev,600,0x4000);
    if((push.flags&0x110)==0x10&&dist(push.p,center)<940){
     center=push.p;a.p={center.x-shift.x,center.z-shift.z};
    }
   }
  }
  other={int(center.x),int(center.z),600};break;
 }
 auto hit=collision3(d.walkPhase?d.walkCenter:start,next,e.room,e.y,other,600,0x4000);
 d.walkContact=hit.flags;
 Pt p{hit.p.x-off.x,hit.p.z-off.z};
 if((hit.flags&0x100)||dist(p,e.p)>940||
    (dist(p,h().p)<1050&&dist(p,h().p)<dist(e.p,h().p))){
  d.walkCenter=start;return;
 }
 d.walkCenter=hit.p;e.p=p;
}
#include "cerberus_contact.h"
#include "cerberus_route.h"
#include "cerberus_climb.h"
#include "cerberus_field.h"
#include "cerberus_pack.h"
void dogBrain(Dog&d,bool shot){
 using enum Canine;
 using namespace locomotion;
 auto&e=combatant(d.index);
 if(d.mode==Approach||d.mode==Run||d.mode==Flee||d.mode==Skid||d.path.phase!=DogPath::Direct)dogAcquire(d);
 auto&j=d.target&&dogBuddy.active?dogBuddy:h();
 int k=d.tick++;
 d.sense=0;d.choice=0;
 if(d.ignoreShot)shot=false;
 float range=dist(e.p,j.p);
 int floor=abs(int(-e.y/1800)-int(-j.y/1800));
 int yaw=angle(e.yaw),target=angle(direction(e.p,j.p)),diff=delta(target-yaw);
 bool closeBy=range<=(driver.fast?5000:3500);
 bool sameFloor=!floor||d.re3&&d.direct;
 auto stepToward=[](int diff,int rate){
  // Goto00_ck returns zero throughout the heading dead zone.
  int error=(diff+rate)&4095;
  return error<2*rate?0:error<2049?rate:-rate;
 };
 auto steer=[&](int goal,int rate){
  int step=stepToward(goal-angle(e.yaw),rate);
  e.yaw=rad(angle(e.yaw)+step);return step;
 };
 auto walk=[&](int speed){
  bool ok=dogMove(d,speed);
  d.stuck=ok&&!(d.walkContact&0x20)?0:d.stuck+1;return ok;
 };
 auto pose=[&](int n,int fade=15,bool look=true){
  int count=action::find({1,d.token,n}).count();
  dogPose(d,n,k%count,fade,look);return k+1>=count;
 };
 // When a single hunter has no stride left along the tangent, turn
 // about the planted forefeet just as in a tight two-dog encounter.
 if(d.pack.againstWall&&!d.pack.group&&d.mode==Run&&d.path.phase==DogPath::Direct&&
    !d.lift.top&&d.lift.action==Lift::Free&&d.bodyHit==-1&&
    (d.walkContact&0x30)==0x30&&abs(diff)>255&&abs(diff)<1800&&
    abs(e.y-j.y)<320&&range<1900&&abs(d.pack.pivot)<16&&
    (d.pack.pace<4||d.pack.pivot*diff>0)&&dogPackPivot(d,j,diff))return;
 if(d.pack.held>=5&&d.pack.group&&d.mode==Run&&d.path.phase<=DogPath::Stair&&
    !d.lift.top&&d.lift.action==Lift::Free&&!d.danger.pending&&
    (abs(j.y-e.y)<320||d.path.phase!=DogPath::Direct||dogStairContact(d,j,range))){
  auto&s=d.pack;
  // Face the target around a planted front when two bodies meet
  // on a continuous incline. Sliding their feet in unison cannot
  // release two adjacent cylinders.
  if(abs(j.y-e.y)>=320&&abs(diff)>160&&abs(s.pivot)<22&&dogPackPivot(d,j,diff))return;
  if(dogPackFreeStep(d,j,diff))return;
  if(s.held==9&&abs(s.pivot)>=22)s.pivot=0;
  if(s.held>=9&&abs(s.pivot)<22&&dogPackPivot(d,j,diff))return;
 }
 if(dogYieldLane(d,j,range))return;
 if(dogPursuit(d,j,range))return;
 if(dogPackHunt(d,j,range))return;
 if(dogPackRun(d,j,range))return;
 if(d.mode==Sleep||d.mode==Eat){
  bool sleeping=d.mode==Sleep;
  if(!k){d.timer=0;d.initial=sleeping?0:int(w.random()&63);}
  int id=sleeping?6:14;
  auto&c=action::find({1,d.token,id});
  int p=(k+d.initial)%c.count();
  if(!sleeping&&p){
   auto v=c.at(p).travel-c.at(p-1).travel;
   dogMove(d,int(v.x));
   if(c.at(p).sequence&(d.re3?0x200:0x20000)){
     dogBlood(d,4);if(!((frame+d.index)&3))dogBlood(d,4,1);
    }
  }
  dogPose(d,id,p,31);
  if(!d.timer&&(closeBy||shot||(sleeping&&dogAlert)||(!sleeping&&d.released))){
   d.sense=closeBy?1:shot?2:sleeping?3:5;
   d.timer=dogWake&&!closeBy?dogPause(true):1;
   if(!closeBy)dogWake=true;
  }
  if(d.timer&&!--d.timer){e.state=1;d.enter(sleeping?Wake:Watch);}
  return;
 }
 e.state=1;
 if(d.mode==Wake){if(pose(8,15,false))d.enter(Watch);return;}
 if(d.mode==Watch){
  if(!k)d.timer=dogPause();
  pose(0,31);if(!--d.timer)d.enter(Approach);return;
 }
 if(d.mode==Wait){
  pose(0);if(k>=59)d.enter(Wander);return;
 }
 if(d.mode==Snarl){
  if(!k&&!d.anim)d.anim=3;
  if(d.anim==3&&!k)d.blood=32;
  if(d.anim==4&&!k)dogCue(d.index,d.re3,4);
  if(pose(d.anim,3)){
   if(d.anim==3){d.anim=4;d.tick=0;}
   else d.enter(Run);
  }
  return;
 }
 if(d.mode==Back){
  if(k<15){d.speed=k<8?50:30;dogMove(d,d.speed,2048);steer(target,64);}
  if(pose(9,3))d.enter(Run);return;
 }
 if(d.mode==Kennel){
  constexpr int bark[]={11,26,11,26,26,26,11,26};
  if(!k&&!d.loops){d.loops=(w.random()&3)+1;d.anim=bark[w.random()&7];}
  if(d.anim==11&&k){
   auto&clip=action::find({1,d.token,11});
   dogMove(d,int(clip.at(k).travel.x-clip.at(k-1).travel.x));
  }
  if(pose(d.anim)){
   if(!--d.loops)d.enter(Circle);
   else{d.anim=bark[w.random()&7];d.tick=0;}
  }
  return;
 }
 if(d.mode==Circle){
  if(!k){d.speed=240;d.timer=dogPause();d.turn=(w.random()&1)?127:-127;if(w.random()&1)d.turn=-d.turn;d.runKey=0;}
  e.yaw=rad(yaw+d.turn);
  if(d.timer)--d.timer;
  else if(d.turn&&abs(delta(angle(e.yaw)-2048))<=128){
   if((0x1B68>>(w.random()&15))&1)d.enter(Charge);
   else d.turn=0;
  }
  walk(d.speed);
  dogRunPose(d,d.turn);
  if((d.walkContact&0x20)&&!d.turn){d.loops=0;d.enter(Kennel);}
  return;
 }
 if(d.mode==Wander){
  if(d.lift.calm){
   if(range<6200||shot){d.lift.calm=false;d.enter(Run);return;}
   walk(30);pose(1,7,false);
   if(d.stuck>=3){e.yaw=wrap(e.yaw+rad(64));d.stuck=0;}
   return;
  }
  bool staging=d.returnWalk&&!beforePractice&&!beforeTravel;
  bool wall=(d.walkContact&0x60)==0x20,found=false;
  int phase=d.walkPhase;
  d.speed=d.re3&&(d.walkContact&0x40)?48:30;
  if(phase==3){
   found=dogRequest(d,j.p,j.y,true);d.aimPoint=d.walkGoal;
   steer(angle(direction(e.p,d.walkGoal)),16);
  }
  if(staging)dogDoorStep(d,phase==1||phase==3?d.speed:0);
  else if(phase==1||phase==3)walk(d.speed);
  if(!phase)d.walkPhase=1;
  else if(phase==1&&wall){
   d.walkPhase=w.random()&31?3:2;
   d.walkArea=int(w.random()%DogGuide(e.room).count);
   if(d.walkPhase==2)d.timer=90;
  }else if(phase==2&&!--d.timer)d.walkPhase=3;
  else if(phase==3&&wall)d.walkPhase=1;
  pose(d.walkPhase==2?0:1);
  bool direct=d.variant==1&&!d.re3;
  if(direct?sameFloor:floor<(d.re3?2:1)||d.re3&&d.direct){
   d.sense=range<4000?1:!direct&&found?4:dogAlert?3:shot?2:0;
   if(d.sense){d.choice=(direct||d.sense==2)?2:1;d.enter(d.choice==2?Run:Approach);}
  }
  return;
 }
 // Integer floor IDs change on the last tread. Do not lose a live
 // pursuit while stepping from the incline onto the same landing.
 bool landing=d.mode==Run&&abs(e.y-j.y)<=320&&floor&&dogSlopeAt(e.room,e.p,e.y);
 if(floor>=(d.re3?2:1)&&!(d.re3&&d.direct)&&!landing&&!dogStairContact(d,j,range)){
  dogAlert=false;d.enter(Wait);pose(0);return;
 }
 if(d.mode==Approach){
  constexpr int side[]={1024,0,-512,0,-1024,0,512,0};
  if(!k){d.offset=side[w.random()&7];d.heading=side[w.random()&7];d.timer=0;}
  Pt goal={j.p.x+d.offset,j.p.z+d.heading};
  int facing=dogChase(d,goal,j.y,false);
  steer(facing,16);d.speed=30;
  if(d.returnWalk&&!beforePractice&&!beforeTravel)dogDoorStep(d,d.speed);
  else walk(d.speed);
  pose(1);
  bool aligned=!stepToward(target-angle(e.yaw),128);
  if(range<3000)++d.timer;else if(d.timer)--d.timer;
  if((range<3000||aligned)&&driver.stepping)d.timer+=20;
  if(d.timer>64||shot||dogAlert){d.sense=d.timer>64?6:shot?2:3;d.choice=2;d.enter(Run);}
  else if(range>600&&range<3000&&aligned&&sameFloor&&clearShot(e.room,e.p,e.y-950,j.p,j.y-950)&&dogPackAttack(d,j)){d.choice=3;d.enter(Leap);}
  return;
 }
 if(d.mode==Flee){
  if(!k){
   d.walkArea=int(w.random()%DogGuide(e.room).count);
   d.timer=dogPause()+30;d.stress+=300;
  }
  dogRequest(d,j.p,j.y,true);
  d.aimPoint=d.walkGoal;
  int dir=steer(angle(direction(e.p,d.walkGoal)),d.turn);
  Pt from=e.p;
  walk(d.speed);
  if(dogFatal>=0&&!dir&&dist(from,e.p)<1)pose(0,7);
  else dogRunPose(d,dir);
  if(!--d.timer){d.fix=0;d.enter(Run);}return;
 }
 if(d.mode==Skid){
  if(!k){d.offset=0;d.skidding=false;}
  // A short continuous incline can cross a navigation area. Once
  // the target is accessible, face it throughout the skid and run.
  int aim=dogStairContact(d,j,range)?target:dogChase(d,j.p,j.y,false);
  int dir=stepToward(aim-yaw,96);
  dogMove(d,d.speed,-d.offset);
  d.speed=d.skidding?min(d.speed+6,240):max(d.speed-6,10);
  if(d.speed<=10)d.skidding=true;
  e.yaw=rad(yaw+dir);d.offset+=dir;
  dogRunPose(d,dir);
  if(!dir||abs(d.offset)>=2048){d.mode=Run;d.tick=1;}
  return;
 }
 if(!k){
  constexpr int packTurn[]={32,64,48,64};
  bool pack=false;
  for(auto&[other,b]:dogs)if(other!=d.index&&combatant(other).room==e.room&&!b.waitingSignal)pack=true;
  d.turn=pack?packTurn[w.random()&3]:d.re3?108:96;
  d.runKey=0;d.noBite=false;d.stuck=0;
  dogRunPose(d,0);return;
 }
 // Base acceleration on the step that actually cleared the shoulder.
 // A corner can reject several moves without consuming forward travel.
 if(d.pack.group&&(d.walkContact&0x30)&&d.lift.action==Lift::Free&&!d.lift.top)
  d.speed=min(d.speed,d.pack.pace);
 d.speed=min(240,d.speed+40);
 int dir=0;bool spin=false;
 if(d.fix)--d.fix;
 else{
  // Support alignment may already have turned the actor on this tick.
  // Steer from that heading, never from the stale pre-navigation yaw.
  yaw=angle(e.yaw);
  int goal=dogStairContact(d,j,range)?target:dogChase(d,j.p,j.y,true);
  dir=stepToward(goal-yaw,d.turn);
  // The unstick nudge is one turn. Reapplying it in the heading dead
  // zone fights the approach steering each time it returns to centre.
  if(d.stuck>=16&&!dir&&(d.re3||d.stuck==16)){
   dir=d.turn;if(d.re3){spin=true;d.stuck=0;}
  }
  if(d.stuck>=16&&(d.walkContact&0x20)&&dir*d.pack.angular<0&&
     d.lift.action==Lift::Free&&!d.lift.top){
   dir=clamp(delta(goal-yaw),-d.turn/2,d.turn/2);
  }
  e.yaw=rad(yaw+dir);
 }
 walk(d.speed);
 if(d.pack.group&&(d.walkContact&0x10)&&d.lift.action==Lift::Free&&!d.lift.top&&
    d.speed>40&&dist(d.pack.previous,e.p)<1&&d.pack.pace>20){
  // A turn touching a moving actor can accept the previous short
  // stride but reject acceleration. Re-probe instead of stopping and
  // charging back into the same obstruction on alternate ticks.
  if(dogMove(d,40)||dist(d.pack.previous,e.p)>1){
   d.speed=40;if(!(d.walkContact&0x20))d.stuck=0;
  }
 }
 if(!d.re3&&(d.walkContact&0x20))d.fix=0;
 dogRunPose(d,dir);
 if(dogFatal>=0){d.choice=8;d.enter(Flee);return;}
 if(range<4000&&(((!floor||d.re3&&d.direct)&&clearShot(e.room,e.p,e.y-950,j.p,j.y-950))||
                  dogStairContact(d,j,range))){
  bool facing=!stepToward(angle(direction(e.p,j.p))-angle(e.yaw),256);
  if(!facing||(d.target?dogBuddy.flinch:hurt)){d.stress+=10;if(facing)spin=true;}
  else if(j.hp<(d.re3?13:21)&&((angle(j.yaw)-angle(e.yaw)+1024)&4095)<2048&&d.stress<600){d.stress+=10;d.choice=8;d.enter(Flee);return;}
  else if(dogPackAttack(d,j)){d.choice=3;d.enter(Leap);return;}
 }
 if(d.stress>450){if(j.hp>(d.re3?12:20))d.stress=0;spin=true;}
 if(spin){d.choice=4;d.skidding=false;d.offset=0;d.enter(Skid);}
}
// During a live player action only continue the dogs. If another actor
// started a hold inside an enemy loop, resume after that actor's slot.
// Story slots precede practice actors and both are in ascending order.
void dogPartnerClock(){
 if(dogBuddy.active){
  if(dogBuddy.flinch)--dogBuddy.flinch;
  if(dogBuddy.death>=0)++dogBuddy.death;
 }
}
void dogContinue(Input in,int action,int first=0){
 if(page!=Screen::Play||scene()||fade||waiting||dogFatal>=0)return;
 dogBusy=action;
 for(int i=first;i<w.enemyCount;i++){
  auto&e=w.enemies[i];
  if(e.type!=32||e.room!=h().room||e.state==9||e.state==7)continue;
  ++e.age;
  if(!dogRush(e))dogStep(i,in);
 }
 if(!beforePractice)return;
 for(auto&[index,a]:practice.actors){
  if(index<first||a.spec().ai!=32)continue;
  if(a.invulnerable)--a.invulnerable;
  ++a.body.age;
  dogStep(index,in);
 }
}
void dogStep(int index,Input in){
 using enum Canine;
 auto&e=combatant(index);
 if(!dogs.contains(index)){
  if(!e.alive()){
   auto&dead=dogInit(index,Dead);
   dead.pool=90; // A restored corpse already settled before the room load.
   dogPose(dead,18,action::find({1,dead.token,18}).count()-1,0);return;
  }
  dogInit(index,e.room==0x109&&e.slot==1&&e.state==0?Sleep:Run);
 }
 auto&d=dogs.at(index);
 ++d.stepsThisTick;
 dogPackStart(d);
 d.lift.pursuing=false;
 dogActiveStep(d,in);
 dogLiftTurn(d);
 dogPackEnd(d);
 auto&s=d.pack;
 s.angular=locomotion::delta(locomotion::angle(e.yaw)-locomotion::angle(s.previousYaw));
 s.shift={e.p.x-s.previous.x,e.p.z-s.previous.z};
 s.pace=min(240,int(dist(e.p,s.previous)));
 dogLiftProgress(d);
}
void dogActiveStep(Dog&d,Input in){
 using enum Canine;
 auto&e=combatant(d.index);
 bool shot=shotCount!=d.lastShot;d.lastShot=shotCount;
 if(d.pending>=0){
  if(d.pending==frame){
   // The collision changes the damage routine first. Its 17/1 is
   // evaluated on the next step (PS1 Leon 211 slot 2, t147613..615).
   if(d.mode==Land){
    int state=e.state;dogJump(d,in);e.state=state;
   }
   return;
  }
  dogKnock(d);
 }
 if(d.waitingSignal)return;
 if(d.lift.follow){dogLiftDepart(d);return;}
 // On up[35] both hind feet have joined the forefeet. Continue into
 // the normal brain on the very next simulated step. A shot arriving
 // at this boundary, a coast and a fall still have priority.
 if(d.lift.action==Lift::Up&&d.lift.key>=35&&d.lift.top){
  dogLiftStop(d);d.path.align=true;d.tick=1;d.runKey=7;d.lift.leavingTop=true;
 }else if(d.lift.track()){dogLiftMotion(d);return;}
 if(d.lift.action==Lift::Impact||d.lift.action==Lift::Coast){dogLiftSlide(d);return;}
 if(d.mode==Hit||d.mode==Down||d.mode==Rise||d.mode==Quick||d.mode==Dead){dogRecover(d);return;}
 if(d.path.phase==DogPath::Flight){dogTransit(d);return;}
 if(d.mode==Leap||d.mode==Rush||d.mode==Charge||d.mode==Entry||d.mode==Land||d.mode==Rebound){dogJump(d,in);return;}
 dogBrain(d,shot);
}
