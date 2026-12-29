// Em20_Blood_move. The mark lies on the actual support, in the dog's
// coordinate frame. Clip its radial mesh against ledges and walls before
// projecting, then use the scene mask and ordinary depth for occlusion.
void dogPool(const Enemy&e,const Game::Dog&d){
 if(!d.pool||e.alive()||d.airborne||d.air)return;
 const auto&cam=*screen.cam;
 int age=min(90,d.pool);
 float sx=1200.f+age*8,sz=600.f+age*8;
 auto axis=locomotion::bodyYaw(0,e.yaw);
 auto triangle=[&](V a,V b,V c,float u,float v,float w){
  if(min({a.z,b.z,c.z})<96)return;
  float det=(b.x-a.x)*(c.y-a.y)-(b.y-a.y)*(c.x-a.x);
  if(abs(det)<.01f)return;
  int lx=max(0,int(floorf(min({a.x,b.x,c.x})))),rx=min(SW-1,int(ceilf(max({a.x,b.x,c.x}))));
  int ly=max(0,int(floorf(min({a.y,b.y,c.y})))),ry=min(H-1,int(ceilf(max({a.y,b.y,c.y}))));
  for(int y=ly;y<=ry;++y)for(int x=lx;x<=rx;++x){
   float px=x+.5f-a.x,py=y+.5f-a.y;
   float f=(px*(c.y-a.y)-py*(c.x-a.x))/det;
   float g=((b.x-a.x)*py-(b.y-a.y)*px)/det,h=1-f-g;
   if(min({f,g,h})<0)continue;
   float depth=1/(h/a.z+f/b.z+g/c.z);
   if(screen.z[y*SW+x]<=depth-12)continue;
   float t=min(1.f,(u*h+v*f+w*g));
   // Kage 0xBFBF10 is subtractive (much less red than green/blue).
   auto&pixel=screen.pixels[y*W+x];
   int r=(pixel>>16)&255,gg=(pixel>>8)&255,bb=pixel&255;
   float alpha=clamp(1.24f*t,0.f,1.f);
   int red=clamp(int(r*(1-.38f*alpha)+33*alpha),0,255);
   pixel=0xff000000u|(red<<16)|(int(gg*(1-.94f*alpha))<<8)|int(bb*(1-.93f*alpha));
  }
 };
 constexpr int spokes=64,bands=16;
 V previous[bands+1]{};float shade[bands+1]{};
 V root{e.p.x,e.y-5,e.p.z};
 for(int s=0;s<=spokes;++s){
  float a=tau*(s%spokes)/spokes;
  float edge=.966f+.018f*cosf(5*a)+.011f*sinf(9*a)+.005f*cosf(19*a);
  V reach=axis*V{edge*sx*cosf(a),0,edge*sz*sinf(a)};
  V world=root,last=cam.project(root),old=last;
  float layer=1,prior=1;
  bool clipped=false;
  for(int k=1;k<=bands;++k){
   float t=float(k)/bands;
   V next=root+reach*t;
   if(!clipped){
    Pt q{next.x,next.z},p{world.x,world.z};
    next.y=locomotion::ground(0,e.room,q,world.y+5)-5;
    clipped=abs(next.y-world.y)>220||
     (e.room==Hall?dist(locomotion::collision2(p,q,e.room,16).p,q)>4:
      !clearShot<true>(e.room,p,world.y-30,q,next.y-30,0x4000));
    if(!clipped)world=next;
   }
   V now=cam.project(world),prev=previous[k];
   float opacity=clamp((1-t)*5.f,0.f,1.f)*(.97f-.2f*t),other=shade[k];
   if(s){
    triangle(old,last,now,prior,layer,opacity);
    triangle(old,now,prev,prior,opacity,other);
   }
   previous[k]=now;shade[k]=opacity;
   old=prev;last=now;prior=other;layer=opacity;
  }
 }
}
