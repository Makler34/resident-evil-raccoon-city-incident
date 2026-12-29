#pragma once
#include "courtyard.h"

// SLUS-00923 R103 SCD +206 / R108 +316, Obj_model_set. Om_flg is
// bank 45. The two parts alternate (Om_bomb_parts[0] = 1,1,1,1).
struct Drum{
 int room,slot,flag,yaw;
 Pt center;
 int token()const{return room*256+slot;}
};
inline const Drum* barrel(int room){
 static constexpr Drum props[]={{0x103,1,33,0,{11454,17885}},{0x108,0,2,-3200,{-5722,-22539}}};
 for(auto&d:props)if(d.room==room)return &d;
 return nullptr;
}
inline const Drum* intactBarrel(const World&w){
 auto b=barrel(w.jill.room);
 return b&&!w.omFlags[b->flag]?b:nullptr;
}
// Oba_set, Sca_hit_obj_circle. The physical radius is 630, not
// the 400-unit weapon target. Recheck SCA after each displacement.
inline Pt avoidBarrel(const World&w,Pt old,Pt q,float y,int radius){
 auto b=intactBarrel(w);
 if(!b||y<=-1800||dist(b->center,q)>=630+radius)return q;
 auto hit=locomotion::resolve(0,b->room,old,q,y,{int(b->center.x),int(b->center.z),630},radius);
 // The disc and the wall can both be active. A single projection onto
 // the wall may put the rounded result back inside the drum. Keep the
 // tangential displacement and solve the two contacts together.
 float reach=float(630+radius);
 Pt contact=hit.p;
 for(int pass=0;pass<6;++pass){
  float d=dist(contact,b->center);
  if(d>=reach)return contact;
  if(d<1)return old;
  auto outward=[&](float a){return copysignf(ceilf(abs(a)*reach/d),a);};
  Pt candidate{b->center.x+outward(contact.x-b->center.x),b->center.z+outward(contact.z-b->center.z)};
  auto corrected=locomotion::resolve(0,b->room,old,candidate,y,{},radius);
  if(corrected.p.x==contact.x&&corrected.p.z==contact.z)break;
  contact=corrected.p;
 }
 return dist(contact,b->center)>=reach?contact:old;
}
// RE3 SLUS-00923 Sca_line_tbl[9/10] -> Sca_line_wall. A slope's
// footprint may contain either actor. Only marked edges can stop a bite.
inline bool dogSlopeWall(const original::Shape&s,Pt a,Pt b){
 using original::bio3::signedArea;
 auto packed=[](int x,int z){return (U(x>>1)<<16)|U((z>>1)&0xffff);};
 U p=packed(int(a.x),int(a.z)),q=packed(int(b.x),int(b.z));
 auto crosses=[&](int flag,U x,U y){
  return (s.type&flag)&&((signedArea(p,x,y)^signedArea(q,x,y))<0)&&
                        ((signedArea(x,p,q)^signedArea(y,p,q))<0);
 };
 U a0=packed(s.x,s.z),a1=packed(s.x,s.b),b1=packed(s.r,s.b),b0=packed(s.r,s.z);
 return crosses(0x100,a0,a1)||crosses(0x200,b1,a1)||
        crosses(0x400,b1,b0)||crosses(0x800,a0,b0);
}
// Sca_ck_line(0x40,1). Reject solid spans crossing the shot between
// the shoulder and the top of the object. A flattened gate is below it.
template<bool dogBitePath=false,bool weaponPath=false>
inline bool clearShot(int room,Pt p,float y,Pt end,float endY,int mask=0x40){
 for(auto&s:assets.rooms.at(room).shapes){
  int kind=s.id&15;
  if(!(s.id&mask)||kind==11||s.top>max(y,endY)||s.lo*-1800<min(y,endY))continue;
  auto l=locomotion::local(s,p),r=locomotion::local(s,end);
  if(min(l.x,r.x)>s.r||max(l.x,r.x)<s.x||min(l.z,r.z)>s.b||max(l.z,r.z)<s.z)continue;
  float lo=0,hi=1;
  auto slab=[&](float a,float v,float left,float right){
   if(abs(v)<.001f)return a>=left&&a<=right;
   float x=(left-a)/v,z=(right-a)/v;
   lo=max(lo,min(x,z));hi=min(hi,max(x,z));return hi>=lo;
  };
  if(!slab(l.x,r.x-l.x,float(s.x),float(s.r))||!slab(l.z,r.z-l.z,float(s.z),float(s.b)))continue;
  if(!slab(y,endY-y,float(s.top),float(s.lo*-1800)))continue;
  if constexpr(weaponPath){
   // Descend triggers (SCA 8) describe an interaction beyond the lip,
   // not masonry. The actual slab and all neighbouring walls stay solid.
   // SLUS-00923 sca.c:1757,1823,1928. Keep the diamond solid to
   // its four sides, not to the rectangular bounds of its diagonals.
   if(room!=Hall&&(kind==8||kind==12))continue;
   if(room!=Hall&&kind==4&&s.r>s.x&&s.b>s.z){
    float x0=(l.x*2-s.x-s.r)/(s.r-s.x),z0=(l.z*2-s.z-s.b)/(s.b-s.z);
    float dx=(r.x-l.x)*2/(s.r-s.x),dz=(r.z-l.z)*2/(s.b-s.z);
    if(!slab(x0+z0,dx+dz,-1,1)||!slab(x0-z0,dx-dz,-1,1))continue;
   }
   if(room!=Hall&&(kind==9||kind==10)){
    if(dogSlopeWall(s,l,r))return false;
    // The projected floor is linear between the clipped endpoints.
    for(float t:{lo,hi}){
     Pt q{l.x+(r.x-l.x)*t,l.z+(r.z-l.z)*t};
     if(y+(endY-y)*t>=locomotion::riseAt(s,q))return false;
    }
    continue;
   }
  }
  if constexpr(dogBitePath){
   if(room!=Hall&&(kind==9||kind==10)&&!dogSlopeWall(s,l,r))continue;
  }
  if(kind==0||kind==2||kind==3||kind==6){
   bool hit=false;
   float dx=float(s.r-s.x),dz=float(s.b-s.z);
   for(int i=0;i<=24;++i){
    float t=lo+(hi-lo)*i/24;
    float x=l.x+(r.x-l.x)*t-s.x,z=l.z+(r.z-l.z)*t-s.z;
    if(kind==6){
     // Sca_hit_naname: a set bit chooses the coordinate-zero edge.
     if(!(s.id&16))x=dx-x;
     if(!(s.id&32))z=dz-z;
     hit=(x*dz+z*dx<dx*dz);
    }else{
     float rad=min(dx,dz)*.5f;
     hit=length(x-clamp(x,rad,dx-rad),z-clamp(z,rad,dz-rad))<rad;
    }
    if(hit)break;
   }
   if(!hit)continue;
  }
  return false;
 }
 return true;
}
inline bool firearmRay(int room,Pt a,float y,Pt b,float by,float groundA,float groundB){
 if(int(groundA)==int(groundB)||room==Hall)return clearShot(room,a,y,b,by);
 return clearShot<false,true>(room,a,y,b,by);
}
inline bool clearToDrum(const Drum&b,Pt p,float y){
 return clearShot(b.room,p,y,b.center,-1800);
}
// Esp_34: a type-zero barrel starts Esp_at_tbl[0], resident at
// 0x80097CD4. Pos_em_at_ck uses two axis-aligned squares plus Hit_area.R.
inline int blastPower(const Drum&b,Pt p,float y){
 if(y<=-3000||y>1000)return 0;
 float x=p.x-b.center.x,z=p.z-b.center.z;
 auto inside=[&](float n){return x>=-n&&x<n&&z>=-n&&z<n;};
 if(!inside(4400)||!clearToDrum(b,p,y-1000))return 0;
 return inside(2400)?600:200;
}
