// R109 P7, ordinary door return after 3.29. The room has two actors.
// Reuse their identities and Life, including the +688 -> +724 alias.
// Room loads and the F2/F3 snapshots do not restage the encounter.
void resumeFireDogs(){
 for(auto&s:dataSet.spawns){
  if(s.room!=0x109||s.type!=32||(s.pc!=628&&s.pc!=724))continue;
  for(int i=0;i<w.enemyCount;i++){
   auto&e=w.enemies[i];
   if(e.room!=s.room||e.type!=s.type||e.slot!=s.slot||e.key!=s.bit)continue;
   e.pc=s.pc;
   if(!e.alive()||w.flags[5][s.bit])break;
   e.p={float(s.x),float(s.z)};e.y=float(s.y);e.yaw=locomotion::rad(s.yaw);
   e.state=e.age=e.delay=0;
   bool asleep=s.pc==628;
   auto&dog=dogInit(i,asleep?Canine::Sleep:Canine::Wander);
   dog.returnWalk=!asleep;
   dogPose(dog,asleep?6:1,0,0);
   break;
  }
 }
}
// R109 P7 +660, P13 +886. The second dog is first outside the
// barricade. It crosses it in a running jump, without steering in the air.
void unlockRush(){
 if(w.jill.room!=0x109)return;
 if(!w.flags[3][29]){
  if(!hitAt(w,660,false))return;
  w.flags[3][29]=1;note("dog-rush");
  for(int i=0;i<w.enemyCount;i++){
   auto&e=w.enemies[i];
   if(e.room==0x109&&e.slot==2&&e.alive()){
    dogs.erase(i);e.p={-6654,-4420};e.y=0;e.yaw=locomotion::rad(145);e.state=12;e.age=-1;
   }
  }
 }
 for(int id:{0,1})locomotion::scaId(0x109,id,0x8000);
}
bool dogRush(Enemy&e){
 if(e.type!=32||e.room!=0x109)return false;
 if(e.slot!=2)return false;
 if(!w.flags[3][29]){
  int i=int(&e-w.enemies);
  if(!dogs.contains(i)){
   auto&d=dogInit(i,Canine::Kennel);d.barred=true;
   d.anim=0;d.loops=1+int(w.random()&3);
  }
  dogStep(i,{});
  return true;
 }
 if(e.state!=12)return false;
 const int t=e.age;if(t<1)return true;
 if(t==3)dogCue(int(&e-w.enemies),true,8);
 if(t==8)dogCue(int(&e-w.enemies),true,3);
 if(t==25)dogCue(int(&e-w.enemies),true,9);
 if(t>37){
  e.state=1;e.age=0;
  auto&dog=dogInit(int(&e-w.enemies),Canine::Run);
  dog.speed=240;dog.released=true;
  return false;
 }
 int speed=t<=8?65:t<=26?280:240;
 auto v=locomotion::mulQ(locomotion::bodyYaw(0,e.yaw),{float(speed),0,0});
 Pt next{e.p.x+v.x,e.p.z+v.z};
 if(t>8&&t<=25)e.y=min(0.f,e.y-320+40*(t-9));
 auto p=locomotion::collision3(e.p,next,e.room,e.y,{},330,0x4000).p;
 if(dist(e.p,p)<940)e.p=p;
 return true;
}
bool animateDog(Enemy&e,Performer&sp,const Model&m){
 if(e.type!=32||e.room!=0x109||!e.alive())return false;
 int t=e.age,key=0,move=0,blend=15;
 if(e.slot==1&&e.state==0){move=6;key=t%action::find({1,32,move}).count();}
 else if(e.slot==2&&!w.flags[3][29]){move=26;key=t%action::find({1,32,move}).count();}
 else if(e.state==12){
  if(t<1)return true;
  if(t<16){move=20;key=t-1;blend=7;}
  else{move=21;key=t<=25?min(7,t-16):t-18;}
 }else if(e.state==1){move=e.age?13:2;key=t%action::find({1,32,move}).count();}
 else return false;
 sp.set(m,{1,32,move},key,blend,e.p,e.yaw,e.room);
 return true;
}
