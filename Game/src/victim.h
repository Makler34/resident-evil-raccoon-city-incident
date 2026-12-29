// RE3 SLUS-00923 R102 P7..10. Inspection has its own lifecycle, independent of pickups.
// The temporary reach/rise states already lock doors, menus, travel and weapon changes.
static constexpr int victimSteps=24,alleyTurn=13;
bool examiningVictim=false;
int alleyFocus=-1,alleyLookTimer=0;

V alleyHead(int index)const{
 const auto&e=w.enemies[index];
 const auto&sp=cast.at(index);
 Mat rot[MaxParts];V pos[MaxParts];
 locomotion::skeleton(assets.models.at(sp.token),sp.pose,{e.p.x,e.y,e.p.z},e.yaw,rot,pos);
 return pos[1];
}
// Pl_neck: retain the previous focus between searches, even when the
// standing neighbour has just fallen. In R102 he is the only candidate.
// The woman's 4004 pose cannot attract this ordinary look.
void alleyLook(){
 auto&look=driver.look;
 if(beforePractice||!w.flags[3][74])return;
 if(alleyLookTimer<=0){
  int prior=alleyFocus;alleyFocus=-1;alleyLookTimer=0x2d;
  for(int i=0;i<w.enemyCount;i++){
   const auto&e=w.enemies[i];
   if(e.room!=0x102||e.slot!=1||e.pc!=270||e.state==9||!cast.contains(i))continue;
   if(!e.alive()&&prior!=i)continue;
   int angle=locomotion::delta(locomotion::angle(direction(h().p,e.p))-locomotion::angle(h().yaw));
   if(abs(angle)>1500||dist(h().p,e.p)>=7000)continue;
   Mat rot[MaxParts];V pos[MaxParts];
   locomotion::skeleton(assets.actor(),playerPose.pose,{h().p.x,height(),h().p.z},h().yaw,rot,pos);
   V to=alleyHead(i);
   if(clearShot(0x102,{pos[1].x,pos[1].z},pos[1].y,{to.x,to.z},to.y))alleyFocus=i;
   break;
  }
 }else --alleyLookTimer;
 // Pl_mv05 sets Neck_flg |= 0x12 through the weapon pose. Keep the
 // selected actor but let the offsets settle while aiming or lowering.
 bool gunPose=w.equipped>=0&&(aim||kick||(fireAge>=0&&fireWeapon==weaponId())||lower>=0);
 look.active=!gunPose&&alleyFocus>=0&&alleyFocus<w.enemyCount&&cast.contains(alleyFocus)&&
             w.enemies[alleyFocus].state!=9;
 if(look.active)look.point=alleyHead(alleyFocus);
}

// P10 +376. The static body's neck is the target of Plc_neck(5,3).
// Sample the previous head position, as in Driver::update. Never advance
// the pose from the paint handler or while the message is open.
void victimPose(int key,bool reverse,int target=-1){
 auto&j=h();
 auto&look=driver.look;
 Mat rot[MaxParts];V pos[MaxParts];
 if(target>=0){
  if(!cast.contains(target))animateEnemy(target);
  look.point=alleyHead(target);look.active=true;
 }
 locomotion::skeleton(assets.actor(),playerPose.pose,{j.p.x,height(),j.p.z},j.yaw,rot,pos);
 // PL00 move 5 includes a small forward step, then the reverse on return.
 // SLUS-00923 t54691..54737 keys 0..23, t54841..54887 keys 24..1.
 constexpr action::Id id{0,-1,5};
 const auto&track=action::find(id);
 V d=track.at(key).travel-track.at(key+(reverse?1:-1)).travel;
 if(d.x||d.z){
  V step=locomotion::mulQ(locomotion::bodyYaw(0,j.yaw),d);
  Pt q{j.p.x+step.x,j.p.z+step.z};
  j.p=locomotion::resolve(0,j.room,j.p,q,j.y).p;
  j.y=height();
 }
 // Both Plc_motion commands restart Hokan at 7/8, including key
 // 23 -> 24 on reversal within the same clip. Keep the prior joint pose.
 if((!reverse&&key==0)||(reverse&&key==victimSteps))playerPose.id={};
 playerPose.set(assets.actor(),id,key,7,j.p,j.yaw,j.room,true);
 look.apply(playerPose.pose,pos[1],locomotion::angle(j.yaw),40,40);
}

bool inspectVictim(){
 if(h().room!=0x102||!w.flags[3][74]||!w.flags[5][113]||!hitAt(w,226))return false;
 for(int i=0;i<w.enemyCount;i++){
  const auto&e=w.enemies[i];
  if(e.room!=0x102||!e.streetWoman()||e.state==9)continue;
  // RDT +0xB40, message 2. Original text, like the other field inspections.
  static const vector<wstring> line{L"She's dead..."};
  inspection=&line;detailPage=0;examiningVictim=true;w.flags[2][7]=1;
  reach=victimSteps;aim=kick=timer=0;fireAge=lower=-1;
  victimPose(0,false,i);note("victim-examine");return true;
 }
 return false;
}
void finishVictim(){
 // Plc_ret starts a fresh idle on this tick. Preserve the final moving
 // pose and ease the neck back at normal speed (96/64).
 auto look=driver.look;
 alleyFocus=-1;alleyLookTimer=0;
 driver.start(0,h(),assets.actor(),weaponId());
 driver.pose=playerPose.pose;driver.look=look;driver.look.active=false;
 driver.update(assets.actor(),0,h(),Input{},false,false,{},weaponId());
}
void victimStep(){
 if(reach>0){
  if(--reach)victimPose(victimSteps-reach,false);
  else{page=Screen::Inspection;note("victim-message");}
 }else if(rise>0){
  if(--rise)victimPose(rise,true);
  else{
   examiningVictim=false;inspection=nullptr;w.flags[2][7]=0;
   finishVictim();note("victim-return");
  }
 }
}
void dismissVictim(){
 // Close without consuming the item menu's selection or playing its pickup effects.
 page=Screen::Play;rise=victimSteps;carriedActions|=Use|OK|Cancel|MapKey|Menu;
 victimPose(rise,true);note("victim-rise");
}

// Slot 1 is the distinct EM10 standing beside her. SLUS-00923 t54193:
// with the player approaching from behind it turns in move 26 before pursuing.
bool alleyApproach(Enemy&e){
 if(e.room!=0x102||e.pc!=270||e.type!=16||!e.alive())return false;
 if(e.state==0&&e.delay>0){
  float d=dist(e.p,h().p);
  if(d>=5000||!visible(e))return false;
  int delta=abs(locomotion::delta(locomotion::angle(direction(e.p,h().p))-locomotion::angle(e.yaw)));
  if(delta<0x400)e.delay=0;
  else if(d<2000&&delta>=0x514&&!hurt&&!hanare){
   e.state=alleyTurn;e.delay=0;e.age=1;
  }
 }
 if(e.state!=alleyTurn)return false;
 if(e.age>action::find({2,16,26}).count()){
  e.state=1;e.age=0;return false;
 }
 int yaw=locomotion::angle(e.yaw);
 int turn=locomotion::delta(locomotion::angle(direction(e.p,h().p))-yaw);
 e.yaw=locomotion::rad((yaw+clamp(turn,-0xd4,0xd4))&4095);
 Pt q=pointAt(e.p,e.yaw,30);
 auto next=locomotion::resolve(0,e.room,e.p,q,e.y,{},410).p;
 if(dist(e.p,next)<100&&dist(next,h().p)>740)e.p=next;
 return true;
}
