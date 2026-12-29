#pragma once
#include "canvas.h"
#include "classic.h"
#include "hd.h"
#include "stage.h"
#include "wire.h"
#include "fired.h"
struct View {
 Surface screen;
 AttachedFire flames;
 Pic* previous=nullptr;
 fs::path lastPage;
 unique_ptr<gd::Bitmap> paper;
 void begin(Pic&p){
  flames.count=0;
  if(&p!=previous){
   if(previous)previous->release();
   p.decode();hd.view(p);previous=&p;
  }
  screen.begin(p);
 }
 const Model* weapon(Game&g){
  if(!g.weaponVisible())return nullptr;
  int id=g.weaponId();if(id==18)id=3;if(id==19)id=4;
  return assets.objects.contains(id)?&assets.objects.at(id):nullptr;
 }
 #include "cerberus_pool.h"
 void actor(int type,V at,float yaw,const Performer&sp,const Model*hand=nullptr,const Enemy*e=nullptr,const Game::Dog*dog=nullptr){
  int token=sp.token>=0?sp.token:actorModel(type);if(token<0||!sp.pose.ready)return;
  auto&m=assets.models.at(token);
  // A camera can lie inside the silhouette with the skeleton behind it.
  // In the calibrated close-up use the original per-primitive OT depth.
  // Keep the original near limit at the front of a dog's 600-unit body.
  if(!(screen.cam->physical==0x10d&&screen.cam->cut==9)&&screen.cam->project(at).z<240+(dog?600:0))return;
  if(!at.x&&!at.z&&type!=0)return;
  if(dog){
   auto ground=at;ground.y+=dog->air;
   if(e&&dog->pool)dogPool(*e,*dog);
   else screen.shadow(ground,600.f);
   if(dog->detached&&dog->flyTime<30){
    int t=dog->flyTime,n=min(8,t);
    auto shift=locomotion::mulQ(locomotion::bodyYaw(0,dog->fragmentYaw),
              {float(n*800-50*n*(n-1)),float(-150*t+5*t*(t-1)),0});
    screen.drawModel(m,dog->fragments+shift,dog->fragmentYaw,0,0,{1,1,1},1,&dog->fragmentPose,nullptr,nullptr,true);
    if((dog->pieces&Game::dogTailMask)&&t<20){
     auto tail=dog->fragmentPose;tail.show=Game::dogTailMask;
     auto spin=locomotion::rotation(0,{0,0,locomotion::rad(t*256)});
     tail.joints[0]=locomotion::compose(spin,tail.joints[0]);
     auto delta=locomotion::mulQ(locomotion::bodyYaw(0,dog->fragmentYaw),{float(t*50),0,0});
     screen.drawModel(m,dog->fragments+delta,dog->fragmentYaw,0,0,{1,1,1},1,&tail,nullptr,nullptr,true);
    }
   }
  }else if(e&&e->room==0x102&&e->streetWoman()){
   // R102 P8 +300: a larger, reddish ground shadow under the body.
   screen.shadow(at,1000.f,0x500907);
  }else if(type!=45)screen.shadow(at+sp.pose.support,type==52?530.f:350.f);
  const Pose*pose=&sp.pose;Pose tilted;
  if(sp.pitch||sp.roll){
   auto tilt=locomotion::rotation(0,{locomotion::rad(sp.pitch),0,locomotion::rad(sp.roll)});
   tilted=sp.pose;tilted.origin=locomotion::mulQ(tilt,tilted.origin);
   tilted.joints[0]=locomotion::compose(tilt,tilted.joints[0]);pose=&tilted;
  }
  if(e&&((dog&&(dog->fire||dog->re3&&dog->element==3))||AttachedFire::active(*e))){
   if(pose!=&tilted){tilted=*pose;pose=&tilted;}
   flames.attach(*e,m,tilted,at,yaw,dog&&(dog->fire||dog->re3&&dog->element==3));
  }
  screen.drawModel(m,at,yaw,0,0,{1,1,1},1,pose,hand,nullptr,dog!=nullptr);
 }
 void letterbox(Canvas&c,int pixels=58){c.block(0,0,W,float(pixels),0xff000000);c.block(0,H-pixels,W,float(pixels),0xff000000);}
 void scene(Game&g){
  if(stage::opening(screen,g))return;
  auto shot=dataSet.at(g.sequence,g.poseTick());
  const auto&cast=g.visibleCast();
  // Cut request and active camera differ during the entrance explosion.
  // Show the door in cut 10 on the first flash, before PLD 20 starts.
  if(g.story==Story::Open&&shot.cut==10&&g.sceneTick<4460)shot.cut=12;
  // R10D proc11 +1760. The active matrix follows the cut request at 6338.
  if(g.story==Story::Alley&&g.sceneTick>=6323&&g.sceneTick<6338)shot.cut=8;
  bool runIn=g.story==Story::RunIn;
  if(runIn)shot.cut=g.h().cut;
  auto&room=assets.rooms.at(shot.room);
  begin(room.pics.at(shot.cut));
  stage::before(screen,g);
  if(g.h().room==shot.room)drawDrum(g);
  for(auto&[id,a]:shot.actors){
   if(runIn){
    auto&h=g.h();
    if(id==-1){a.p={h.p.x,h.y,h.p.z};a.yaw=h.yaw;}
    if(a.type==52){
     for(int i=0;i<g.w.enemyCount;i++)if(g.w.enemies[i].type==52){
      auto&e=g.w.enemies[i];a.p={e.p.x,e.y,e.p.z};a.yaw=e.yaw;
     }
    }
   }
   if(!cast.contains(id))continue;
   if(g.story==Story::BradGate&&g.sceneTick<23500&&id>=0)continue;
   // These actors stand behind the opaque storefront in the two
   // exterior shots. Their floor is outside both visible room zones.
   if(g.story==Story::Open&&(shot.cut==11||shot.cut==12)&&id>=0&&id<3)continue;
   const Enemy*e=nullptr;
   if(g.story==Story::Open&&id>=0)for(int i=0;i<g.w.enemyCount;i++){
    auto&v=g.w.enemies[i];
    if(v.room==shot.room&&v.slot==id){e=&v;break;}
   }
   actor(a.type,a.p,a.yaw,cast.at(id),id==-1?weapon(g):nullptr,e);
  }
  flames.paint(screen,g);
  stage::after(screen,g);
  wire::gate(screen,g.wireAge);wire::bodies(screen,g);
  // R10D proc11 +1786, Fade_trans ABR2. The count increments at 30 Hz
  // on the source's 60 Hz clock. Subtract the same level from each channel.
  if(g.story==Story::Alley&&g.sceneTick>6601){
   const int count=clamp((g.sceneTick-6600)/2,0,48);
   const int level=255*count/48;
   for(auto&pixel:screen.pixels){
    auto shade=[&](int bit)->U{return U(max(0,int((pixel>>bit)&255)-level))<<bit;};
    pixel=0xff000000u|shade(16)|shade(8)|shade(0);
   }
  }
  if(g.story!=Story::Fire){Canvas c(screen);letterbox(c);}

 }
 #include "debris.h"
 void drawDrum(Game&g){
  auto b=barrel(g.h().room);if(!b)return;
  bool spent=g.w.omFlags[b->flag]!=0;
  if(spent&&g.blastAge<0)return; // SCE_OM_SET omits it on re-entry
  V base{b->center.x,0,b->center.z};
  if(spent&&g.blastAge>=2){scatter(*b,base,g.blastAge);return;}
  screen.shadow(base,630);
  screen.drawModel(assets.objects.at(b->token()),base,locomotion::rad(b->yaw),0,0);
 }
 void drawBlast(Game&g){
  if(!barrel(g.h().room)||g.blastAge<0||g.blastAge>=8)return;
  // Esp_34 requests a white fade for eight steps. ESP 0C itself is
  // drawn with the other room particles by stage::after.
  for(auto&pixel:screen.pixels)pixel=mix(pixel,0xffffffff,168-g.blastAge*21);
 }
 void drawItems(Game&g){
  drawDrum(g);
  for(auto&t:dataSet.triggers)if(available(g.w,t)){
   if(t.src==0x101&&t.pc==258)continue;
   int token=(t.src<<8)|t.object;
   V mid{};auto it=assets.placements.find(token);
   if(t.object!=128&&it!=assets.placements.end()&&assets.objects.contains(token)){
    auto p=it->second;
    if(t.src==0x107&&t.object==3&&g.h().cut==1){p.x=-19377;p.y=-2900;p.z=-17273;}
    mid={float(p.x),float(p.y),float(p.z)};
    Pose obj{};obj.ready=true;
    obj.joints[0]=locomotion::rotation(0,{locomotion::rad(p.pitch),locomotion::rad(p.yaw),locomotion::rad(p.roll)});
    screen.drawModel(assets.objects.at(token),mid,0,0,0,{1,1,1},1,&obj);
    if(!(t.flags&128))continue;
    mid.y-=90;
   }else{
    if(!(t.flags&128))continue;
    for(auto a:t.area.a)mid=mid+a*.25f;
    mid.y=-1800.f*t.floor-((t.flags&1)?120:790);
   }
   auto v=screen.cam->project(mid);
   if(v.z<1000||v.z>16000||v.x<10||v.x>=W-10||v.y<10||v.y>=H-10)continue;
   int x=int(v.x),y=int(v.y);if(screen.z[y*SW+x]<v.z-100)continue;
   float t1=fmodf(g.frame*.017f+t.bit*.38f,1.f);if(t1>.32f)continue;
   int power=int(240*sinf(pi*t1/.32f));
   for(int k=-6;k<=6;k++){
    int a=power/(1+abs(k));auto blend=[&](int i){screen.pixels[i]=mix(screen.pixels[i],0xffffecc3,a);};
    blend(y*W+x+k);blend((y+k)*W+x);
   }
  }
 }
 void actors(Game&g){
  auto&h=g.h();auto&w=g.w;
  begin(g.room().pics.at(g.carDisplayCut()));
  stage::before(screen,g);
  drawItems(g);
  for(int i=0;i<w.enemyCount;i++){
   auto&e=w.enemies[i];if(e.room!=h.room||e.state==9)continue;
   // R103 P3 changed the logical flags, but the outgoing shot still
   // contains the sealed car until the close-up becomes visible.
   if(e.slot==1&&g.holdingCarApproach())continue;
   // Joint_trans2 and Ccut_search use the first VCUT of the active
   // picture. The ordinary RE3 zombie cast lacks the 0x40 override.
   // Test before shadow and fire attachment. No simulation state changes.
   // Room-scripted takes use their own visibility and transfer timing.
   bool staged=(e.room==0x103&&e.slot==1&&g.carAge>=0&&g.carAge<=Game::carReturnLast)
               ||(e.room==0x107&&g.barTick);
   if(e.zombie()&&e.room!=Hall&&!staged){
    const auto&bounds=g.room().extents;
    auto zone=find_if(bounds.begin(),bounds.end(),[&](const Zone&z){return z.src==screen.cam->cut;});
    if(zone!=bounds.end()&&!zone->hit({e.p.x,e.y,e.p.z}))continue;
   }
   if(e.room==0x10d&&e.slot==2)continue;
   if(e.room==0x104&&(!w.flags[3][27]||e.type==83&&g.bradRun<0))continue;
   if(e.type==83&&e.room==0x105&&w.flags[3][71])continue;
   if(!g.cast.contains(i))continue;
   auto&visual=g.cast.at(i);
   actor(e.type,{e.p.x,e.y-g.dogAir(i),e.p.z},e.yaw,visual,nullptr,&e,g.dogs.contains(i)?&g.dogs.at(i):nullptr);
  }
  for(auto&[id,a]:g.practice.actors){
   auto&e=a.body;
   if(!a.hidden&&g.practiceZone(e.p)){
    auto*dog=g.dogs.contains(id)?&g.dogs.at(id):nullptr;
    actor(e.type,{e.p.x,e.y-a.altitude,e.p.z},e.yaw,g.cast.at(id),nullptr,dog?&e:nullptr,dog);
   }
  }
  V at{h.p.x,g.height(),h.p.z};
  V foot=at;
  // The climb changes the logical floor while the leading foot is still
  // clearing the lip. Transfer the ground spot across the supporting steps.
  if(g.climb&&g.climbPhase==1){
   float t=clamp((g.climbKey-27.f)/12.f,0.f,1.f);
   foot.y=g.climbGround-1800.f*t;
  }else if(g.climb&&g.climbPhase==3){
   foot.y=g.climbGround;
  }
  screen.shadow(foot,435,0x050502,g.climb&&!g.descent);
  if(g.beforePractice&&g.dogBuddy.active){
   auto&b=g.dogBuddy;V point{b.p.x,b.y,b.p.z};auto pose=g.dogActorPose(b.model,true);
   screen.shadow(point,390);
   screen.drawModel(assets.dogActor(b.model),point,b.yaw,2,g.frame,{1,1,1},1,&pose);
  }
  if(g.beforePractice&&g.dogHero){
   auto pose=g.dogActorPose(g.dogHero);
   screen.drawModel(assets.dogActor(g.dogHero),at,h.yaw,2,g.frame,{1,1,1},1,&pose);
  }else screen.drawModel(assets.actor(),at,h.yaw,2,g.frame,{1,1,1},1,&g.playerPose.pose,weapon(g));
  drawBlast(g);
  flames.paint(screen,g);
  stage::after(screen,g);
  wire::gate(screen,g.wireAge);wire::bodies(screen,g);
 }
 #include "statusview.h"
 #include "practiceview.h"
 #include "travelview.h"
 #include "statusmap.h"
 static void question(Canvas&c,wstring title,bool no){
  classic::bank.load(dataDir);
  classic::Painter p(c.g);
  p.panel(26,158,268,67);
  c.label(title,101,492,26,ivory,4,753,1,86);
  p.block(no?161:96,199,62,18,0xff781f18);
  c.label(L"Да",288,604,24,no?grey:ivory,4,186,1);
  c.label(L"Нет",483,604,24,no?ivory:grey,4,186,1);
 }
 void overlay(Game&g){
  Canvas c(screen);auto&w=g.w;
  if(g.travel.browser){travelPanel(c,g);return;}
  if(g.beforeTravel&&!g.beforePractice&&g.page==Screen::Play&&!g.scene())travelBadge(c,g);
  if(g.practice.browser){practicePanel(c,g);return;}
  if(g.beforePractice&&g.page==Screen::Play){
   c.block(20,18,415,36,0xcb060b0c);
   c.label(L"F2   Враги     Backspace   вернуть мир",34,23,18,gold,0,390);
  }
  if(g.fade){
   if(stage::door(screen,g))return;
   float t=clamp01(1-abs(g.fade-13)/13.f);c.block(0,0,W,H,U(t*255)<<24);return;
  }
  if(g.page==Screen::Choice){
   letterbox(c);c.grad(0,390,W,278,0x00000000,0xef090707,true);
   c.label(L"ПРИНЯТЬ РЕШЕНИЕ",80,440,17,brick,1);
   for(int i=0;i<2;i++){
    float y=479+i*55.f;if(i==g.cursor)c.grad(75,y,522,50,0xe4751a18,0x114d1312);
    c.label(i?L"Бежать в участок":L"Сразиться с чудовищем",94,y+6,26,i==g.cursor?gold:ivory,4);
   }
   c.block(75,604,809,5,0xff332729);c.block(75,604,809.f*clamp01((428-g.choiceTick)/225.f),5,brick);
   if(g.choiceTick>=203)c.label(L"↑ ↓   Выбор            Enter   Подтвердить",75,620,19,ivory);
   return;
  }
  if(g.page==Screen::Play){
   wstring hint;
   if(auto t=g.target(2))hint=fieldDocument(t->item)||t->item==164?L"Прочитать":L"Осмотреть";
   else if(g.target(8))hint=L"Печатная машинка";
   else if(g.target(9))hint=L"Ящик";
   else if(g.climbable())hint=g.ledge()==8?L"Спуститься":L"Подняться";
   else if(g.h().room==0x104&&!w.flags[3][27]&&hitAt(w,1034))hint=L"Открыть";
   else if(g.doorAt())hint=L"Открыть";
   else if(auto t=g.target(4);t&&details.line(t->src,t->pc))hint=L"Осмотреть";
   if(g.timer>0&&!g.message.empty())hint=g.message;else if(!hint.empty())hint=L"E    "+hint;
   if(!hint.empty()&&!g.reach&&!g.climb&&!g.rise){
    c.grad(0,608,W,112,0x00000000,0xe0000000,true);
    c.label(hint,34,652,23,ivory,0,892,1,60);
   }
   if(g.hurt>16)c.block(0,0,W,H,U(g.hurt-16)*0x07000000|0x860807);
   return;
  }
  if(g.page==Screen::Inspection&&g.examiningVictim){
   c.label(g.inspection->front(),96,546,34,ivory,0,792,0,128);
   return;
  }
  if(g.page==Screen::Inspection&&g.inspection){
   c.block(74,462,812,198,0xed080f12);c.line(74,462,886,462,0xffac946a);
   c.label(g.inspection->at(g.detailPage),108,480,26,ivory,4,744,0,124);
   bool more=g.detailPage+1<int(g.inspection->size());
   c.label(more?L"Enter     Дальше":L"Enter     Закрыть",112,611,19,gold,0,732,2);
   return;
  }
  if(g.page==Screen::GameOver){
   if(g.falling())return;
   c.block(0,0,W,H,0xe5000000);
   c.label(L"GAME OVER",0,267,71,0xffb74b3e,4,W,1,110);
   c.label(g.beforePractice?L"Enter    Завершить тест и вернуть комнату":g.beforeTravel?L"Enter    Завершить перемещения и вернуться в игру":L"Enter    Вернуться в главное меню",0,468,22,ivory,0,W,1);return;
  }
  if(g.page==Screen::Pickup){classic::bank.load(dataDir);inspectPickup(c,g);return;}
  if(g.page==Screen::Overwrite){savePage(c,g);return;}
  if(g.page==Screen::Discard){
   classic::bank.load(dataDir);classic::Painter p(c.g);
   p.message(classic::bank.prompt[16],34,185,0,0,g.promptPage);
   if(g.promptPage)yesNo(p,g.choiceNo,212,201);
   return;
  }
  if(g.page==Screen::Pause){
   c.block(0,0,W,H,0x91000000);
   c.label(L"Paused",0,315,38,ivory,4,W,1,62);
   question(c,L"Вернуться в главное меню без сохранения?",!g.cursor);return;
  }
  if(g.page==Screen::Box&&g.boxLift<40)return;
  classic::bank.load(dataDir);
  if(g.page==Screen::Inventory||g.page==Screen::Combine){inventory(c,g);return;}
  if(g.page==Screen::Map){drawMap(c,g);return;}
  if(g.page==Screen::Box){boxes(c,g);return;}
  if(g.page==Screen::Files){
   if(g.archive){archivePanel(c,g);return;}
   c.g.Clear(gd::Color(0xff080808));
   int pages=details.pageCount(g.cursor);
   if(pages){
    auto&leaf=details.files.at(g.cursor).at(g.detailPage);
    if(lastPage!=leaf.file){
     lastPage=leaf.file;
     paper=make_unique<gd::Bitmap>(leaf.file.c_str());
     if(paper->GetLastStatus()!=gd::Ok||paper->GetWidth()!=leaf.width||paper->GetHeight()!=leaf.height)paper.reset();
    }
    if(paper){
     c.g.SetInterpolationMode(gd::InterpolationModeNearestNeighbor);
     c.g.SetPixelOffsetMode(gd::PixelOffsetModeHalf);
     c.g.DrawImage(paper.get(),80,30,800,600);
    }
   }else caption(c,L"Нет прочитанных документов.",40,90,254);
   if(pages)caption(c,itemName(g.cursor)+L"      "+to_wstring(g.detailPage+1)+L" / "+to_wstring(pages),30,211,255,25);
   controls(c,L"← →    Страницы          ↑ ↓    Документы          Esc    Закрыть");
   return;
  }
  if(g.page==Screen::Typewriter)savePage(c,g);
 }
 void render(Game&g){
  // Cut 6 is an isolated view of the knot. The fallen barrier and
  // characters are outside its field (R108 P8–P10).
  if(g.story==Story::Fire||g.ropeLastImage()){
   begin(g.room().pics.at(6));
   wire::closeup(screen,g.story==Story::Fire?min(g.sceneTick,54532):54532);
   return;
  }
  if(g.ropeKind){
   if(g.h().cut!=6){
    if(g.ropeKind==66)fill(screen.pixels.begin(),screen.pixels.end(),0xff000000u);
    else actors(g);
    return;
   }
   begin(g.room().pics.at(6));
   if(g.ropeKind==66&&g.ropeClock<24){wire::closeup(screen,54336+g.ropeClock*2);return;}
   Canvas c(screen);c.label(g.inspection->at(g.detailPage),96,546,34,ivory,0,792,0,128);
   return;
  }
  if(g.scene())scene(g);
  else {actors(g);overlay(g);}
 }
};
