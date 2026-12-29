#pragma once
// Separate from the smoke generators. R10A P5 +400, ESP 1C:03:01,
// Esp_04 / Esp_3c. The returning drops trigger ESP 0E:01:00 at ground.
namespace spray {
inline void ring(Surface&s,const Flame&clip,V pos,float yaw,int age,int size){
 const auto&tile=clip.frames[age];
 pos.y=0;
 const Pic&cam=*s.cam;
 V center=cam.project(pos);
 if(center.z<512)return;
 float scale=(size-size/4)*(2096.f/(256*4096));
 float radius=(tile.side+8)*scale;
 float nearZ=center.z-radius;
 if(nearZ<=512)return;
 float focal=cam.focus*S;
 V axis={cosf(yaw),0,-sinf(yaw)},side={sinf(yaw),0,cosf(yaw)};
 int x0=SW,x1=0,y0=H,y1=0;
 for(int u:{tile.x,tile.x+tile.side})for(int v:{tile.y,tile.y+tile.side}){
  V pt=cam.project(pos+axis*(u*scale)+side*(v*scale));
  x0=min(x0,int(floorf(pt.x)));x1=max(x1,int(ceilf(pt.x)));
  y0=min(y0,int(floorf(pt.y)));y1=max(y1,int(ceilf(pt.y)));
 }
 for(int y=max(0,y0);y<min(y1,H);y++)for(int x=max(0,x0);x<min(x1,SW);x++){
  V ray=cam.forward+cam.right*((x+.5f-SW/2)/focal)+cam.down*((y+.5f-H/2)/focal);
  if(abs(ray.y)<1e-5f)continue;
  float depth=-cam.eye.y/ray.y;
  if(depth<512||depth>s.z[y*SW+x])continue;
  V offset=cam.eye+ray*depth-pos;
  int u=int(floorf(dot(axis,offset)/scale))-tile.x,v=int(floorf(dot(side,offset)/scale))-tile.y;
  if(u<0||u>=tile.side||v<0||v>=tile.side)continue;
  U color=clip.palette[tile.indices[v*tile.side+u]];
  auto&c=s.pixels[y*W+x];
  auto add=[&](int bit){return min(255u,((c>>bit)&255)+((color>>bit)&255))<<bit;};
  c=0xff000000u|add(16)|add(8)|add(0);
 }
}
inline void draw(Surface&s,const Library&lib,vector<Particle>&particles,int tick){
 // With the largest authored speed a drop and its splash expire by 99.
 for(int age=0;age<=min(99,tick+90);age++){
  Stream rng{0x85ebca6bu*unsigned(tick+91-age)};
  int size=4096+4*rng.next();
  float yaw=(1024+8*int(int8_t(rng.next())))*(tau/4096.f);
  int vx=((20+int(int8_t(rng.next()))%30)*size)>>12;
  int vy=((-330+int(int8_t(rng.next()))%50)*size)>>12;
  int frame=min(9,(rng.next()&1)+age/2);
  int step=0,y=-1050;
  while(step<=age){
   if(step)size+=(int(int16_t(size))*96)>>12;
   y+=vy;vy+=11;++step;
   if(y>=0)break;
  }
  V at={-1177.f+cosf(yaw)*step*vx,float(y),16957.f-sinf(yaw)*step*vx};
  if(y>=0){
   int ripple=age+1-step;
   if(ripple<8)ring(s,lib.clips.at(0x10a0e),at,yaw,ripple,size);
  }else{
   V center=s.cam->project(at);
   if(center.z>=512)particles.push_back({center,frame,0x10a1c,(size*3096)>>12,1});
  }
 }
}
}
