// Pl_floor_ck (SABUN), Sca_get_dir and Sca_ck_wall_range. Trigger bounds
// are the live SCA extents, including direction and floor masks from SCD.
// Type 7 points into the raised platform, type 8 out of it.
int climbPhase=0,climbKey=0;
float climbGround=0;
bool descent=false;
// Oba_init assigns Jill ID 1, then registers room objects in RDT order
// followed by the actors. Keep holes when a registered actor has died.
// The platform clearance routine tests the bit intersection of both IDs.
bool landingOccupied(Pt to,float y,int width){
 for(auto&[id,a]:practice.actors)if(a.body.alive()&&abs(a.body.y-y)<1700&&dist(a.body.p,to)<a.spec().radius+width)return true;
 int id=1+room().objectCount;
 Pt test{to.x+width,to.z+width};
 for(int n=0;n<w.enemyCount;n++){
  auto&e=w.enemies[n];
  if(e.room!=h().room||!e.hostile())continue;
  ++id;
  if(!(1&id)||!e.alive()||abs(e.y-y)>=2800+3000)continue;
  int r=500;
  if(e.zombie()&&(thrown(e)||prone(e))){
   const bool backward=thrown(e)||e.state==11;
   int fall=action::find({2,e.type,backward?3:1}).count()-(thrown(e)?20:backward?15:10);
   int rise=action::find({2,e.type,backward?10:9}).count();
   if(e.age>=fall)r=clamp(100+10*(rise-e.delay),100,500);
  }
  if(dist(e.p,test)<r+width)return true;
 }
 return false;
}
int ledge(){
 auto&j=h();
 if(j.room==Hall||climb||grabber>=0||hurt||scene()||page!=Screen::Play)return 0;
 int face=((locomotion::angle(j.yaw)+512)>>10)&3;
 int level=int(-j.y/1800);
 constexpr int radius=original::playerRadius[0];
 for(auto&b:room().shapes){
  int kind=b.id&15;
  if((kind!=7&&kind!=8)||!(b.id&0x8000)||level<b.lo||level>b.hi||b.r<=b.x)continue;
  auto p=locomotion::local(b,j.p);int x=int(p.x),z=int(p.z);
  if(!locomotion::inside(b,x,z,radius+1))continue;
  int slope=int(int64_t(b.b-b.z)*(x-b.x)/(b.r-b.x));
  int side=slope<z-b.z?2+int(-slope<z-b.b):int(-slope>z-b.b);
  if(side!=(face^2))continue;
  if(side&1){if(x<b.x+radius||x>b.r-radius)continue;}
  else if(z<b.z+radius||z>b.b-radius)continue;
  int heading=face<<10;
  auto probe=[&](int angle,int reach){
   return pointAt(j.p,locomotion::rad(heading+angle),float(reach));
  };
  auto target=j.y+(kind==7?-1800:1800);
  auto surface=[&](Pt q){return locomotion::ground(0,j.room,q,target);};
  Pt to=probe(0,1000);
  if(kind==7){
   if(surface(to)!=target)continue;
  }else{
   if(surface(to)<target||surface(probe(196,1518))<target
     ||surface(probe(-196,1518))<target||surface(probe(0,1000+radius))<target)continue;
   to=probe(0,1000-radius);
   if(surface(to)<target)continue;
  }
  if(!landingOccupied(to,target,radius)&&action::tracks.contains(action::roomMotion(j.room,0)))return kind;
 }
 return 0;
}
bool climbable(){return ledge()!=0;}
void beginClimb(){
 descent=ledge()==8;climbGround=h().y;
 climb=1;climbPhase=climbKey=0;climbStart=h().p;timer=aim=0;
 note(descent?"descend":"climb");
}
void climbFrame(){
 auto&j=h();
 auto sample=[&](action::Id id,int k,int weight){
  playerPose.set(assets.actor(),id,k,weight,j.p,j.yaw,j.room,true);
  auto&key=action::find(id).at(k);
  if(key.sequence&0x200){sound=Step;++steps;}
  return key.travel;
 };
 auto position=[&](V s){
  V d=locomotion::mulQ(locomotion::bodyYaw(0,j.yaw),s);
  j.p={climbStart.x+d.x,climbStart.z+d.z};
 };
 if(climbPhase==0){
  int a=locomotion::angle(j.yaw);
  a+=(a&0x200?1:-1)*((a>>2)&255);
  j.yaw=locomotion::rad(a);
  sample({0,weaponId(),0},climbKey++,7);
  if(!(a&0x3e0)){
   j.yaw=locomotion::rad(a&0xff00);
   climbKey=0;climbPhase=descent?2:1;
  }
 }else if(climbPhase==1){
  auto track=action::roomMotion(j.room,0);
  position(sample(track,climbKey,3));
  if(climbKey==29)j.y=climbGround-1800;
  if(++climbKey==action::find(track).count()){
   climb=0;driver.start(0,j,assets.actor(),weaponId());driver.pose=playerPose.pose;
   note("on-container");
  }
 }else if(climbPhase==2){
  position(sample(action::roomMotion(j.room,1),climbKey,7));
  if(++climbKey==14){climbPhase=3;climbKey=0;}
 }else if(climbPhase==3){
  if(!climbKey){j.p=pointAt(j.p,j.yaw,150);j.y+=550;}
  j.y+=(5+climbKey)*30;
  sample(action::roomMotion(j.room,3),climbKey++,0);
  climbGround=locomotion::ground(0,j.room,j.p,j.y);
  if(!beforePractice&&j.room==0x10d&&hitAt(w,290,false)){
   // AOT1 on floor 0 transfers to proc11 during the drop. The scene
   // includes the remaining drop and landing, so do not play them twice.
   climb=0;w.flags[2][7]=1;start(Story::Alley,0,5556,6696);
  }else if(j.y>climbGround-300){climbPhase=4;climbKey=4;}
 }else{
  j.y=climbGround;auto track=action::roomMotion(j.room,2);
  sample(track,climbKey,7);
  if(climbKey==4||climbKey==6){sound=Step;++steps;}
  if(++climbKey==action::find(track).count()){
   climb=0;driver.start(0,j,assets.actor(),weaponId());driver.pose=playerPose.pose;
   note("landed");
  }
 }
 if(!scene())follow();
}
