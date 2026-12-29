#pragma once
namespace stage {
struct Transform{
 V at{};int yaw=0,pitch=0,roll=0;
 Mat matrix()const{return locomotion::rotation(0,{locomotion::rad(pitch),locomotion::rad(yaw),locomotion::rad(roll)});}
};
struct Part{int number=0,parent=-1;Transform local;};
struct Tile{int side,x,y;vector<Byte> indices;};
struct Flame{U palette[16];vector<Tile> frames;};
struct Emitter{int id,phase,scale;V at;};
inline void readClips(Read&r,map<int,Flame>&clips){
  if(r.get<U>()!=0x31505345)throw runtime_error("ESP header");
  int count=unbounded(r.i(),1,128);
  while(count--){
   int token=r.i();auto&clip=clips[token];clip.frames.resize(unbounded(r.i(),1,64));
   for(auto&c:clip.palette)c=color15(r.u());
   for(auto&tile:clip.frames){
    int side=tile.side=unbounded(r.b(),2,128);
    if(side%2)throw runtime_error("Odd ESP width");
    tile.x=r.get<int8_t>();tile.y=r.get<int8_t>();
    tile.indices.resize(side*side);
    for(int i=0;i<side*side;i+=2){auto packed=r.b();tile.indices[i]=packed&15;tile.indices[i+1]=packed>>4;}
   }
  }
}
struct Bank{
 map<int,map<int,Transform>> curves;
 map<pair<int,int>,map<int,Part>> doors;
 map<pair<int,int>,pair<int,int>> changes;
 map<int,Flame> clips;
 map<int,vector<Emitter>> sources;
 Bank(){
  ifstream keys(dataDir/"prop-keys.tsv"),d(dataDir/"doorparts.tsv"),links(dataDir/"transitions.tsv");
  int id,time,slot,branch;Transform p;Part part;
  while(keys>>id>>time>>p.at.x>>p.at.y>>p.at.z>>p.yaw>>p.pitch>>p.roll)curves[id][time]=p;
  while(d>>id>>branch>>slot>>part.number>>part.parent>>part.local.at.x>>part.local.at.y>>part.local.at.z>>part.local.pitch>>part.local.yaw>>part.local.roll)
   doors[{id,branch}][slot]=part;
  int room,pc;
  while(links>>room>>pc>>id>>branch)changes[{room,pc}]={id,branch};
  if(curves.size()!=9||doors.empty()||changes.empty())throw runtime_error("Scene motion records");
  auto buf=readAll(dataDir/"flame.pack");Read r{buf};
  readClips(r,clips);
  int count=unbounded(r.i(),1,256);
  while(count--){
   Emitter e{r.i(),r.i(),r.i(),r.point()};
   if(!clips.count(e.id)||e.scale<=0)throw runtime_error("Fire index");
   sources[e.id>>8].push_back(e);
  }
  if(!r.s.empty())throw runtime_error("Fire tail");
 }
 Transform sample(int token,int t)const{
  auto&bank=curves.at(token);auto it=bank.upper_bound(t);
  return (it==bank.begin()?it:prev(it))->second;
 }
};
inline const Bank& bank(){static Bank data;return data;}
inline void draw(Surface&s,int token,V at,Mat mat,V tint={1,1,1}){
 Pose pose{};pose.ready=true;pose.joints[0]=mat;
 s.drawModel(assets.objects.at(token),at,0,0,0,tint,1,&pose);
}
inline bool opening(Surface&s,Game&g){
 if(g.story==Story::Dario&&g.sceneTick<7998){
  fill(s.pixels.begin(),s.pixels.end(),0xff000000u);
  // R101 on-screen narration is typed in four pages. XA plays on the
  // simulation clock independently of the visible glyph count.
  Canvas c(s);
  auto type=[&](wstring words,initializer_list<int> key,int finish){
   if(g.sceneTick>=finish)return;
   auto visible=count_if(key.begin(),key.end(),[&](int n){return g.sceneTick>=n;});
   float y=words.find(L'\n')!=wstring::npos?548.f:596.f;
   size_t start=0;
   for(size_t j=0;j<words.size()&&visible;){
    wchar_t ch=words[j++];
    if(ch!=L' '&&ch!=L'\n')--visible;
    if(ch==L'\n'||!visible||j==words.size()){
     c.label(words.substr(start,j-start-(ch==L'\n')),94,y,38,0xffd0c3dc,2);start=j;y+=48;
    }
   }
  };
  type(L"September 28th.\nDaylight...",{7056,7060,7078,7082,7086,7090,7094,7098,7102,7116,7120,7124,7128,7132,7146,7150,7154,7158,7162,7166,7170,7174,7178,7182,7186},7252);
  type(L"The monsters have\novertaken the city.",{7254,7258,7262,7276,7280,7294,7298,7302,7306,7310,7314,7328,7332,7336,7340,7354,7358,7362,7366,7370,7374,7378,7382,7386,7400,7404,7408,7422,7426,7430,7434,7438},7544);
  type(L"Somehow...",{7546,7550,7554,7558,7562,7566,7570,7574,7578,7582},7678);
  type(L"I'm still alive...",{7680,7684,7688,7702,7706,7710,7714,7718,7742,7746,7750,7754,7758,7774,7790,7806},7958);
  return true;
 }
 if(g.story!=Story::Open||g.sceneTick>=4152)return false;
 // SLUS-00923. Three successive text pages after OPN, then twenty VBlanks of black.
 fill(s.pixels.begin(),s.pixels.end(),0xff000000u);
 if(g.sceneTick<4134){
  Canvas c(s);
  auto line=[&](const wchar_t*t,float y){c.label(t,94,y,38,0xffd0c3dc,2);};
  if(g.sceneTick<3768){line(L"Farewell to my life.",548);line(L"Farewell to my home.",596);}
  else if(g.sceneTick<3950){line(L"This is my last chance",548);line(L"for survival...",596);}
  else line(L"This is my last escape...",596);
 }
 return true;
}
inline void before(Surface&s,Game&g){
 const auto&b=bank();
 const int room=s.cam->physical,t=g.sceneTick,base=room*256;
 auto render=[&](int slot,Transform p){draw(s,base+slot,p.at,p.matrix());};
 auto sample=[&](int slot,int time){render(slot,b.sample(base+slot,time));};
 switch(room){
  case 0x10d:
   // The first moving transforms are recorded at 4465. Their first
   // displayed poses are in the PS1 frame pair 4469/4470.
   if(g.story==Story::Open&&t<4528){sample(0,t-4);sample(1,t-4);}
   sample(2,g.story==Story::Alley?t:0);break;
  case 0x100:case 0x10c:{
   V hinge=room==0x100?V{-28650,-1459,-21700}:V{-22750,-1459,-21650};
   // Item_box_entrance. Accelerate past angle 399, then brake through
   // the last positive step. Hold until the storage panel takes over.
   int lid=0,speed=1;
   if(g.page==Screen::Box)for(int n=0;n<=g.boxLift&&speed>0;++n){
    int delta=lid>399?-3:3;
    lid+=speed;speed+=delta;
   }
   render(0,{hinge,room==0x100?0:1024,0,-lid});break;
  }
  case 0x101:
   for(int slot:{5,6})sample(slot,g.story==Story::Dario?t:11030);
   break;
  case 0x103:{
   Transform car{{-774,-380,22482},960};
   if(g.rattleAge>=0&&g.rattleAge<6){
    constexpr int offset[]={64,0,64,0,-16,0};
    car.yaw+=offset[g.rattleAge];
   }
   if(g.w.flags[3][7]&&!g.holdingCarApproach()){
    int a=g.doorMotionAge();
    car.yaw=960-min(10,a)*128;
    int j=clamp(a-10,0,3);
    car.at=car.at+V{-50,-100,-100}*float(j);
    car.pitch=64*min(j,2);car.roll=128*clamp(a-13,0,4);
    if(a>=17)car={{-774,-530,22182},-668,128,512};
   }
   render(0,car);break;
  }
  case 0x104:sample(0,g.story==Story::BradGate?t:g.w.flags[3][27]?23536:0);break;
  case 0x105:render(0,{{792,0,-13644},-1024});break;
  case 0x106:
   render(1,{{-23400,-6480,2250}});render(2,{{-17900,-10086,3500},1024});break;
  case 0x107:render(0,{{-18540,-5220,-18540},((g.scene()?g.barFanAge:g.propAge)*64)&4095});break;
  case 0x108:{
   int tick=!g.w.flags[3][37]?0:g.barricadeAge<0?53218:53152+g.barricadeAge*2;
   auto root=b.sample(base+1,tick);render(1,root);
   if(tick<53211)for(int slot:{2,3}){
    auto p=b.sample(base+slot,tick);
    auto rot=root.matrix();draw(s,base+slot,root.at+rot*p.at,rot*p.matrix());
   }
   break;
  }
 }
}
inline void sprite(Surface&s,const Emitter&e,int phase,int strength=256,bool attached=false){
  const auto&b=bank();
  V a=s.cam->project(e.at);
  if(a.z<(attached?512:150))return;
  const auto&clip=b.clips.at(e.id);
  auto&tile=clip.frames[phase%clip.frames.size()];
  // ESP25 (P5/P7 flame) uses a smaller Move.Scale than ESP22.
  int drawSize=(e.id&255)==0x25?(e.scale*2096)>>12:e.scale;
  float scale=(s.cam->focus*S/a.z)*(drawSize/256.f);
  if(attached){
   // trans.c quantises the projected sprite size in sixteenths.
   int q=int(int64_t(tile.side)*e.scale*int(s.cam->focus)/(16*int(a.z)));
   if(q<1)return;
   scale=float(q*S)/(16*tile.side);
  }
  float l=a.x+tile.x*scale,top=a.y+tile.y*scale;
  int x1=min(SW,int(ceilf(l+tile.side*scale))),y1=min(H,int(ceilf(top+tile.side*scale)));
  if(x1<=0||y1<=0||l>=SW||top>=H)return;
  for(int y=max(0,int(top));y<y1;++y){
   int v=int((y+.5f-top)/scale);
   if(v<0||v>=tile.side)continue;
   for(int x=max(0,int(l));x<x1;++x){
    int u=int((x+.5f-l)/scale);
    if(u<0||u>=tile.side)continue;
    float depth=s.z[y*SW+x];
    if(attached?depth<float(int(a.z)&~31):depth<a.z-200)continue;
    int k=tile.indices[v*tile.side+u];if(!k)continue;
    U c=clip.palette[k];auto&dst=s.pixels[y*W+x];
    auto add=[&](int n){return min(255u,((dst>>n)&255)+(((c>>n)&255)*strength>>8));};
    dst=0xff000000u|(add(16)<<16)|(add(8)<<8)|add(0);
   }
  }
}
#include "smoke.h"
inline void after(Surface&s,Game&g){
 if(g.story==Story::Dario&&g.sceneTick<8064){
  int subtract=clamp((8064-g.sceneTick)*4,0,255);
  for(auto&c:s.pixels){
   auto sub=[&](int bit)->U{return U(max(0,int((c>>bit)&255)-subtract))<<bit;};
   c=0xff000000u|sub(16)|sub(8)|sub(0);
  }
  return;
 }
 // R10D P13 +1984 clears all room effects on entering the second sequence.
 if(s.cam->physical==0x10d&&g.story==Story::Alley)return;
 smoke::draw(s,g);
 if(g.story==Story::Open&&g.sceneTick<4202){
  float gain=clamp01((g.sceneTick-4152)/50.f);
  for(auto&c:s.pixels)c=tint(c,gain,gain,gain);
 }
}
}
