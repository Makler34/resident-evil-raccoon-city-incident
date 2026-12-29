#pragma once
// Included inside stage. CORE00 ESP 03, em_sub.c and esp_r.c. No emulator,
// replay images or game RNG calls. Positions here use RDT world coordinates.
namespace smoke {
struct Source{int proc,pc,sub,pal,size;V at;int yaw;};
struct Wave{int first,sub,pal,angle,y,ax,ay,vx,vy;};
struct Library{
 vector<Wave> waves;
 map<int,Flame> clips;
 map<int,vector<Source>> sources;
 Library(){
  auto raw=readAll(dataDir/"smoke.pack");Read r{raw};
  readClips(r,clips);
  if(r.i()!=0||!r.s.empty()||clips.size()!=4)throw runtime_error("CORE00 ESP 03");
  auto spray=readAll(dataDir/"spray.pack");Read water{spray};
  readClips(water,clips);
  if(water.i()!=0||!water.s.empty()||clips.size()!=6||clips.at(0x10a1c).frames.size()!=10||
     clips.at(0x10a0e).frames.size()!=8)throw runtime_error("R10A water");
  for(int n=0;n<4;n++)if(clips.at(0x300+n).frames.size()!=16)throw runtime_error("Smoke frames");
  auto drum=readAll(dataDir/"barrel_fx.pack");Read blast{drum};
  readClips(blast,clips);
  if(blast.i()!=0||!blast.s.empty()||clips.size()!=14)throw runtime_error("Drum ESP");
  for(int room:{0x103,0x108})for(int sub=8;sub<=11;sub++)
   if(clips.at(room*256+sub).frames.size()!=(sub==11?6:16))throw runtime_error("Drum frames");
  auto shot=readAll(dataDir/"combat.pack");Read gun{shot};
  readClips(gun,clips);
  if(gun.i()!=0||!gun.s.empty()||clips.size()!=20)throw runtime_error("CORE00 weapon effects");
  constexpr int counts[]={14,3,4,8,8,8};
  for(int i=0;i<6;i++)if(clips.at(0x40000+i).frames.size()!=counts[i])throw runtime_error("Weapon effect frames");
  ifstream tbl(dataDir/"barrel_fx.tsv");Wave entry;
  while(tbl>>entry.first>>entry.sub>>entry.pal>>entry.angle>>entry.y>>entry.ax>>entry.ay>>entry.vx>>entry.vy)
   waves.push_back(entry);
  if(!tbl.eof()||waves.size()!=22)throw runtime_error("Esp34_tbl0");
  ifstream f(dataDir/"smoke.tsv");
  int room,count=0;Source p;
  while(f>>room>>p.proc>>p.pc>>p.sub>>p.pal>>p.size>>p.at.x>>p.at.y>>p.at.z>>p.yaw){
   if(p.size<=0||p.size>65535||p.pal<0||p.pal>3)throw runtime_error("ESP header");
   sources[room].push_back(p);++count;
  }
  if(!f.eof()||count!=50)throw runtime_error("ESP commands");
  auto dog=readAll(dataDir/"cerberus-fx.pack");Read dogData{dog};
  readClips(dogData,clips);
  if(!dogData.s.empty()||clips.size()!=24)throw runtime_error("EM20 effects");
  auto drops=readAll(dataDir/"cerberus-drops.pack");Read dogDrops{drops};
  readClips(dogDrops,clips);
  if(!dogDrops.s.empty()||clips.size()!=28)throw runtime_error("EM20 ESP00");
  for(int n=0;n<4;++n)if(clips.at(0x60000+n).frames.size()!=(n&1?5:14))throw runtime_error("EM20 wound");
  constexpr int expected[]={3,3,8,10};
  for(int n=0;n<4;++n)if(clips.at(0x50000+n).frames.size()!=expected[n])throw runtime_error("EM20 tile count");
 }
};
struct Particle{V center;int frame,pal,size,abr;const Emitter*flame=nullptr;};
inline void paint(Surface&s,const Library&lib,const Particle&p){
 auto&clip=lib.clips.at(p.pal>3?p.pal:0x300+p.pal);
 auto&tile=clip.frames[p.frame];
 // trans.c:157. Quantise size in sixteenths of a PS1 pixel.
 int depth=int(p.center.z);
 int q=int((int64_t(tile.side)*p.size*int(s.cam->focus))/(min(32767,depth)*16));
 if(q<=0)return;
 float scale=float(q)*S/(16*tile.side);
 float left=p.center.x+tile.x*scale,top=p.center.y+tile.y*scale;
 int x0=max(0,int(floorf(left))),x1=min(SW,int(ceilf(left+tile.side*scale)));
 int y0=max(0,int(floorf(top))),y1=min(H,int(ceilf(top+tile.side*scale)));
 if(x0>=x1||y0>=y1)return;
 int layer=depth&~31;
 for(int y=y0;y<y1;++y){
  int v=int(floorf((y+.5f-top)/scale));
  if(v<0||v>=tile.side)continue;
  for(int x=x0;x<x1;++x){
   int u=int(floorf((x+.5f-left)/scale));
   if(u<0||u>=tile.side||s.z[y*SW+x]<=layer)continue;
   int slot=tile.indices[v*tile.side+u];if(!slot)continue;
   auto&dst=s.pixels[y*W+x];U c=clip.palette[slot];
   // PS1 ABR 2 subtracts a CLUT colour. The flash uses 1 and 3.
   auto apply=[&](int bit)->U{
    int b=(dst>>bit)&255,f=(c>>bit)&255;
    return U(p.abr==4?f:p.abr==0?(b+f)/2:p.abr==2?max(0,b-f):min(255,b+(p.abr==3?f/4:f)))<<bit;
   };
   dst=0xff000000u|apply(16)|apply(8)|apply(0);
  }
 }
}
struct Stream{
 U state;
 int next(){state^=state<<13;state^=state>>17;state^=state<<5;return int(state&255);}
 int jitter(){return int(int8_t(next()))%10;}
};
#include "spray.h"
struct System{
 Surface&s;
 vector<Particle> effects;
 // Time is in 30 Hz effect updates, not display refreshes. Only reconstruct
 // the active 16-frame tail. Opening the inventory cannot advance it.
 void child(const Source&p,int sub,int pal,int startSize,int age,int serial=0){
  if(age<0||age>=16)return;
  Stream rng{0x9e3779b9u*unsigned(p.pc)+0x85ebca6bu*unsigned(serial)+unsigned(sub)};
  int size=startSize,yaw=p.yaw,frame=age,abr=2,grow=256;
  int vx=0,vy=0,ax=0,ay=0;
  bool fixed=false;
  switch(sub){
   case 0x13:case 0x27:case 0x4d:{
    if(sub!=0x4d){size+=rng.next()*4;yaw+=rng.next()-128;}
    int x=sub==0x13?40:sub==0x27?80:30;
    int y=sub==0x13?-80:sub==0x27?-40:-30;
    vx=((x+rng.jitter())*size)>>12;vy=((y+rng.jitter())*size)>>12;
    ax=(-2*size)>>12;ay=-2;frame+=rng.next()&3;
    break;
   }
   case 0x1f:
    yaw+=int8_t(rng.next());vx=((150+rng.jitter())*size)>>12;
    vy=(((-5*size)>>12)*size)>>12;ax=(-2*size)>>12;ay=(-size)>>12;
    grow=80;abr=1;break;
   case 8:case 9:case 10:
    // The car, rear wall and last barricade point hit on the first update.
    fixed=p.pc==1112||p.pc==4320||p.pc==4354||p.pc==4420||p.at.x==-24395;
    if(sub==8){frame+=rng.next()&1;ay=-3;grow=80;}
    if(sub==9){frame+=3+(rng.next()&1);ay=-3;grow=64;abr=1;}
    if(sub==10){
     constexpr int seq[]={5,6,8,9,11,12,13,14};
     if(age>=8)return;
     frame=seq[age];abr=3;
    }
    break;
   default:return;
  }
  if(frame>=16)return;
  int dx=0,dy=0;
  if(!fixed)for(int j=0;j<=age;j++){
   if(j)size+=(int(int16_t(size))*grow)>>12;
   dx+=vx;dy+=vy;vx+=ax;vy+=ay;
  }
  float a=yaw*(tau/4096.f);
  V center=s.cam->project(p.at+V{cosf(a)*dx,float(dy),-sinf(a)*dx});
  if(center.z>=512)effects.push_back({center,frame,pal,size,abr});
 }
 // SLUS-00923 CORE00.ESP +1AC8, +1B4C, +1B78. EM20 selects
 // CLUT 0 and Tpage 0x1F | 0x60 (ABR 3) for acid and cold mist.
 // Age includes the first Esp_speed_add. Keep noise out of game RNG.
 void dogMist(V origin,int yaw,int sub,int size,int age,U seed){
  Stream rng{seed};
  int dir=yaw+rng.next();
  auto puff=[&](int t,int zoom,int heading,bool slow){
   int frame=(rng.next()&3)+(slow?1+t/2:t);
   int vx=(((slow?30:40)+rng.jitter())*zoom)>>12;
   int vy=(((slow?-40:-80)+rng.jitter())*zoom)>>12;
   if(frame>=16)return;
   int ay=slow?-1:-2,ax=(ay*zoom)>>12,dx=0,dy=0;
   for(int k=0;k<=t;k++){
    if(k)zoom+=(zoom*(slow?32:256))>>12;
    dx+=vx;dy+=vy;vx+=ax;vy+=ay;
   }
   V offset=locomotion::mulQ(locomotion::bodyYaw(0,locomotion::rad(heading)),{float(dx),float(dy),0});
   auto c=s.cam->project(origin+offset);
   if(c.z>=512)effects.push_back({c,frame,0,zoom,3});
  };
  if(sub==0x15){puff(age,size,dir,false);return;}
  // A nonlethal freeze uses Esp_04/2 emitting 03/19 every six ticks.
  // Its counter starts shrinking the source after the initial 16 ticks.
  for(int birth=0;birth<=age;birth+=6){
   int base=size-((max(0,birth-15)*48*size)>>12);
   if(base<=0x300)break;
   int zoom=base+rng.next()*4;
   int heading=dir+((rng.next()-128)>>5);
   puff(age-birth,zoom,heading,true);
  }
 }
 void plume(const Source&p,int age,int end=INT_MAX){
  if(age<0)return;
  // 03:3A warms up the generator. Sce_espr_kill stops new births only.
  for(int j=age%6;j<=min(15,age);j+=6){
   if(age-j>=end)continue;
   child(p,p.sub==0x26?0x27:0x13,p.pal,p.size,j,(age-j)/6);
  }
 }
 void blast(const Source&p,int age){
  if(age<0||age>=21)return;
  if(p.sub==2){
   child(p,9,3,p.size*4,age);
   child(p,10,3,p.size*5,age);
   child(p,8,1,p.size*17/4,age-2);
  }else if(p.sub==4){
   for(int j=0;j<5;++j)child(p,0x1f,3,((0x3000-2000*j)*p.size)>>12,age-j,j);
  }else child(p,p.sub,p.pal,p.size,age);
 }
 static int explosionTick(int pc){
  if(pc==4300)return 4434;
  if(pc<=4336)return 4456;
  if(pc<=4370)return 4458;
  if(pc<=4420)return 4460;
  if(pc==4438)return 4462;
  if(pc<=4484)return 4464;
  if(pc<=4534)return 4466;
  return 4468;
 }
 void drum(const Library&lib,const Drum&b,int age,const Game&g){
  // Esp_34: one low flash and Esp34_tbl0 from this disc. Collision,
  // damage, the enemy's fire flag and the inventory stay on the game clock.
  if(age<0||age>28)return;
  int token=b.room*256;
  if(age<12){
   V center=s.cam->project({b.center.x,-500,b.center.z});
   if(center.z>=512)effects.push_back({center,age/2,token+11,34096,3});
  }
  Stream rng{0x85ebca6bu*unsigned(b.flag+1)};
  // em_sub.c:2155. A full 96-slot pool drops late requests. Approximate
  // the reservations of the enemy effects still outside this renderer
  // using the six-victim PS1 observation (R108 t53904..53916).
  int victims=0;
  for(int i=0;i<g.w.enemyCount;i++){
   auto&e=g.w.enemies[i];
   if(e.room==b.room&&e.slot>=0&&e.slot<31&&!e.hp&&(g.blastHit&(1u<<e.slot)))victims++;
  }
  int places=max(0,96-5-13*victims-(victims+1)/2);
  for(const auto&w:lib.waves){
   if(w.first<=age&&places--<=0)break;
   int initial=16384+32*int(int8_t(rng.next()));
   float yaw=(b.yaw+2*int(int8_t(rng.next()))+682*w.angle)*(tau/4096.f);
   int vx=((w.vx+int(int8_t(rng.next()))%2)*initial)>>12;
   int vy=((w.vy+int(int8_t(rng.next()))%2)*initial)>>12;
   int ax=(w.ax*initial)>>12,ay=w.ay;
   int n=age-w.first,frame=n+(rng.next()&1);
   if(n<0)continue;
   if(frame>10)frame=11+(frame-11)/2;
   if(frame>=16)continue;
   int x=(n+1)*vx+n*(n+1)/2*ax,y=w.y-1000+(n+1)*vy+n*(n+1)/2*ay;
   V point{b.center.x+cosf(yaw)*x,float(y),b.center.z-sinf(yaw)*x};
   V center=s.cam->project(point);if(center.z<512)continue;
   int size=n<2?initial>>(2-n):initial-(n-2)*(initial>>8);
   int slot=w.sub==8?8:8+w.pal;
   effects.push_back({center,frame,token+slot,(size*4596)>>12,w.sub==8?1:2});
  }
 }
 #include "shotfx.h"
 void weapon(const Game::Exhaust&shot,int n){
  int age=n-shot.at;
  if(shot.at<0||age<0||age>=14)return;
  // PLW03 calls pl_w02_t2_move, PLW04 calls pl_w03_t2_move.
  // Shotgun ejection is a later hand transform. ESP 03:00 and 03:07 are
  // additive at quarter intensity, unlike the soot above a fire.
  Stream rng{0x85ebca6bu*unsigned(shot.at+1)};
  bool shotgun=shot.weapon==4,eject=shot.weapon==-4;
  for(int j=0;j<(shotgun?2:1);j++){
   int frame=age+2+(rng.next()&1);
   if(frame>=16)continue;
   int size=shotgun?(j?13312:11520):4096;
   int vx=eject?20:(2*size)>>12;
   int vy=(((eject?-40:j?45:28)+int(int8_t(rng.next()))%5)*size)>>12;
   int x=shotgun?130:eject?200:100,y=shotgun?(j?1600:1000):eject?510:350;
   V at=shot.origin+shot.hand*V{float(x+vx*(age+1)),float(y+vy*(age+1)),0};
   V center=s.cam->project(at);
   for(int k=0;k<age;k++)size+=int(int16_t(size))>>4;
   if(center.z>=512)effects.push_back({center,frame,0,size,3});
  }
 }
 void add(const Source&p,const Game&g){
  int t=g.pictureTick(),n=g.propAge;
  switch(s.cam->physical){
   case 0x10d:
    if(p.proc==40){
     // PS1 display lags the effect update by two 30 Hz steps.
     if(g.story!=Story::Open||t<4460)return;
     t-=4;
     if(t<explosionTick(p.pc))return;
     int first=explosionTick(p.pc);
     blast(p,first==4434?(t<4456?0:1+(t-4456)/2):(t-first)/2);
    }else{
     // Camera changes pause ESP. The first four cells run before the
     // fifth one is created. Keep the streams alive after player control.
     auto steps=[](int t){
      int age=(t-4134)/2;
      for(auto pair:{make_pair(4134,4150),make_pair(4268,4284),make_pair(4402,4434),make_pair(4434,4456)})
       age-=clamp((t-pair.first)/2,0,(pair.second-pair.first)/2-1);
      return age;
     };
     int age=g.story==Story::Open?steps(t):steps(4724)+max(0,g.sceneTick>=4724?n-(4724-3634)/2:n);
     plume(p,age-(p.proc==39?steps(4402):0));
    }
    break;
   case 0x103:
    if(p.pc==1026)plume(p,n);
    if(g.holdingCarApproach())break;
    // P2 re-entry and P3 opening are mutually exclusive.
    if(p.pc==1008&&g.carAge<0&&g.w.flags[3][7])plume(p,n);
    if(p.pc==1096&&g.carAge>=0)plume(p,g.carSmokeAge());
    if(p.pc==1112&&g.carAge>=0)child(p,8,1,p.size,g.carSmokeAge());
    break;
   case 0x106:case 0x109:case 0x10a:plume(p,n);break;
   case 0x108:
    if(p.proc==9){
     if(g.story==Story::Fire||g.wireAge>=0){
      int first=p.pc==1884?54440:54410;
      int life=(54530-first)/2;
      int age=g.wireAge<0?(t-first)/2:life+g.wireAge;
      if(age>=0&&age<life+16)plume(p,age+20,life+20);
     }
    }else if(g.barricadeAge>=0){
     // P12, P19 and P21 are alternate calls to the same three locations.
     // The current route takes the +776 trigger and P21.
     if(p.proc==17)blast(p,g.barricadeAge-(p.sub==9?25:33));
     if(p.proc==21)blast(p,g.barricadeAge-43);
    }
    break;
  }
 }
};
inline void draw(Surface&s,const Game&g){
 static const Library lib;
 auto it=lib.sources.find(s.cam->physical);
 System system{s,{}};
 if(it!=lib.sources.end())for(const auto&p:it->second)system.add(p,g);
 if(!g.scene()){
  for(const auto&shot:g.exhaust)system.weapon(shot,g.propAge);
  system.ordnance(g);
  // EM20 Set_blood, types 7..12 and 14. Keep the local emitters in
  // world space, using the exact same sampled matrices as the model.
  for(auto&[index,d]:g.dogs){
   if(!g.cast.contains(index))continue;
   const auto&sp=g.cast.at(index);
   if(!sp.pose.ready)continue;
   auto&actor=index<enemyMax?g.w.enemies[index]:g.practice.actors.at(index).body;
   if(actor.room!=g.w.jill.room)continue;
   int pack=d.re3?0x60000:0x60002;
   auto drop=[&](V at,int key,int offset,int size){
    auto c=s.cam->project(at);
    if(c.z>=512)system.effects.push_back({c,key,pack+offset,size,0});
   };
   for(auto&a:d.wounds){
    int t=g.propAge-a.born;
    if(a.born<0||t<0||t>=(d.re3?12:15))continue;
    int k=t+1;
    auto emit=[&](int vx,int vy,int vz,int ay,int yaw){
     V delta{float(vx*k),float(vy*k+ay*k*(k-1)/2),float(vz*k)};
     drop(a.at+locomotion::mulQ(locomotion::bodyYaw(0,a.yaw+locomotion::rad(yaw)),delta),min(13,t+(d.re3?3:0)),0,4096);
    };
    if(d.re3){
     // Esp_25 makes both children on the same tick, then Esp_2B.
     Stream salt{0x9e3779b9u*unsigned(a.born+index+1)};
     int dir=int(int8_t(salt.next()))*2+2048;
     int vx=(salt.next()&63)+50,vy=(salt.next()&31)-30;
     emit(vx,vy,0,9,dir);emit(180,0,0,0,2048);
    }else{
     emit(50,-90,0,10,0);emit(50,-70,14,10,0);emit(50,-70,-14,10,0);
    }
   }
   for(auto&a:d.saliva){
    int t=g.propAge-a.born;
    if(a.born<0||t<0||t>=32)continue;
    V pos=a.at;pos.y+=(d.re3?9:10)*t*(t+1)/2;
    if(pos.y<locomotion::ground(0,actor.room,{pos.x,pos.z},actor.y))drop(pos,(t/2)%5,1,1024);
   }
   if(!d.element)continue;
   int t=g.propAge-d.elementBirth;
   if(t<0)continue;
   if(d.re3&&(d.element==4||d.element==6)){
    // Last 03/19 child at 84, up to 30 ticks for its 15 double keys.
    if(t<(d.mistSub==0x15?16:114))for(int n=0;n<d.mistCount;n++)
     system.dogMist(d.mistRoot[n],d.mistYaw,d.mistSub,n&&d.mistSub==0x15?3072:5120,t,
                    0x9e3779b9u*unsigned(index+1+d.elementBirth)+0x85ebca6bu*unsigned(n));
    continue;
   }
   bool fatal=!actor.alive();
   Mat m[MaxParts];V point[MaxParts];
   locomotion::skeleton(assets.models.at(sp.token),sp.pose,{actor.p.x,actor.y-d.air,actor.p.z},actor.yaw,m,point);
   Stream rng{0x9e3779b9u*unsigned(index+1+d.elementBirth)};
   auto put=[&](int bone,int tile,int key,int scale,int abr,int rise){
    V at=point[bone];at.y-=rise;
    auto c=s.cam->project(at);
    if(c.z>=512)system.effects.push_back({c,key,tile,scale,abr});
   };
   if(d.element==3&&!d.re3){
    for(int i=0;i<(fatal?6:2);++i)put(rng.next()&15,0x50003,(t+i)%10,4096,1,0);
   }else if(d.element==4&&!d.re3){
    if(fatal&&(d.band||t>=16))continue;
    int count=fatal?2:1;
    for(int n=0;n<count&&t<16;++n){
     int part=count==1?d.bloodMark:(rng.next()&7)+n*8;
     put(part,0x50002,t/2,n?3072:5120,1,40*t);
    }
   }else if(d.element==5&&!d.re3){
    // RE2 EM20.C:2465 and 2766. Per-call budget, including the initial discharge.
    int budget=fatal?20:8;
    for(int n=0;n<budget;++n){
     int birth=fatal?(n<3?0:1+2*((n-3)/2)):n?2+3*((n-1)/2):0;
     int part=fatal&&n==2?1:rng.next()&15;
     int key=t-birth;
     if(key>=0&&key<3)put(part,0x50000+(n&1),key,4096,1,0);
    }
   }
  }
 }
 if(s.cam->physical==0x10a)spray::draw(s,lib,system.effects,g.propAge);
 if(auto*drum=barrel(s.cam->physical);drum&&g.blastAge>=0)system.drum(lib,*drum,g.blastAge,g);
 // Composite the two blend modes in the same depth order. In R109,
 // subtracting every dark cell after the front flames burns holes in them.
 auto&fire=bank().sources;
 if(auto found=fire.find(s.cam->physical);found!=fire.end())
  for(const auto&e:found->second)system.effects.push_back({s.cam->project(e.at),g.propAge+e.phase/16,0,0,1,&e});
 stable_sort(system.effects.begin(),system.effects.end(),[](auto&a,auto&b){return (int(a.center.z)>>5)>(int(b.center.z)>>5);});
 for(const auto&p:system.effects){
  if(p.flame)sprite(s,*p.flame,p.frame);
  else paint(s,lib,p);
 }
 if(g.story==Story::Open&&g.pictureTick()>=4460&&g.pictureTick()<4496){
  const int t=g.pictureTick();
  int flash=t<4464?120+(t-4460)*32:(4496-t)*8;
  for(auto&c:s.pixels){
   auto add=[&](int bit)->U{return U(min(255,int((c>>bit)&255)+flash))<<bit;};
   c=0xff000000u|add(16)|add(8)|add(0);
  }
 }
}
}
