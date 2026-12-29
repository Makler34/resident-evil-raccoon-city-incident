// Runtime actor animation. Update once for each game step even when no
// picture is requested. The View simply consumes the already decoded pose.
void resetActors(){
 alleyFocus=-1;alleyLookTimer=0;
 settled.clear();dogSweeps.clear();playerSweep.tick=-1;
 dogs.clear();dogSounds.clear();dogFatal=-1;dogStagger=0;dogAlert=dogWake=false;
 dogEvadeMove=dogEvadeTicks=dogReactionTime=0;dogProtected=false;
 cast.clear();scripted.clear();playerPose={};injuries={};entryState[0]={};entryState[1]={};
 driver.start(0,h(),assets.actor(),weaponId());
 playerPose.id=driver.current;playerPose.pose=driver.pose;
}
// EM2D Hand_display. Root plus one hand of seven bones. The far hands
// in the window are hidden until their script activates them.
U handMask(int slot,int tick)const{
 constexpr int start[]={0,6446,6516,6542,6544,6532};
 if(slot<9||slot>13||tick<start[slot-8])return 1;
 return slot==9||slot==11?0x7f01u:0xffu;
}
void animateScene(){
 if(story==Story::Open&&sceneTick<3876)return;
 if(story==Story::BarAttack||story==Story::BarTalk){
  if(lastBarView==barView()&&!scripted.empty())return;
  lastBarView=barView();barFanAge=propAge;
 }
 // Cut 10 appears two animation steps after the corresponding EDD keys.
 // Stop advancing only the picture at the cut request, not the actors.
 if(story==Story::Open&&sceneTick>=4458&&sceneTick<=4728){
  pendingPoses[0].swap(pendingPoses[1]);
  pendingPoses[1]=scripted;
 }
 // R108+1536 sets STOP 2.2 while the fuse burns. Preserve this play's
 // current survivors and poses, including the no-explosion branch.
 if(story==Story::Fire){
  scripted[-1]=playerPose;
  for(int i=0;i<w.enemyCount;i++){
   auto&e=w.enemies[i];
   if(e.room==h().room&&e.state!=9&&cast.contains(i))scripted[e.slot]=cast.at(i);
  }
  return;
 }
 const int branch=lateChoice?2:1,key=(lateChoice?59944:59858)+(sceneTick-59328);
 const int cueTick=story==Story::Open?sceneTick:poseTick();
 const auto&cue=story==Story::RunIn?dataSet.escape.at({branch,key}):dataSet.cues.at({sequence,cueTick});
 auto shot=dataSet.at(sequence,cueTick);
 for(auto&[slot,c]:cue){
  if(!c.show||!shot.actors.contains(slot)){scripted.erase(slot);continue;}
  auto&a=shot.actors.at(slot);int token=actorModel(a.type);
  if(story==Story::RunIn&&slot==-1){
   a.p={h().p.x,h().y,h().p.z};a.yaw=h().yaw;
  }
  if(slot>=0)for(int i=0;i<w.enemyCount;i++){
   auto&e=w.enemies[i];
   if(e.room==shot.room&&e.slot==slot&&e.type==a.type){token=enemyModel(e);break;}
  }
  if(token<0)continue;
  auto&m=assets.models.at(token);
  auto&sp=scripted[slot];sp.token=token;sp.pitch=c.pitch;sp.roll=c.roll;
  if(a.type==45)sp.pose.show=handMask(slot,sceneTick);
  const int span=c.hokan<1?0:c.hokan<4?3:c.hokan<8?7:c.hokan<16?15:31;
  sp.set(m,c.id,c.frame,span,{a.p.x,a.p.z},a.yaw,shot.room,slot==-1||action::find(c.id).split);
 }
}
void animatePlayer(){
 auto&j=h();
 auto apply=[&](action::Id id,int k,int fade=7){
  playerPose.set(assets.actor(),id,k,fade,j.p,j.yaw,j.room,true);
 };
 if(examiningVictim)return; // P10 advances the full body and the gaze together in victimPose.
 if(reach||rise||(page==Screen::Pickup&&lowPickup())){
  auto id=action::Id{0,-1,5};int n=action::find(id).count();
  apply(id,reach?n-reach:rise?rise-1:n-1);return;
 }
 if(dogStagger&&hurt){
  action::Id id{0,-1,dogStagger};apply(id,clamp(dogReactionTime-hurt,0,action::find(id).count()-1),3);return;
 }
 if(hurt>3){apply({0,-1,4},23-hurt,3);return;}
 if(dodge){apply({0,-1,dogEvadeMove?dogEvadeMove:14},(dogEvadeMove?dogEvadeTicks:14)-dodge,3);return;}
 if(reloadTick){apply({0,100+reloadWeapon,7},reloadTick-1);return;}
 if(lower>=0&&w.equipped>=0&&fireAge<0&&!driver.mode){
  int bank=100+weaponId();
  if(lower==action::find({0,bank,0}).count())apply({0,bank,2},0,7);
  else apply({0,bank,0},lower,7);
  return;
 }
 if((aim||kick||fireAge>=0&&fireWeapon==weaponId()&&!driver.fast)&&w.equipped>=0){
  int bank=100+weaponId(),n=action::find({0,bank,0}).count();
  if(fireAge>=0&&fireWeapon==weaponId())apply({0,bank,1+2*firedAngle},fireAge,3);
  else if(aim<=n)apply({0,bank,0},aim-1);
  else apply({0,bank,2+2*gunAngle},0,7);
  return;
 }
 if(driver.pose.ready){
  playerPose.id=driver.current;playerPose.frame=driver.counter;playerPose.pose=driver.pose;
  playerPose.blend=0;
 }
}
// Item_box_entrance leaves the idle movement running for 35 updates,
// from the first rotation through roll -902. Inventory then holds it.
// No movement or collisions are advanced during this interaction.
void animateBox(){
 if(boxLift>=35)return;
 const auto&idle=action::find(driver.current);
 int key=driver.e.Move_cnt%idle.count();
 auto&blend=driver.e.Hokan_flg;
 locomotion::blendPose(driver.pose,assets.actor(),idle.at(key),0,driver.clip,blend,false,h().p,h().yaw,h().room);
 if(blend)--blend;
 driver.counter=key;
 driver.e.Move_cnt=(key+1)%idle.count();
 animatePlayer();
}
// Em10_die05 is selected only at the killing hit, never by a generic
// "lying" state. A short breathing track loops through the last blend
// step; the late fall stops at the last key without an extra update.
static constexpr int finishKey(int move,int step,int count){
 return move==1?min(30+step,count-1):min(step,30)%count;
}
bool animateRiseDeath(int i,Enemy&e,Performer&sp,const Model&m){
 int move=injuries[i].finishMove;
 if(!move||e.state!=3)return false;
 if(e.age<2)return true; // the shot update still shows the rising key
 action::Id id{2,e.type,move};
 int key=finishKey(move,e.age-2,action::find(id).count());
 if(sp.state!=3||sp.id!=id||sp.frame!=key){
  sp.state=3;
  sp.set(m,id,key,31,e.p,e.yaw,e.room);
 }
 return true;
}
void animateEnemy(int i){
 auto&e=w.enemies[i];
 if(e.room!=h().room||e.state==9||i==grabber||injuries[i].poseTick==frame)return;
 if(e.room==0x104&&bradRun>=0&&(!bradRun||e.type==83))return;
 int token=enemyModel(e);if(token<0)return;
 auto&m=assets.models.at(token);
 auto&sp=cast[i];sp.token=token;sp.pitch=sp.roll=0;
 if(e.type==32&&dogs.contains(i)&&sp.pose.ready)return;
 if(animateDog(e,sp,m))return;
 if(e.room==0x102&&e.pc==270&&e.state==alleyTurn){
  sp.state=e.state;sp.set(m,{2,16,26},e.age-1,15,e.p,e.yaw,e.room);return;
 }
 if(e.room==0x102&&e.streetWoman()){
  // Em16 / Em10_mv07: type 4004 stays in move 24, key 0.
  // The R102 style sets the second polygon colour on nine parts (em16.c:404).
  if(!sp.pose.ready||sp.state!=e.state){
   sp.state=e.state;
   sp.set(m,{2,28,24},0,0,e.p,e.yaw,e.room);
   for(int part:{0,1,2,3,4,5,6,7,9})sp.pose.polyLevel[part]=0x101020;
  }
  return;
 }
 if(e.type==45)sp.pose.show=1;
 if(e.room==0x107&&barTick&&(i==barPartner||i==barActor&&e.state==0))return;
 if(entryWalker(e)&&e.alive()&&(e.state==1||e.state==8)){walkEntry(e,sp,m);return;}
 action::Id id{1,e.type,0};int k=0,fade=7;bool loop=true;
 if(e.room==0x108&&e.alive()&&e.state<=1&&barricadeAge>=0&&e.age>0&&e.age<=115){
  // Falling gate, proc21. Only actors follow the authored motions here.
  // Player movement, attacks, damage and avoidance continue independently.
  const auto&c=dataSet.cues.at({13,53160+2*(e.age-1)}).at(e.slot);
  sp.pitch=c.pitch;sp.roll=c.roll;sp.state=e.state;
  sp.set(m,c.id,c.frame,0,e.p,e.yaw,e.room);return;
 }
 if(e.type>=16&&e.type<32){
  // Em10_mv00, mv01 and mv02 use different EDD/EMR pairs. Walking
  // numbers 0..2 become 3..5 near the player. Maintain a per-actor
  // phase and variation, without spending a gameplay random draw.
  unsigned seed=(unsigned(e.pc)*2654435761u)^(unsigned(e.slot)*2246822519u);
  int style=int(seed%3),close=int((seed>>8)%3);
  id.family=2;fade=31;
  if(!e.alive()){
   if(animateRiseDeath(i,e,sp,m))return;
   id.move=seed&1?3:1;k=id.move==3?10:0;fade=15;loop=false;
   if(e.room==0x107&&w.flags[5][98]){id.move=3;k=10;}
   if(crawler(e)&&(e.phase&128)){id.move=24;k=0;fade=7;}
   if(e.room==0x108&&e.slot>=0&&e.slot<8&&(blastHit&(1u<<e.slot))){
    // Em10_die04 starts at c15, the crawler's die01 starts at c0.
    if(e.age<=1&&sp.pose.ready)return;
    id.move=e.slot==5||e.slot==6?8:(e.phase&64)?3:1;k=id.move==8?0:15;
   }
   // A previous visit has already played the fall. R107 P22 leaves
   // Move_no=23 selected but pNow_seq still points to EMD2 3:59.
   if(!sp.pose.ready||(e.room==0x107&&w.flags[5][98]&&!barTick)){
    sp.state=e.state;sp.blend=0;
    sp.set(m,id,action::find(id).count()-1,0,e.p,e.yaw,e.room);return;
   }
  }else if(prone(e)){
   int variant=e.state-10;int fall=variant?3:1,up=9+variant;
   int upFrames=action::find({2,e.type,up}).count(),start=10+5*variant;
   int end=action::find({2,e.type,fall}).count()-start;
   loop=false;fade=15;
   if(e.delay<upFrames){id.move=up;k=upFrames-1-e.delay;}
   else if(e.age<end+3||(e.phase&24)){id.move=fall;k=start+max(0,e.age-3);}
   else{id.move=24-variant;k=(e.age-end-3)%action::find({2,e.type,id.move}).count();}
  }else if(e.room==0x108&&(e.slot==5||e.slot==6)&&e.state<=1){
   id.move=6;sp.roll=w.flags[3][37]?-34:-1024;
  }else if(e.room==0x108&&(e.slot==3||e.slot==4)&&e.state==0&&!w.flags[3][37]){
   id.move=19;
  }else if(e.room==0x103&&e.slot==1&&e.state==8){
   id={4,(0x103<<16)|0xfc,0};k=10+(carAge<0?0:min(34,doorMotionAge()));fade=5;loop=false;
  }else if(e.room==0x103&&(i==car.woman||streetGuided(e))){
   const auto pose=i==car.woman?streetWomanPose(car.ambushAge):streetWalkerPose(e.slot,car.ambushAge,car.idleKey);
   // Pose and root travel advance together through grabs, and pause in menus.
   if(sp.pose.ready&&sp.state==e.state&&sp.id==pose.id&&sp.frame==pose.key)return;
   if(e.slot==4&&car.ambushAge==100)sp.id={}; // restart the same idle track with Hokan 31
   sp.state=e.state;
   sp.set(m,pose.id,pose.key,pose.fade,e.p,e.yaw,e.room);return;
  }else if(e.room==0x103&&(e.state==7||e.state==8)&&enemyData(e).initial){
   id.move=10;k=enemyData(e).initial+e.age;fade=0;loop=false;
  }else if(e.state==2){
   id.move=cosf(direction(e.p,h().p)-e.yaw)>=0?5:4;fade=3;loop=false;
  }else if(thrown(e)){
   // Both grapple and enemies increment age before consuming a key.
   const int n=e.age-1;
   const int fall=action::find({2,e.type,3}).count()-20;
   const int up=action::find({2,e.type,10}).count();
   fade=15;loop=false;
   if(e.delay<up){id.move=10;k=up-1-e.delay;}
   else if(n<fall||(e.phase&24)){id.move=3;k=20+n;}
   else{id.move=23;k=(n-fall)%action::find({2,e.type,23}).count();}
  }else if(e.state==12){
   id.move=14;k=22+(e.age-1);loop=false;
  }else if(e.state==1){
   id.family=1;id.move=dist(e.p,h().p)<4000?3+close:style;
   k=int((seed>>16)&31);
  }else k=e.room==0x10d&&e.slot==3?18:int((seed>>16)&15)*2;
 }else if(e.type==52){
  if(!e.alive()){id.move=23;loop=false;}
  else if(e.state==4){id.move=e.age<50?21:22;loop=false;}
  else if(e.state==5){id.move=7;loop=false;}
  else if(e.state==2){id.move=19;loop=false;}
  else if(e.state==1)id.move=e.age<44&&page!=Screen::Choice?6:1;
 }else if(e.type==32){
  id.move=e.alive()?2:18;loop=e.alive();
  if(!loop)k=action::find(id).count()-1;
 }else if(e.type>=83&&e.type<=89){
  id.family=2;id.move=e.type==88?1:e.state==1?0:2;
  if(e.type==88){id.family=1;loop=false;k=action::find(id).count()-1;}
 }
 auto&track=action::find(id);
 if(id==sp.id&&sp.state==e.state&&e.age!=0&&!thrown(e)&&e.state!=8&&e.state!=12&&!prone(e)){
  k=sp.frame+1;if(loop)k%=track.count();
 }
 // At the end of the blend Em10_mv06 anchors the foot on successive
 // falling keys. The two prone waiting clips have no root travel.
 bool plant=frontWalker(e)&&prone(e)&&(id.move==1||id.move==3)&&id==sp.id&&
   sp.blend<=1&&k==sp.frame+1&&k<track.count()&&m.bones.size()==11;
 V oldFoot=plant?plantedPoint(e,m,sp.pose):V{};
 sp.state=e.state;
 sp.set(m,id,k,fade,e.p,e.yaw,e.room);
 if(plant)injuryTravel(e,oldFoot-plantedPoint(e,m,sp.pose),400);
}
void animateChoice(){
 const auto&cues=choiceTick?dataSet.escape.at({0,59328+2*choiceTick}):dataSet.cues.at({16,59328});
 for(auto&[slot,c]:cues){
  if(!c.show)continue;
  if(slot==-1){playerPose.set(assets.actor(),c.id,c.frame,0,h().p,h().yaw,h().room,true);continue;}
  for(int i=0;i<w.enemyCount;i++){
   auto&e=w.enemies[i];if(e.room!=h().room||e.slot!=slot)continue;
   auto&sp=cast[i];sp.token=enemyModel(e);sp.pitch=c.pitch;sp.roll=c.roll;
   sp.set(assets.models.at(sp.token),c.id,c.frame,0,e.p,e.yaw,e.room);break;
  }
 }
}
void animateLive(bool justMoved=false){
 if(page==Screen::Choice){animateChoice();return;}
 if(!justMoved&&grabber<0&&practice.attached<0&&!climb)animatePlayer();
 for(int i=0;i<w.enemyCount;i++){
  auto&e=w.enemies[i];
  if(e.room!=h().room)continue;
  if(shotCount>0&&i==lastShot.index){
   if(!fireAge&&(!e.alive()||e.state==2||prone(e)))continue;
   // Only the start of a new collapse has a pending transition.
   // A nonlethal hit while getting up must not skip the following key.
   if(fireAge==1&&prone(e)&&e.age<3)continue;
  }
  animateEnemy(i);
  if(e.zombie()&&e.alive()&&cast.contains(i))hitPose(i,cast.at(i));
 }
}
