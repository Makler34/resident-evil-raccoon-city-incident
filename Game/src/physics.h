#pragma once
#include "renderer.h"
struct Pt{float x=0,z=0;};
float length(float x,float z){return sqrtf(x*x+z*z);}
float dist(Pt a,Pt b){return length(a.x-b.x,a.z-b.z);}
Pt pointAt(Pt p,float yaw,float r){return {p.x+cosf(yaw)*r,p.z-sinf(yaw)*r};}
float direction(Pt a,Pt b){return atan2f(a.z-b.z,b.x-a.x);}
struct Person{Pt p{};float yaw=0;int room=0,cut=0,hp=200;float y=0;};
enum ActionBits:U {Use=1,Menu=2,Pause=4,Cancel=8,Reload=16,MapKey=32,Flip=64,Up=128,Down=256,Run=512,Aim=1024,Left=2048,Right=4096,OK=8192,Next=16384,Prev=32768,Mode=65536,Page=131072,Practice=262144,RemoveActor=524288,EndPractice=1048576,TravelKey=2097152};
struct Input{float x=0,y=0;U held=0,pressed=0;bool pad=false,stick=false;SHORT lx=0,ly=0;};

namespace locomotion {
using namespace original;
// Sca_id_set, SLUS-00923 sce1.c:1857. Only upper 10 bits are mutable.
inline void scaId(int room,int i,int mask){
 auto&b=assets.rooms.at(room).shapes.at(i);
 b.id=(b.id&0x3f)|(mask&0xffc0);
}
inline void flags(bool gate,bool chain,bool trunk){
 scaId(0x104,31,gate?0:0xffc0);
 for(int i=42;i<=44;i++)scaId(0x104,i,gate?0xffc0:0);
 scaId(0x104,45,gate?0x2000:0);
 scaId(0x108,0,chain?0:0xfe40);
 for(int i=1;i<=3;i++)scaId(0x108,i,chain?0xfe40:0);
 scaId(0x103,0,trunk?0xfe40:0);
}
inline int angle(float yaw){return int(lroundf(wrap(yaw)*(4096/tau)))&4095;}
inline float rad(int a){return wrap((a&4095)*(tau/4096));}
inline int delta(int a){return ((a+2048)&4095)-2048;}
inline bool inside(const Shape&b,int x,int z,int r){
 return x>=b.x-r&&x<=b.r+r&&z>=b.z-r&&z<=b.b+r;
}
inline Pt local(const Shape&b,Pt p){
 if(!(b.type&4096))return p;
 int x=int(p.x)-b.x,z=int(p.z)-b.z;
 return {float(b.x+(((x-z)*181)>>8)),float(b.z+(((x+z)*181)>>8))};
}
inline Pt globalPoint(const Shape&b,Pt p){
 if(!(b.type&4096))return p;
 float x=p.x-b.x,z=p.z-b.z;
 return {b.x+roundf((x+z)*(128.f/181)),b.z+roundf((z-x)*(128.f/181))};
}
inline int riseAt(const Shape&b,Pt p){
 heights::SCA_DATA s{int(b.id),b.lo,b.top,b.x,b.z,b.r,b.b};
 heights::VECTOR v{int(p.x),0,int(p.z)};
 return heights::Sca_high_slope(&s,&v,1,0);
}
// RE2 2000/2001: Sca_hit_stairs fixes the approach point at edge ± R.
// Keep Jill's stride and steering while traversing this same interval. The
// slope axis and sign are RE2 Type 4..5, not the RE3 Id bits.
inline const Shape* hallIncline(Pt p,int margin=0){
 static const vector<Shape> paths=[]{
  vector<Shape> result;
  for(auto b:assets.rooms.at(Hall).shapes){
   U kind=b.id&15;
   if((kind!=11&&kind!=12)||!(b.id&0x8000))continue;
   if(kind==12){
    int reach=playerRadius[0];
    if(b.type&32){b.z-=reach;b.b+=reach;}else{b.x-=reach;b.r+=reach;}
   }
   b.id=0x8000|(kind==12?10:9)|(b.type&48);
   b.top=-1800*(1+int((b.type>>6)&31));b.type=0;
   result.push_back(b);
  }
  return result;
 }();
 for(auto&b:paths)if(inside(b,int(p.x),int(p.z),margin))return &b;
 return nullptr;
}
inline float hallGround(Pt p){
 if(auto path=hallIncline(p))return float(riseAt(*path,p));
 // Sca_get_high: Type bits 6..10 supply whole floors, bits 11..15
 // the additional 100-unit increments. Here the raised slabs are 18 steps.
 for(auto&b:assets.rooms.at(Hall).shapes){
  if(!(b.id&0x8000)||b.lo!=0||b.hi!=0||!inside(b,int(p.x),int(p.z),0))continue;
  if((b.id&15)==6&&dist(p,{(b.x+b.r)*.5f,(b.z+b.b)*.5f})>(b.r-b.x)*.5f)continue;
  if((b.id&15)==0||(b.id&15)==6)return -1800.f*((b.type>>6)&31)-100.f*(b.type>>11);
 }
 return 0;
}
inline const Shape* flight(int room,Pt p,int margin=0){
 auto&r=assets.rooms.at(room);
 if(room==Hall){auto b=hallIncline(p,margin);return b&&(b->id&15)==10?b:nullptr;}
 for(auto&b:r.shapes){
  if(!(b.id&0x8000)||(b.id&15)!=10)continue;
  auto q=local(b,p);if(inside(b,int(q.x),int(q.z),margin))return &b;
 }
 return nullptr;
}
// SLUS-00923 Sca_get_ground flag 9. Platforms supply their actual top, the
// continuous centre height on a ramp takes precedence over overlapping landings.
inline float ground(int who,int room,Pt p,float previousY){
 auto&r=assets.rooms.at(room);
 if(room==Hall)return hallGround(p);
 int y=r.base;
 for(auto&b:r.shapes){
  U kind=b.id&15;
  if(!(b.id&0x8000)||!(kind==10||kind==9||(kind==1&&!(b.type&0xf00))))continue;
  if(b.lo*-1800<previousY)continue; // Sca_get_ground: ignore overhead floors
  Pt q=local(b,p);if(!inside(b,int(q.x),int(q.z),0))continue;
  if(kind==9||kind==10)return float(riseAt(b,q));
  y=min(y,b.top);
 }
 // Entry from the back alley has a short apron before the R106 floor slab begins.
 if((room==0x106||room==0x121)&&p.x>25000&&p.z< -14000&&y==0)y=-1800;
 return float(y);
}
struct Contact{Pt p;U flags=0;int slope=0;};
struct Body{int x=0,z=0,radius=0;};
inline Contact collision2(Pt prev,Pt p,int room,int radius){
 using namespace original::bio2;
 auto&r=assets.rooms.at(room);
 Collision e{{{int(p.x),int(p.z),radius,radius}},int(prev.x),int(prev.z)};
 auto&t=e.Atd[0];
 U area=Sca_get_area(t.X,t.Z,r.cx,r.cz);U flags=0;
 int floor=int(-hallGround(prev)/1800);
 bool inclined=hallIncline(prev)||hallIncline(p);
 for(auto&b:r.shapes){
  if(b.hi==0&&inclined)continue;
  if(b.lo>floor||b.hi<floor||!(b.type&area)||!(b.id&0x8000)||(b.id&0x100)||!inside(b,t.X,t.Z,radius))continue;
  SCA_DATA s{b.x,b.z,b.r-b.x,b.b-b.z};
  U hit=0;
  switch(b.id&15){
   case 0:hit=Sca_hit_box(&e,radius,&s);break;
   case 6:hit=Sca_hit_circle(&e,radius,&s);break;
   case 7:hit=Sca_hit_koban_x(&e,radius,&s);break;
   case 8:hit=Sca_hit_koban_z(&e,radius,&s);break;
   case 3:if((t.X-b.x+radius)*int64_t(b.b-b.z)>(b.b-t.Z-radius)*int64_t(b.r-b.x))hit=Sca_hit_box(&e,radius,&s);break;
   case 11:case 12:break; // RE2 stair / slope zones belong to the room floor.
  }
  if(hit)flags|=0x20;
 }
 Pt q{float(t.X),float(t.Z)};
 if(auto stair=flight(room,q))return {q,flags|0x40,int((stair->id>>4)&3)};
 return {q,flags};
}
inline Contact collision3(Pt prev,Pt p,int room,float y,Body body={},int radius=playerRadius[0],int mask=0x8000){
 using namespace original::bio3;
 auto&r=assets.rooms.at(room);
 COL_OBJ e{int(p.x),int(p.z),int(prev.x),int(prev.z),radius,radius,0};
 SCA_HEAD head{r.cx,r.cz,r.xx,r.zz};
 U area=Sca_get_area(e.Pos_x,e.Pos_z,&head),old=(U(e.Old_x)<<16)|USHORT(e.Old_z);
 int reach=radius+body.radius;
 if(body.radius>0&&abs(e.Pos_x-body.x)<reach&&abs(e.Pos_z-body.z)<reach&&
     (e.Pos_x!=body.x||e.Pos_z!=body.z)){
  if(Sca_hit_obj_circle(&e,radius,SHORT(body.x),SHORT(body.z),SHORT(body.radius),old))e.Hit_flg|=0x10;
 }
 int floor=int(-ground(0,room,prev,y)/1800);
 for(auto&b:r.shapes){
  if(floor<b.lo||floor>b.hi||(b.type&area)!=area||!(b.id&mask))continue;
  auto q=local(b,{float(e.Pos_x),float(e.Pos_z)});
  if(!inside(b,int(q.x),int(q.z),radius))continue;
  // A pivot can leave the disc exactly tangent to a wall. Movement parallel
  // to that wall has zero penetration and must retain the stair contact.
  if((b.id&15)==1&&(b.type&0xf00)){
   auto oldPt=local(b,prev);
   if((q.x==oldPt.x&&(q.x==b.x-radius||q.x==b.r+radius))||
      (q.z==oldPt.z&&(q.z==b.z-radius||q.z==b.b+radius)))continue;
  }
  SCA_DATA s{SHORT(b.x),SHORT(b.z),SHORT(b.r),SHORT(b.b),b.id,b.type};
  Sca_work.X=int(q.x);Sca_work.Z=int(q.z);
  U hit=0;
  switch(b.id&15){
   case 0:hit=Sca_hit_circle(&e,radius,&s,old);break;
   case 1:case 5:case 7:case 8:hit=Sca_hit_box(&e,radius,&s,old);break;
   case 2:hit=Sca_hit_koban_x(&e,radius,&s,old);break;
   case 3:hit=Sca_hit_koban_z(&e,radius,&s,old);break;
   case 4:hit=Sca_hit_hishi(&e,radius,&s,old);break;
   case 6:hit=Sca_hit_naname(&e,radius,&s,old);break;
   case 9:case 10:hit=Sca_hit_slope(&e,radius,&s,old);e.Hit_flg|=0x80;break;
   case 11:break;
   default:throw runtime_error("Unsupported RE3 obstacle");
  }
  if(hit)e.Hit_flg|=0x20;
  if(e.Hit_flg&0x100)return {prev,e.Hit_flg,0};
 }
 int slope=0;Pt q{float(e.Pos_x),float(e.Pos_z)};
 if(auto stairs=flight(room,q)){
  e.Hit_flg|=0x40;slope=((stairs->id>>4)&3)|((stairs->type&4096)?4:0);
 }
 return {q,e.Hit_flg,slope};
}
inline Contact resolve(int id,int room,Pt prev,Pt p,float y,Body body={},int radius=450){
 auto hit=room==Hall?collision2(prev,p,room,radius):collision3(prev,p,room,y,body,radius);
 auto q=hit.p;
 if(abs(q.x)>=32768||abs(q.z)>=32768||dist(prev,q)>940||abs(ground(id,room,prev,y)-ground(id,room,q,y))>650)
  return {prev,0x100};
 return hit;
}
}
constexpr unsigned CerberusKey=1u<<22,CerberusStart=1u<<23;
constexpr U DogVariant=1u<<24,DogWeapon=1u<<25,DogHero=1u<<26,DogBuddy=1u<<27,
  DogSignal=1u<<28,DogPulse=1u<<29,DogBank=1u<<30,DogPanel=1u<<31;
