#pragma once
#include "barrel.h"
#include <queue>
#include <unordered_map>
#include "performer.h"
#include "catalog.h"
#include "classic.h"
enum Sound {Silent,Step,Turn,Shatter,Knock,Find,Unlock,Snap,ShotFX,Hurt,Notify,Save,ShotgunFX,Locked,EmptyFX,BoxFX,Hurt1,Hurt2,Death,CancelFX,ReloadFX,Snap4,Pump,BoxClose,Pulse,Barrel,Fire103,Fire109,Click,ErrorFX,OpenMenu};
enum class Screen{Play,Inventory,Combine,Box,Files,Map,Typewriter,Overwrite,Pickup,Discard,Pause,GameOver,Choice,Inspection};
enum class Story{None,Open,Alley,Dario,BradGate,BarAttack,BarTalk,Fire,Meet,Choice,RunIn};
struct Game {
 World w;
 int openingHold=0;
 Saves saves;
 // A test is a temporary branch of the simulation. Neither the roster nor
 // any movement, attacks, flags or item changes enter the RCS1 payload.
 shared_ptr<Game> beforePractice;
 lab::Room practice;
 Enemy&combatant(int index){return index<enemyMax?w.enemies[index]:practice.actors.at(index).body;}
 int modelOf(const Enemy&e){return e.type>=lab::firstToken?e.type:enemyModel(e);}

