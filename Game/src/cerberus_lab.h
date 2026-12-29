// Isolated F2 comparisons only. The city still serializes its own cast and bag.
struct DogSetup {
 int variant=0,weapon=0,hero=0,buddy=0,bank=0,last=-1;
 bool panel=false;
} dogLab;
struct DogCompanion:Person {
 bool active=false;
 int rank=0,model=0,flinch=0,reaction=0,death=-1;
} dogBuddy;
int dogHero=0;
// F2 may mix the attacker's model with any survivor. EMD group 3 and
// the matching group 1 death routine form a single authored pair.
static int dogPartnerToken(int hero){
 constexpr int source[]={3032000,2032000,2032100,3032100};
 return source[hero];
}
static constexpr const wchar_t* dogCases[]={
 L"Штатно",L"Бег сразу",L"Усиленный укус",L"Игнорирует выстрел",
 L"Вход по сигналу",L"Еда до события",L"Мало HP у героя"
};
static constexpr const wchar_t* dogAvatars[]={L"Джилл",L"Леон",L"Клэр",L"Карлос"};
static constexpr const wchar_t* dogPartners[]={
 L"Нет",L"Ада, приоритет",L"Ада, если ближе",L"Шерри, ранена",L"Карлос"
};
static constexpr const wchar_t* dogBanks[]={L"По комнате",L"Другой звук (R115)",L"Другой звук (R121)",L"Другой звук (R124)"};
void dogLabChange(U keys,U held,int token){
 bool third=token>=3000000;
 int n=third?21:20;
 auto next=[&](int&v,int count){v=(v+(held&Run?count-1:1))%count;};
 if(keys&DogPanel)dogLab.panel=!dogLab.panel;
 auto valid=[&](){
  if(dogLab.variant==1||dogLab.variant==2)return !third;
  if(dogLab.variant==3||dogLab.variant==4)return third;
  return true;
 };
 if(!valid())dogLab.variant=0;
 if(dogLab.weapon>=n)dogLab.weapon=0;
 if(keys&DogVariant){
  do{next(dogLab.variant,7);}while(!valid());
  if(dogLab.variant==1)dogStart=1;
  else if(dogLab.variant==2||dogLab.variant==6||!dogLab.variant)dogStart=0;
  if(dogLab.variant==4)dogStart=9;
  if(dogLab.variant==5)dogStart=4;
 }
 if(keys&DogHero)next(dogLab.hero,4);
 if(keys&DogBuddy)next(dogLab.buddy,5);
 if(keys&DogBank&&third)next(dogLab.bank,4);
 if(keys&DogWeapon)next(dogLab.weapon,n);
 if(keys&(DogVariant|DogHero|DogBuddy|DogBank|DogWeapon))dogLab.panel=true;
}
void dogLabAttach(int id){
 dogLab.last=id;
 dogHero=dogLab.hero;
 lab::catalogue.load(dogPartnerToken(dogHero));
 if(dogHero)assets.dogActor(dogHero);
 if(dogLab.variant==6)h().hp=min(h().hp,12);
 if(!dogLab.buddy){dogBuddy={};return;}
 auto&j=h();
 dogBuddy={};dogBuddy.rank=dogLab.buddy==1?1:2;
 dogBuddy.model=dogLab.buddy==3?5:dogLab.buddy==4?3:4;
 dogBuddy.hp=dogLab.buddy==3?20:100;dogBuddy.room=j.room;
 assets.dogActor(dogBuddy.model);
 auto&picture=room().pics.at(j.cut);
 for(int pass=0;pass<2;++pass)for(float radius:{2200.f,1550.f,1100.f,3000.f,4200.f})
 for(int turn:{512,-512,768,-768,1024,-1024,256,-256,0,1280,-1280,1536,-1536,1792,-1792,2048}){
  Pt point=pointAt(j.p,j.yaw+locomotion::rad(turn),radius);
  auto y=locomotion::ground(0,j.room,point,j.y);
  if(abs(y-j.y)>600)continue;
  if(!pass){
   auto v=picture.project({point.x,y-1200,point.z});
   if(v.z<1200||v.x<50||v.x>W-50||v.y<32||v.y>H-25||!practiceZone(point))continue;
  }
  auto test=locomotion::resolve(0,j.room,point,point,y,{},450);
  if(test.flags&0x100||dist(test.p,point)>4||!practiceFree(point,y,450,INT_MAX))continue;
  if(auto drum=intactBarrel(w);drum&&dist(point,drum->center)<1110)continue;
  if(!clearShot(j.room,j.p,j.y-950,point,y-950))continue;
  dogBuddy.p=point;dogBuddy.y=y;
  dogBuddy.yaw=j.yaw;dogBuddy.active=true;return;
 }
 dogBuddy={};
}
void dogAcquire(Dog&d){
 d.target=0;
 if(!dogBuddy.active||dogBuddy.death>=0||d.index<enemyMax)return;
 auto&e=combatant(d.index);
 if(d.re3||dogBuddy.rank==1||(dogBuddy.hp>=21&&dist(e.p,dogBuddy.p)<dist(e.p,h().p)))d.target=1;
}
void dogLabInput(Input in){
 if((in.pressed&DogBuddy)&&dogBuddy.model){
  if(dogBuddy.active||practiceFree(dogBuddy.p,dogBuddy.y,450,INT_MAX))dogBuddy.active=!dogBuddy.active;
  note(dogBuddy.active?"dog-target-on":"dog-target-off");
  if(!dogBuddy.active)for(auto&[index,d]:dogs)d.target=0;
 }
 if(in.pressed&DogSignal)for(auto&[index,d]:dogs){
  if(index<enemyMax||!combatant(index).alive()||d.released)continue;
  if(d.waitingSignal||(d.mode==Canine::Eat&&d.variant==5)){
   d.waitingSignal=false;d.released=true;d.sense=5;note("dog-signal");
  }
 }
 if((in.pressed&DogPulse)&&dogLab.weapon){
  int i=dogLab.last;
  if(!dogs.contains(i))for(auto&[index,d]:dogs)if(index>=enemyMax)i=index;
  if(i>=enemyMax&&dogs.contains(i))dogLabHit(dogs.at(i),dogLab.weapon);
 }
}
pair<int,int> dogActorClip(int actor,bool companion=false){
 auto&m=assets.dogActor(actor);
 int clip=2,k=frame;
 if(companion){
  if(dogBuddy.death>=0){clip=5;k=dogBuddy.death;}
  else if(dogBuddy.flinch){clip=dogBuddy.reaction;k=int(m.clips[clip].size())-dogBuddy.flinch;}
 }else{
  if(playerPose.id.family==3||(dogEvadeMove&&actor==3))return {-1,playerPose.frame};
  if(page==Screen::GameOver){clip=5;k=defeatAge;}
  else if(dogStagger&&hurt){clip=dogStagger+1;k=int(m.clips[clip].size())-hurt;}
  else if(driver.mode>=0){
   // stepping marks individual footfalls only. Match all intervening
   // frames to the active gait, including the zero-life grace period.
   int gait=driver.clip;
   if(gait>=12)gait=driver.mode==15?1:driver.mode==10?0:driver.mode==14?9:2;
   if(gait>=0){clip=gait<3?gait:gait+3;k=driver.counter;}
  }
 }
 int n=int(m.clips.at(clip).size());
 return {clip,clip>=3&&clip<=5?clamp(k,0,n-1):k%n};
}
Pose dogActorPose(int actor,bool companion=false){
 auto [clip,k]=dogActorClip(actor,companion);
 if(clip<0)return playerPose.pose;
 auto&m=assets.dogActor(actor);
 const auto&f=m.clips.at(clip).at(k);
 Pose out{};out.ready=true;out.origin=f.origin;
 for(int i=0;i<15;++i){out.angles[i]=f.rot[i];out.joints[i]=locomotion::rotation(actor==3?0:1,f.rot[i]);}
 return out;
}