 locomotion::Driver driver;
 Performer playerPose;
 map<int,Performer> cast,scripted;
 // The two preceding actor updates feed the displayed shot of the
 // explosion. The simulation still runs at the script's original time.
 array<map<int,Performer>,2> pendingPoses;
 bool showEntrance()const{return story==Story::Open&&sceneTick>=4460;}
 int poseTick()const{
  if(story==Story::BradGate)return gateView();
  if(story==Story::BarAttack||story==Story::BarTalk)return barView();
  if(showEntrance())return min(4724,sceneTick-4);
  // R10D shot 9 presents each set of actor matrices four display
  // ticks after Joint_trans2. Retain the camera boundary at 6338.
  if(story==Story::Alley&&sceneTick>=6338)return max(6338,sceneTick-4);
  return sceneTick;
 }
 const auto&visibleCast()const{return showEntrance()?pendingPoses[0]:scripted;}
 int weaponId()const{return w.equipped<0?0:w.bag[w.equipped].id;}
 bool lowPickup()const{return picked>=0&&(dataSet.triggers.at(picked).flags&1);}
 bool weaponVisible()const{return page!=Screen::GameOver&&w.equipped>=0&&!climb&&!reach&&!rise&&!examiningVictim&&!(page==Screen::Pickup&&lowPickup());}
 Screen page=Screen::Play;
 Story story=Story::None;
 int sequence=0,sceneTick=0,stopTick=0,speech=-1;
 int detailPage=0;
 const vector<wstring>* inspection=nullptr;
 int grabber=-1,struggle=0;
 int doorSource=-1,doorPc=-1;
 int propAge=0,boxLift=0,barricadeAge=-1,carAge=-1,rattleAge=-1;
 int wireAge=-1;
 int blastAge=-1;
 U blastHit=0;
 int cursor=0,selection=0,box=0,slotNo=1,choiceTick=0,picked=-1,bagCursor=0;
 int timer=0,waiting=0,cool=0,aim=0,hurt=0,kick=0,dodge=0,fade=0,reach=0,rise=0,climb=0,barTick=0;
 int fireAge=-1,fireWeapon=0,lower=-1,gunAngle=0,firedAngle=0;
 // Copy the hand transform once when the projectile is fired (pl_wep.c).
 // A second puff can overlap the tail of the first on rapid shots.
 struct Exhaust{int at=-1,weapon=0;V origin{};Mat hand{};float yaw=0;};
 array<Exhaust,3> exhaust{};
 void emitExhaust(bool eject=false){
  if(!playerPose.pose.ready)return;
  int gun=fireWeapon==18?3:fireWeapon==19?4:fireWeapon;
  if(gun!=3&&gun!=4)return;
  auto&m=assets.actor();
  Mat rot[MaxParts];V pos[MaxParts];
  if(m.bones.size()<=4||m.bones.size()>24)return;
  locomotion::skeleton(m,playerPose.pose,{h().p.x,height(),h().p.z},h().yaw,rot,pos);
  exhaust[(shotCount+int(eject))%2]={propAge,eject?-4:gun,pos[4],rot[4],h().yaw};
 }
 int sound=Silent,auxSound=Silent,reloadTick=0,reloadWeapon=0,pump=0,frame=0,steps=0,shotCount=0;
 bool lateChoice=false;
 U carriedActions=0;
 bool exit=false,choiceNo=false,blocked=false,movie=false,mute=false,skipVoice=false,fromBox=false;
 string event;
 wstring message;
 const Door* pending=nullptr;
 const Door* doorCue=nullptr;bool closing=false;
 Pt climbStart{};
 Person& h(){return w.jill;}
 float height()const{return climb?w.jill.y:locomotion::ground(0,w.jill.room,w.jill.p,w.jill.y);}
 Room& room(){return assets.rooms.at(h().room);}
 bool scene()const{return story!=Story::None;}
 // R10D: cut 0 is requested while cut 10 still occupies the screen.
 // Keep the entire last picture until control resumes at the new pose.
 int pictureTick()const{return story==Story::Open?min(sceneTick,4724):sceneTick;}
 int carSmokeAge()const{return carAge>=0?doorMotionAge():w.flags[3][7]?propAge:-1;}
 void say(wstring text,int duration=80){message=move(text);timer=duration;}
 #include "statuslogic.h"
 void pausePage(Screen s){
  menuClock=0;command=headerButton=-1;examining=archive=false;
  commandAge=menuRepeat=promptPage=pickupStage=mixAge=healAge=0;menuPrompt=-1;
  pickupSlot=s==Screen::Pickup?pickupPlace(dataSet.triggers.at(picked)):-1;
  if(s==Screen::Inventory||s==Screen::Box||s==Screen::Pickup||s==Screen::Discard)timer=0;
  page=s;cursor=0;choiceNo=false;aim=0;
  if(s==Screen::Box||s==Screen::Typewriter||s==Screen::Inspection||s==Screen::Pickup&&!lowPickup()){
   kick=0;fireAge=-1;
   if(s!=Screen::Box||driver.mode!=0||driver.weapon!=weaponId()||!driver.pose.ready)
    driver.start(0,h(),assets.actor(),weaponId());
  }
 }
 void resume(){page=Screen::Play;blocked=true;aim=0;driver.reset();}
 void note(string text){event=move(text);}
 void start(Story id,int visit,int first,int last){
  scripted.clear();pendingPoses={};story=id;sequence=visit;sceneTick=first;stopTick=last;aim=0;timer=0;blocked=true;
  note("scene-"+to_string(visit)+"-"+to_string(first));
 }
 void syncFlags(){
  // R101 proc0 +448 / +646..650. The truck remains sealed until 3.9.
  bool opened=w.flags[3][9]!=0;
  locomotion::scaId(0x101,24,opened?0xfe40:0);
  locomotion::scaId(0x101,49,opened?0:0xfe40);
  locomotion::scaId(0x101,74,opened?0xfe40:0);
  locomotion::flags(w.flags[3][27],w.flags[3][37],w.flags[3][7]);}
 #include "alley.h"
 #include "victim.h"
 #include "brad.h"
 #include "rope.h"
 void place(int id,Pt p,int yaw,int cut,float y=0,bool door=false){
  if(beforeTravel)storeTravelRoom();
  bool preserve=beforeTravel&&w.visited[id];
  bool return109=door&&id==0x109&&!beforeTravel&&!beforePractice&&w.visited[id]&&w.flags[3][29];
  hanare=0;bradRun=-1;barTick=0;barPartner=barActor=-1;ropeReturn=-1;ropeKind=ropeClock=0;fireAge=wireAge=lower=-1;gunAngle=firedAngle=0;propAge=boxLift=0;barricadeAge=carAge=rattleAge=-1;syncFlags();int from=h().room;blastAge=-1;blastHit=0;
  h().room=id;h().p=p;h().y=locomotion::ground(0,id,p,y);h().cut=cut;h().yaw=locomotion::rad(yaw);
  if(isSaveRoom(id)){
   w.random(); // Retain the existing gameplay stream position on room entry.
   w.themeStream=1664525u*w.themeStream+1013904223u;
   w.theme=int(w.themeStream>>31);
  }
  if(!preserve){if(!return109)spawnActors(w,from);initCar(from);}else car={};
  w.visited[id]=1;w.known[id]=1;
  resetActors();exhaust={};impacts={};nextImpact=0;pullTrigger=false;fill_n(damageCount,enemyMax,0);
  blocked=true;timer=0;aim=kick=cool=dodge=hurt=reloadTick=pump=0;
  if(preserve)recallTravelRoom(id);
  else if(return109)resumeFireDogs();
  note("enter-"+hexId(id));
 }
 #include "entry.h"
 #include "rush.h"
 // SLUS-00923 R10D, visit 0. Keep live actors at the locked shot when
 // the camera switches. Esc and starting at control use the same release.
 void openingActors(int tick,bool release=false){
  const auto& shot=dataSet.shots.at(0).at(tick);
  for(int i=0;i<w.enemyCount;i++){
   auto&e=w.enemies[i];if(e.room!=0x10d)continue;
   const auto& key=shot.actors.at(e.slot);
   e.p={key.p.x,key.p.z};e.y=key.p.y;e.yaw=key.yaw;
   // Slot 3 changes on the cut 10 -> 0 transition, not at spawn.
   if(e.slot==3&&tick>=4728)e.hp=80;
   if(!release)continue;
   // em16.c Dm_cnt at the first free update. The two branches from the
   // same cold start agree for every EM16 slot (gun-actors, t4760).
   constexpr int stagger[]={24,25,21,24,20,19,16,29};
   if(e.zombie()&&e.slot>=0&&e.slot<8)e.phase=(e.phase&255)|((stagger[e.slot]+1)<<8);
   // Transfer at the first free actor update after the held picture.
   switch(e.slot){
    case 0:e.p={14378,-7485};e.yaw=locomotion::rad(913);break;
    case 1:e.p={12130,-766};e.yaw=locomotion::rad(919);break;
    case 2:case 8:e.state=9;break;
    case 4:e.yaw=locomotion::rad(1879);break;
    case 5:e.yaw=locomotion::rad(2035);break;
   }
   releaseWalker(i,tick);
  }
 }
 void init(int order,bool intro,U seed){
  examiningVictim=false;reach=rise=0;inspection=nullptr;
  resetContact();w=World{};w.rng=seed?seed:1;w.order=order;w.themeStream=w.rng;openingHold=0;
  place(0x10d,{13209,-14515},2048,0);
  if(intro)start(Story::Open,0,3634,4752);
  else{openingActors(4752,true);blocked=false;}
  if(scene())animateScene();else animateLive();
 }
 bool load(int order,int slot){
  if(!saves.read(order,slot,w))return false;
  openingHold=0;examiningVictim=false;reach=rise=0;inspection=nullptr;resetContact();
  syncFlags();resetActors();exhaust={};impacts={};nextImpact=0;pullTrigger=false;fill_n(damageCount,enemyMax,0);animateLive();note("load");return true;
 }
 const Trigger* target(int action){
  for(auto&t:dataSet.triggers)if(t.src==h().room&&t.action==action&&!(t.src==0x108&&t.pc==1488&&!boundRope())&&nearZone(h(),t.area,t.floor)&&
    (action!=2||available(w,t)))return &t;
  return nullptr;
 }
 const Door* doorAt(){
  for(auto&d:dataSet.doors){
   if(d.src!=h().room||d.src==0x10d||d.dst>=0x11d&&d.dst!=Hall)continue;
   if(d.src==0x108&&d.pc==262&&!backPassage())continue;
   if(nearZone(h(),d.area,d.floor))return &d;
  }
  return nullptr;
 }
 const Door* exactDoor(int pc){
  for(auto&d:dataSet.doors)if(d.src==h().room&&d.pc==pc)return &d;
  return nullptr;
 }
 void enter(const Door&d){
  if(d.src==0x10d&&d.pc==130){
   place(0x101,{-5404,-12401},2688,10,-1800);
   start(Story::Dario,1,7020,11088);return;
  }
  // R110 places the cast for the first shot while the transition is black.
  if(d.dst==0x110&&!w.flags[3][139])place(0x110,{12880,-18500},512,0,-5400);
  else place(d.dst,{d.land.x,d.land.z},d.yaw,d.cut,d.land.y,true);
  // A normal landing accepts movement on the first playable frame.
  // A scripted arrival can re-arm its own input guard below.
  blocked=false;
  if(h().room==0x107&&!w.flags[3][0])start(Story::BarAttack,11,40740,41428);
  if(h().room==0x110&&!w.flags[3][139]){
   w.flags[2][7]=w.flags[3][139]=1;start(Story::Meet,16,57552,57588);
  }
  if(h().room==Hall)say(L"Полицейский участок   /   Главный холл",124);
 }
 void open(const Door&d){
  if(d.src==0x108&&d.pc==262&&!backPassage())return;
  if(d.src==0x109&&d.dst==0x10e){say(L"Дальше огонь.");return;}
  if(d.src==0x107&&!w.flags[3][0])return;
  if(d.src==0x110&&d.dst==0x10a&&w.nemesis==0)return;
  if(d.lock&&!w.opened[d.lock]){
   w.seenDoor[d.lock]=1;
   if(d.key==255){sound=Locked;say(L"Заперто с другой стороны.");return;}
   if(d.key==254){w.opened[d.lock]=1;sound=Unlock;say(L"Засов снят.");note("unlock-"+to_string(d.lock));return;}
   if(d.key>0&&w.find(d.key)<0){sound=Locked;say(L"Заперто. Нужен ключ.");return;}
   w.opened[d.lock]=1;sound=Unlock;note("unlock-"+to_string(d.lock));
   if(d.key==115){w.bag[w.find(115)].n=0;pausePage(Screen::Discard);return;}
  }
  doorSource=d.src;doorPc=d.pc;doorCue=pending=&d;fade=180;timer=0;aim=0;blocked=true;note("door-"+to_string(d.pc));
 }
 void finish(){
  Story id=story;story=Story::None;driver.reset();blocked=true;skipVoice=true;
  switch(id){
   case Story::Open:openingActors(stopTick,true);break;
   case Story::Alley:
    w.flags[2][7]=0;h().hp=200;lifeGuard=false;
    if(auto d=exactDoor(130)){
     doorSource=d->src;doorPc=d->pc;doorCue=pending=d;fade=175;
    }else throw runtime_error("R10D exit absent");
    break;
   case Story::Dario:
    for(int i=0;i<w.enemyCount;i++)if(w.enemies[i].type==84)w.enemies[i].state=9;
    break;
   case Story::BradGate:
    releaseGate();
    break;
   case Story::BarAttack:
    freeBar();break;
   case Story::BarTalk:
    endBar();
    break;
   case Story::Meet:movie=true;start(Story::Choice,16,59244,59328);break;
   case Story::Choice:
    courtyard::sample(w,courtyard::approach,0);
    page=Screen::Choice;choiceTick=0;cursor=0;sound=Pulse;break;
   case Story::RunIn:
    courtyard::retreat(w,lateChoice,999);w.flags[2][7]=0;
    if(auto d=exactDoor(1944)){doorSource=d->src;doorPc=d->pc;doorCue=pending=d;fade=180;}break;
   default:break;
  }
 }
 void script(const Input&in){
  if(story==Story::RunIn)courtyard::retreat(w,lateChoice,(sceneTick-59328)/2);
  for(auto&m:dataSet.events)if(m.visit==sequence&&m.tick==sceneTick)speech=m.id;
  // R10D: the last decoded actor sample ends before the camera releases
  // the held picture (34 PS1 fields = 17 simulation steps). Hold both the
  // composition and the pose. Never request non-existent keys past 4752.
  if(story==Story::Open&&sceneTick>=stopTick&&!(in.pressed&Cancel)&&openingHold<4){
   ++openingHold;return;
  }
  if((in.pressed&Cancel)||sceneTick>=stopTick){
   bool opening=story==Story::Open;
   finish();
   if(opening){
    openingHold=0;blocked=false;
    carriedActions=in.held&~U(Up|Down|Left|Right|Run|Aim);
   }
   return;
  }
  sceneTick+=2;
  if(story==Story::Open&&dataSet.shots.at(0).contains(sceneTick))openingActors(sceneTick);
 }
 void choice(const Input&in){
  ++choiceTick;
  courtyard::sample(w,courtyard::approach,choiceTick);
  if(choiceTick==93||choiceTick==181||choiceTick==253)sound=Pulse;
  if(choiceTick==408)w.flags[4][5]=1;
  if(choiceTick<203)return;
  if(in.pressed&(Up|Down|Left|Right))cursor^=1;
  if(choiceTick<428&&!(in.pressed&(OK|Use)))return;
  bool timeout=choiceTick>=428,retreat=!timeout&&cursor==1;
  w.flags[3][48]=retreat;w.nemesis=timeout?3:retreat?2:1;
  lateChoice=h().cut!=4;page=Screen::Play;h().cut=timeout?1:0;driver.reset();blocked=true;
  note(timeout?"timeout":retreat?"escape":"fight");
  if(retreat){
   start(Story::RunIn,16,59328,59328+(lateChoice?206:224));courtyard::retreat(w,lateChoice,0);
  }else{
   w.flags[4][3]=w.flags[4][4]=1;waiting=timeout?25:14;
   for(int i=0;i<w.enemyCount;i++)if(w.enemies[i].type==52){
    auto&e=w.enemies[i];e.delay=timeout?5:0;e.state=1;e.age=0;
   }
  }
 }
 void readDocument(int id){
  if(personalFile(id))w.readFile[id]=1;
  pausePage(Screen::Files);cursor=id;detailPage=0;note("file-"+to_string(id));
 }
 bool pickup(const Trigger&t){
  if(!available(w,t))return false;
  if(fieldDocument(t.item)){readDocument(t.item);return true;}
  if(t.item==164){
   openMap(t.bit);note("read-map");return true;
  }
  if(t.item>=133)return false;
  if(!w.put({t.item,max(1,t.amount)})){say(L"Нет места в инвентаре.");return false;}
  w.taken[t.bit]=1;note("take-"+to_string(t.item));return true;
 }
 #include "obstacle.h"
 void use(){
  if(climbable()){beginClimb();return;}
  if(beforePractice){say(L"Тест комнаты.   Backspace   завершить и вернуться");note("test-room-lock");return;}
  if(inspectVictim())return;
  if(h().room==0x104&&!w.flags[3][27]&&(hitAt(w,1034)||hitAt(w,968))){
   start(Story::BradGate,6,23460,23578);return;
  }
  if(auto t=target(2)){
   picked=int(t-dataSet.triggers.data());timer=0;
   // Sce_Item, SLUS-00923 sce_at.c:384. The low bit, independent of
   // glitter and Om_no, is the script's command to use pl_mv08.
   if(lowPickup())reach=action::find({0,-1,5}).count();
   else pausePage(Screen::Pickup);
   note("inspect-"+to_string(t->pc));return;
  }
  if(h().room==0x110&&w.reward==1){
   for(int i=0;i<w.enemyCount;i++)if(w.enemies[i].type==52&&dist(w.enemies[i].p,h().p)<1400){
    if(w.put({89,1})){w.reward=2;note("take-89");say(itemName(89));}else say(L"Нет места в инвентаре.");
    return;
   }
  }
  if(target(8)){
   if(beforeTravel){sound=ErrorFX;say(L"Тест перемещений. Backspace вернёт исходную игру.");note("travel-save-lock");return;}
   if(!w.amount(129)){say(L"Нужна чернильная лента.");return;}
   pausePage(Screen::Typewriter);slotNo=w.slot?w.slot:1;return;
  }
  if(target(9)){sound=BoxFX;pausePage(Screen::Box);box=0;fromBox=false;bagCursor=0;return;}
  if(auto d=doorAt()){open(*d);return;}
  if(boundRope()&&hitAt(w,1488)){ropeRead(11);return;}
  if(auto t=target(4)){
   inspection=details.line(t->src,t->pc);
   if(inspection&&!inspection->empty()){
    pausePage(Screen::Inspection);detailPage=0;note("read-"+to_string(t->pc));
   }
  }
 }
 void menu(Input in){
  auto k=in.pressed;bool ok=k&(Use|OK),back=k&Cancel;
  int row=bool(k&Down)-bool(k&Up),col=bool(k&Right)-bool(k&Left);
  if(page==Screen::GameOver){if(back||ok)exit=true;return;}
  if(page==Screen::Inspection&&examiningVictim){
   if(ok||back||(k&(MapKey|Menu)))dismissVictim();
   return;
  }
  if(page==Screen::Inventory||page==Screen::Combine){inventoryInput(in,row,col,ok,back);return;}
  if(page==Screen::Pickup){pickupInput(row||col,ok,back);return;}
  if(page==Screen::Discard){
   if(!promptPage){if(ok||back){promptPage=1;sound=Find;}return;}
   if(row||col){choiceNo=!choiceNo;sound=Click;}
   if(ok||back){
    bool drop=ok&&!choiceNo&&w.find(115)>=0;
    if(drop){w.erase(w.find(115));w.compact(0);}
    sound=drop?Find:CancelFX;resume();note(drop?"discard-115":"keep-115");
   }
   return;
  }
  if(page!=Screen::Choice&&page!=Screen::Files&&page!=Screen::Map){if(back)sound=CancelFX;else if(row||col)sound=Click;else if(ok)sound=Notify;}
  if(page==Screen::Choice){choice(in);return;}
  if(page==Screen::Pause){
   if(row||col)cursor^=1;
   if(ok&&cursor)exit=true;else if(ok||back)resume();return;
  }
  if(page==Screen::Map){mapInput(in);return;}
  if(ropeKind&&page==Screen::Inspection){ropePage(in);return;}
  if(page==Screen::Files||page==Screen::Inspection){
   if(back||(k&(MapKey|Menu))){closeFile((k&Menu)!=0);return;}
   int count=page==Screen::Files?details.pageCount(cursor):int(inspection->size());
   if(page==Screen::Files&&archive){archiveInput(row,col,ok);return;}
   if(ok&&detailPage+1>=count){closeFile();return;}
   int delta=col+bool(k&Next)-bool(k&Prev)+int(ok);
   if(delta&&count&&!archive){
    int next=clamp(detailPage+delta,0,count-1);
    if(next!=detailPage&&page==Screen::Files)sound=Notify; // status.c:129,143 bank 0, id 8
    detailPage=next;note("page-"+to_string(detailPage));
   }
   if(page==Screen::Files&&returnSlot<0&&row){
    int id=cursor;
    for(int i=0;i<256;i++){id=(id+row+256)&255;if(personalFile(id)&&w.readFile[id]){if(id!=cursor)sound=Click;cursor=id;detailPage=0;note("file-"+to_string(id));break;}}
   }
   return;
  }
  if(page==Screen::Overwrite){
   if(row||col)choiceNo=!choiceNo;
   if(!ok&&!back)return;
   bool accept=ok&&!choiceNo;
   if(!accept){pausePage(Screen::Typewriter);return;}
   saveSlot(true);return;
  }
  if(page==Screen::Typewriter){
   slotNo=(slotNo-1+row+col+15)%15+1;
   if(back){resume();return;}
   if(ok){
    if(saves.used(w.order,slotNo)){pausePage(Screen::Overwrite);choiceNo=true;}
    else saveSlot(false);
   }return;
  }
  if(page==Screen::Box&&boxLift<40&&!back)return;
  if(page==Screen::Box){
   if(back){sound=BoxClose;boxLift=min(boxLift,16);resume();return;}
   if(k&(Menu|Next|Prev)){box^=1;cursor=0;}
   if(col)fromBox=!fromBox;
   int count=fromBox?boxSlots:heroSlots;
   int&i=fromBox?cursor:bagCursor;i=(i+row+count)%count;
   if(ok){
    if(w.transfer(fromBox,box,i)){message.clear();timer=0;}
    else say(L"Перемещение невозможно.");
   }
   return;
  }
 }
 void saveSlot(bool replace){
  if(page!=Screen::Typewriter&&page!=Screen::Overwrite)return;
  bool success=!beforePractice&&!beforeTravel&&target(8)&&saves.write(w,slotNo,replace);
  if(success){sound=Save;note("save-"+to_string(slotNo));say(L"Запись сделана.");}
  else {say(L"Запись не удалась. Лента осталась у вас.");note("write-error");}
  resume();
 }
 void follow(){
  auto&player=h();int floor=int(-height()/1800);
  for(auto&z:room().zones)if(z.src==player.cut&&(z.level>=128||z.level==floor)&&z.hit({player.p.x,0,player.p.z})){
   player.cut=player.room==0x108&&w.flags[9][3]&&z.dst==7?3:z.dst;return;
  }
 }
 bool visible(const Enemy&e){
  if(e.room!=h().room||e.state==9||e.state==4||!e.hostile()||!e.alive()||abs(height()-e.y)>1700)return false;
  Pt p=h().p;float d=dist(e.p,p);int n=int(d/240);
  for(int j=1;j<n;j++){
   float t=float(j)/n;Pt q{p.x+(e.p.x-p.x)*t,p.z+(e.p.z-p.z)*t};
   auto c=locomotion::resolve(0,h().room,q,q,h().y+(e.y-h().y)*t,{},36);
   if((c.flags&0x100)||dist(c.p,q)>10)return false;
  }
  return true;
 }
 #include "combat.h"
 bool pullTrigger=false;
 bool beginReload(){
  if(w.equipped<0||reloadTick)return false;
  auto weapon=w.bag[w.equipped];
  if(!w.amount(w.ammoFor(weapon.id))||weapon.n>=items[weapon.id].maxNum)return false;
  reloadWeapon=weapon.id==4||weapon.id==19?4:3;reloadTick=1;
  cool=reloadWeapon==4?50:32;note("reload");return true;
 }
 void gunFrame(){
  if(pump&&!--pump)auxSound=Pump;
  if(!reloadTick)return;
  ++reloadTick;
  if(reloadWeapon==3&&reloadTick==8)auxSound=Snap;
  if(reloadTick==(reloadWeapon==4?29:24)){
   if(w.reload()){auxSound=reloadWeapon==4?Snap4:ReloadFX;note("loaded");}
  }
  if(reloadTick>(reloadWeapon==4?50:32))reloadTick=0;
 }
 bool aimBarrel(const Enemy*enemy,bool objectAim){
  auto b=intactBarrel(w);
  if(!b||w.equipped<0||w.bag[w.equipped].id==1)return false;
  float r=dist(h().p,b->center);
  if(r>14500||!clearToDrum(*b,h().p,height()-1400))return false;
  if(objectAim)return true;
  if(abs(wrap(direction(h().p,b->center)-h().yaw))>pi*.5f)return false;
  return !enemy||r<dist(h().p,enemy->p);
 }
 void explode(){
  auto b=barrel(h().room);if(!b||blastAge<0||blastAge>=11)return;
  for(int i=0;i<w.enemyCount;i++){
   auto&e=w.enemies[i];
   if(e.room!=h().room||!e.hostile()||!e.alive()||damageCount[i]||e.state==9||e.slot<0||e.slot>=31)continue;
   U mask=1u<<e.slot;if(blastHit&mask)continue;
   int power=blastPower(*b,e.p,e.y);if(!power)continue;
   blastHit|=mask;e.hp=max(0,e.hp-power);e.age=0;damageCount[i]=12;
   if(e.hp){e.state=2;e.delay=12;continue;}
   e.state=3;
   if(e.room==0x108&&e.zombie()&&e.slot!=5&&e.slot!=6){
    // Em10_die04 picks the fall direction once, at contact.
    if(cosf(direction(e.p,h().p)-e.yaw)>=0)e.phase|=64;else e.phase&=~64;
   }
   if(e.key>=0&&e.key<255)w.flags[5][e.key]=1;
  }
  if(beforePractice)practiceBlast(*b);
  if(!(blastHit&0x80000000u)&&!hurt){
   int dmg=blastPower(*b,h().p,height())/2;
   if(dmg){
    if(dmg>=10&&dmg<=100)dmg+=10;
    blastHit|=0x80000000u;
    hurt=23;h().hp=max(0,h().hp-dmg);
    if(!h().hp){pausePage(Screen::GameOver);note("game-over");}
    else note("blast-"+to_string(dmg));
   }
  }
 }
 void shoot(){
  if(cool||w.equipped<0||hurt||dodge)return;
  auto&gun=w.bag[w.equipped];bool knife=gun.id==1,shotgun=gun.id==4||gun.id==19;
  if(!knife&&!gun.n&&!gun.infinite()){if(!beginReload()){sound=EmptyFX;say(L"Нет патронов.");}return;}
  if(!knife&&!gun.infinite())--gun.n;
  if(shotgun)pump=21;
  fireAge=0;fireWeapon=gun.id;firedAngle=gunAngle;
  ++shotCount;cool=action::find({0,100+gun.id,1}).count();
  kick=10;sound=knife?Turn:shotgun?ShotgunFX:ShotFX;note("shot");
  bool drum=false;
  lastShot=lineOfFire(gun.id,drum);
  if(!knife&&!dogs.empty())dogThreat(drum);
  bulletHit(lastShot,gun.id);
  if(drum){
   auto b=intactBarrel(w);
   w.omFlags[b->flag]=1;blastAge=0;blastHit=0;auxSound=Barrel;
   note("barrel-"+to_string(b->flag));explode();
  }
 }
 #include "grip.h"
 #include "cerberus.h"
 void beginGripTick(Input in,int index){
  startGrip(index);
  grapple(in);
  // Dogs have a separate busy-player update. Only the unvisited suffix remains.
  dogContinue(in,2,index+1);
 }
 void enemies(Input in,int holder=-1){
  // The pair owns Jill's input for this entire tick, including release.
  // Other zombies keep their own clocks and only the pair may deal a bite.
  for(int i=0;i<w.enemyCount;i++){
   auto&e=w.enemies[i];if(e.room!=h().room||e.state==9||!e.hostile())continue;
   if(holder>=0&&(i==holder||!e.zombie()))continue;
   if(e.state==7||streetGuided(e))continue;
   ++e.age;
   if(e.room==0x108&&e.state==3&&e.slot>=0&&e.slot<8&&
      (blastHit&(1u<<e.slot))&&e.age>=2&&e.age<=5){
    // Em10_die04 has four horizontal impulses. Preserve the final
    // resolved position for the next visit. Crawlers die in place.
    bool crawling=e.slot==5||e.slot==6;
    if(e.age==2&&cast.contains(i)){
     auto&sp=cast.at(i);Mat rot[MaxParts];V pos[MaxParts];
     locomotion::skeleton(assets.models.at(sp.token),sp.pose,{e.p.x,e.y,e.p.z},e.yaw,rot,pos);
     if(crawling)sprayBlood(i,pos[0]+rot[0]*V{0,300,0},0x1fa0,propAge,false);
     else{
      sprayBlood(i,pos[0]+rot[0]*V{0,-300,0},0x1fa0,propAge,false);
      sprayBlood(i,pos[0]+rot[0]*V{0,-100,0},0x17d0,propAge,false);
     }
    }
    if(!crawling){
     float speed=float(200-(e.age-2)*50);
     Pt next=pointAt(e.p,e.yaw+(e.phase&64?pi:0.f),speed);
     auto p=locomotion::collision3(e.p,next,e.room,e.y,{},400,0x4000).p;
     if(dist(e.p,p)<940)e.p=p;
    }
   }
   if(e.type==32){
    if(!dogRush(e))dogStep(i,in);
    if(page!=Screen::Play)return;
    continue;
   }
   if(e.zombie()&&injuryStep(i))continue;
   if(alleyApproach(e))continue;
   if(!e.alive()||e.delay>0){

    if(e.delay)--e.delay;continue;
   }
   if(e.room==0x108&&!w.flags[3][37]||e.room==0x107&&barTick||e.room==0x104&&!w.flags[3][27])continue;
   if(entryWalker(e)){
    e.state=1;
    if(holder>=0)continue;
    // Em10_mv01_br. Only an unblocked actor in front on this floor
    // can grab. Motion itself advances with its EDD key in walkEntry.
    int turn=locomotion::delta(locomotion::angle(direction(e.p,h().p))-locomotion::angle(e.yaw));
    if(e.slot>=4||abs(turn)>=0x280||dist(e.p,h().p)>=1200||abs(e.y-height())>300||!visible(e))continue;
    if(hurt||dodge){e.delay=8;continue;}
    if((in.pressed&Aim)||((in.held&Aim)&&(in.pressed&Use))){
     dodge=14;e.delay=26;note("dodge");continue;
    }
    holder=i;beginGripTick(in,i);continue;
   }
   if(e.room==0x10d&&e.slot!=3)continue;
   bool boss=e.type==52;
   float d=dist(e.p,h().p);
   // Em10_mv00_br: a waiting zombie starts walking within 5000.
   if(e.room==0x10d&&e.slot==3&&!e.state&&d>=5000)continue;
   // R108 case 2. Two climbers drop from the fence as soon as the
   // central trigger fires. The pair at the rear follows much later.
   bool wave=e.room==0x108&&e.slot>=0&&e.slot<8;
   if(wave&&(e.slot==3||e.slot==4)&&e.age<150)continue;
   if(wave&&(e.slot==5||e.slot==6)&&e.y< -600&&e.age<=30){
    float t=e.age/30.f;
    float dx=e.slot==5?2970.f:4260.f;
    e.p={-15100.f+dx*t,(e.slot==5?-24400.f+980*t:-25700.f)};
    e.y=-2400.f+2000.f*t;e.yaw=0;e.state=1;
    if(e.age==30)e.y=locomotion::ground(0,e.room,e.p,0);
    continue;
   }
   if((!boss&&!wave&&d>9500)||abs(e.y-height())>2000){e.state=0;continue;}
   auto heading=direction(e.p,h().p);
   int facing=locomotion::delta(locomotion::angle(heading)-locomotion::angle(e.yaw));
   e.yaw=heading;e.state=1;
   float reachDist=boss?1550.f:1200.f;
   bool level=int(-height()/1800)==int(-e.y/1800);
   if(holder<0&&d<reachDist&&(!e.zombie()||level&&abs(facing)<0x280)&&visible(e)){
    if(hurt||dodge){e.delay=8;continue;}
    if((in.pressed&Aim)||((in.held&Aim)&&(in.pressed&Use))){
     dodge=14;e.delay=26;note("dodge");continue;
    }
    if(e.zombie()){
     holder=i;beginGripTick(in,i);continue;
    }
    int dmg=boss?35:20;
    hurt=23;e.state=5;e.age=0;e.delay=boss?86:70;h().hp=max(0,h().hp-dmg);sound=h().hp<=0?Death:h().hp<=50?Hurt2:h().hp<=100?Hurt1:Hurt;note("damage-"+to_string(dmg));
    if(!h().hp){
     pausePage(Screen::GameOver);note("game-over");break;
    }
    continue;
   }
   static constexpr float surge[]={26,32,31,24,24,15,17,32};
   float stride=boss?(e.age<44?218.f:134.f):wave?surge[e.slot]:24.f;
   int radius=boss?480:410;
   auto advance=[&](float offset){
    Pt next=pointAt(e.p,e.yaw+offset,stride);
    auto hit=locomotion::resolve(0,e.room,e.p,next,e.y,{},radius);
    Pt q=avoidBarrel(w,e.p,hit.p,e.y,radius);
    if(wave&&dist(e.p,q)<stride*.4f)return false;
    if(holder>=0&&dist(q,h().p)<radius+450&&dist(q,h().p)<d)return false;
    for(int j=0;j<w.enemyCount;j++){
     auto&o=w.enemies[j];if(j==i||o.room!=e.room||!o.alive()||o.state==9||prone(o)&&o.age>=52)continue;
     if(dist(o.p,q)<750&&dist(o.p,q)<dist(o.p,e.p))return false;
    }
    if(beforePractice&&!practiceFree(q,e.y,radius,i,&e.p))return false;
    e.p=q;return true;
   };
   if(!advance(0)&&wave){
    float side=(e.slot%2?1.f:-1.f)*pi*.25f;
    if(!advance(side)&&!advance(-side)&&!advance(2*side))advance(-2*side);
   }
   e.y=locomotion::ground(0,e.room,e.p,e.y);
  }
  if(beforePractice&&page==Screen::Play)practiceActors(in,holder);
 }
 #include "fall_space.h"
 #include "animation.h"
 #include "defeat.h"
 #include "practice.h"
 #include "travel.h"
 #include "practice_motion.h"
 #include "practice_foe.h"
 #include "practice_special.h"
 #include "practice_hold.h"
 void tick(Input in){
  dogSounds.clear();dogBusy=0;
  for(auto&[index,d]:dogs){d.stepsThisTick=0;d.contact={};d.biteDistance=d.highGap=d.lowGap=-1;d.partnerHit=d.warning=0;}
  if(travelInput(in)||practiceInput(in)||carCameraWait())return;
  auto oldPage=page;
  int beforeShots=shotCount;
  bool hold=grabber>=0||practice.attached>=0,over=climb!=0;
  advanceTime(in);
  if(page==Screen::GameOver){if(!dogDefeat())defeatFrame();return;}
  if(page==Screen::Box){animateBox();return;}
  if(scene()){if(!openingHold)animateScene();}
  else if(oldPage==Screen::Play||oldPage==Screen::Choice||page==Screen::Play)animateLive(hold||over);
  if(!scene()&&page==Screen::Play)placeFalls();
  if(page==Screen::Play&&!dogs.empty())dogBodyContacts();
  if(shotCount!=beforeShots)emitExhaust();
  if(auxSound==Pump)emitExhaust(true);
 }
 void advanceTime(Input in){
  ++frame;event.clear();speech=-1;doorCue=nullptr;closing=false;skipVoice=false;sound=auxSound=Silent;driver.stepping=false;
  if(timer)--timer;
  if((page==Screen::Play||page==Screen::Box)&&!(story==Story::Open&&sceneTick>=4724))++propAge;
  boxLift=page==Screen::Box?min(boxLift+1,40):max(0,boxLift-1);
  if(page!=Screen::Play){++menuClock;menu(in);return;}
  ++w.elapsed;
  if(barricadeAge>=0&&barricadeAge<60)++barricadeAge;
  if(carAge>=0&&carAge<INT_MAX)++carAge;
  if(rattleAge>=0&&rattleAge<60)++rattleAge;
  if(wireAge>=0)++wireAge;
  if(story==Story::Fire){ropeStep();return;}
  if(scene()){script(in);return;}
  if(fade){
   carriedActions=in.held&~U(Up|Down|Left|Right|Run);
   --fade;if(fade==13&&pending){auto d=pending;doorCue=d;closing=true;pending=nullptr;enter(*d);if(scene())fade=0;}
   return;
  }
  // Direction, stick and running are sampled live. An action held
  // through the transition must be released before it can fire again.
  carriedActions&=in.held;
  in.held&=~carriedActions;in.pressed&=~carriedActions;
  if(hanare)--hanare;
  for(auto&n:damageCount)if(n>0)--n;
  // P10 +368 sets Damage_cnt=0x80 through Plc_ret. Skip all sources
  // of damage and player actions, including any delayed explosion.
  if(examiningVictim){victimStep();return;}
  if(blastAge>=0&&blastAge<60){++blastAge;explode();if(page==Screen::GameOver)return;}
  if(waiting){if(!--waiting)w.flags[2][7]=0;return;}
  if((climb||reach||rise)&&!beforePractice&&h().room==0x103)streetStep();
  if(climb){climbFrame();dogPartnerClock();dogContinue(in,1);return;}
  if(reach){dogPartnerClock();dogContinue(in,3);if(!--reach)pausePage(Screen::Pickup);return;}
  if(rise){--rise;dogPartnerClock();dogContinue(in,3);return;}
  if(blocked){blocked=in.held!=0;if(blocked)in={};}
  if(in.pressed&Cancel){pausePage(Screen::Pause);return;}
  if(beforePractice)dogLabInput(in);
  if(grabber>=0){
   if(!beforePractice&&h().room==0x103)streetStep();
   int holder=grabber;
   if(hurt)--hurt;
   grapple(in);
   dogPartnerClock();dogContinue(in,2);
   if(page==Screen::Play)enemies(in,holder);
   return;
  }
  if(practice.attached>=0){practicePair(in);dogPartnerClock();dogContinue(in,4);return;}
  if((in.pressed&Menu)&&!reloadTick){pausePage(Screen::Inventory);sound=Find;return;}
  if(in.pressed&MapKey){openMap();return;}
  // Pl_mv05_w1_t3 hands control back to the first idle key after the
  // last reverse key. Movement input can still replace idle immediately.
  if(lower==0&&driver.mode==0&&!in.stick&&!(in.held&(Up|Down|Left|Right|Aim)))driver.e.Move_cnt=0;
  if(lower>=0)--lower;
  if(fireAge>=0){
   ++fireAge;
   const int which=1+2*firedAngle;
   if(fireAge==1&&(fireWeapon==4||fireWeapon==19)){
    bool drum=false;lastShot=lineOfFire(fireWeapon,drum);
    bulletHit(lastShot,fireWeapon);
   }
   if(fireAge>=action::find({0,100+fireWeapon,which}).count()||
       (!(in.held&Aim)&&fireAge>(fireWeapon==4||fireWeapon==19?27:12)))fireAge=-1;
  }
  if(cool)--cool;if(kick)--kick;if(hurt)--hurt;if(dodge&&!--dodge){
   if(dogEvadeMove==13)dogEvadeTurn();
   else{dogEvadeMove=0;dogProtected=false;}
  }
  dogPartnerClock();
  if(!beforePractice){
  if(barUpdate())return;
  runFromGate();
  carScript();unlockRush();
  if(h().room==0x105&&!w.flags[3][71]&&(hitAt(w,284,false)||hitAt(w,304,false))){
   w.flags[4][33]=w.flags[3][71]=1;note("brad-yard");
  }
  if(h().room==0x106&&(h().cut==5||h().cut==10))w.flags[3][72]=1;
  if(h().room==0x108&&!w.flags[3][37]&&hitAt(w,776,false)){
   barricadeAge=0;w.flags[3][37]=1;syncFlags();note("barricade");
   for(int i=0;i<w.enemyCount;i++){
    auto&e=w.enemies[i];if(e.room==0x108)e.age=0;
   }
  }
  }
  if(dogStagger&&hurt){dogSlide();enemies(in);return;}
  dogStagger=0;
  if(hurt>12){enemies(in);return;}
  gunFrame();
  if(in.pressed&Reload){if(!beginReload())say(L"Нет подходящих патронов.");}
  if(reloadTick){enemies(in);return;}
  if((in.pressed&Use)&&!(in.held&Aim)){
   use();if(scene()||fade||page!=Screen::Play)return;
   if(climb||reach){dogContinue(in,climb?1:3);return;}
  }
  if((in.held&Aim)&&w.equipped>=0){
   ++aim;lower=-1;aimWeapon(in);
   if(!pullTrigger&&fireAge<0)gunAngle=(in.held&Up)?1:(in.held&Down)?2:0;
   in.x=in.y=0;in.stick=false;
   // pl_mv05_w1_t1 -> t2. Read attack once the raise has finished.
   if(pullTrigger){pullTrigger=false;shoot();}
   else if((in.held&Use)&&!cool&&aim>action::find({0,100+weaponId(),0}).count())pullTrigger=true;
   if(page==Screen::GameOver)return;
  }else{
   if(aim&&w.equipped>=0){lower=action::find({0,100+weaponId(),0}).count();gunAngle=0;}
   aim=0;pullTrigger=false;
  }
  auto old=h().p;
  if(dodge&&dogEvadeMove)dogEvadeStep();
  else if(dodge){auto q=pointAt(h().p,h().yaw+pi*.5f,154);h().p=locomotion::resolve(0,h().room,old,q,h().y).p;}
  else{
   if(driver.hero<0||driver.room!=h().room)driver.start(0,h(),assets.actor(),weaponId());
   if(playerPose.pose.ready)driver.pose=playerPose.pose;
   if(h().room==0x102)alleyLook();
   driver.update(assets.actor(),0,h(),in,false,false,{},weaponId());
  }
  for(int i=0;i<w.enemyCount;i++){
   auto&e=w.enemies[i];if(!e.alive()||!e.hostile()||e.room!=h().room||e.state==9||abs(height()-e.y)>1100)continue;
   if(e.type==32&&dogAir(i))continue;
   int rad=e.type==52?500:prone(e)&&e.age>=52&&e.delay>80?100:390;
   if(dist(e.p,h().p)<510+rad&&dist(e.p,h().p)<dist(e.p,old)){
    // During the stagger, solve both sides. A wall may force the zombie
    // to slide along it instead of indefinitely pinning Jill to the ramp.
    if(thrown(e)&&e.age>7){
     Pt separated=pointAt(h().p,direction(h().p,e.p),840);
     if(dist(e.p,h().p)<840)e.p=locomotion::resolve(0,e.room,e.p,separated,e.y,{},410).p;
    }
    h().p=locomotion::resolve(0,h().room,old,h().p,h().y,{int(e.p.x),int(e.p.z),rad}).p;
   }
  }
  if(beforePractice)practicePush(old);
  h().p=avoidBarrel(w,old,h().p,h().y,450);
  h().y=height();if(dist(old,h().p)>.1f)follow();
  // Pl_floor_ck samples Key (held) at a ledge reached during movement.
  // Leave doors, pickups, messages and weapons on their own edge inputs.
  if((in.held&Use)&&!(in.held&Aim)&&climbable()){beginClimb();dogContinue(in,1);return;}
  if(driver.stepping&&sound==Silent&&dist(old,h().p)>.1f){sound=Step;++steps;}
  enemies(in);
 }
};
