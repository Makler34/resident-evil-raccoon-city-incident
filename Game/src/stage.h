#pragma once
#include "scenery.h"
namespace stage {
inline bool door(Surface&s,Game&g){
 auto&b=bank();auto transition=b.changes.find({g.doorSource,g.doorPc});
 if(transition==b.changes.end())return false;
 auto[id,branch]=transition->second;
 auto it=b.doors.find({id,branch});
 if(it==b.doors.end())return false;
 const int age=180-g.fade;
 auto dark=[&](float a){for(auto&c:s.pixels)c=tint(c,a,a,a);};
 if(age<12){dark(g.doorSource==0x10d?0:1-age/12.f);return true;}
 if(g.fade<=13){dark(1-g.fade/13.f);return true;}
 fill(s.pixels.begin(),s.pixels.end(),0xff000000u);
 fill(s.z.begin(),s.z.end(),1e9f);
 // Door_init, 0x912D. The DO1 figure has its own camera and is lit separately.
 Pic camera;camera.physical=-1;auto old=s.cam;s.cam=&camera;
 auto ease=[](float f){f=clamp01(f);return f*f*(3-2*f);};
 const bool alley=g.doorSource==0x10d;
 // The alley shot has a short opening. The warehouse shot first moves
 // towards the handle, holds, opens a crack, then passes through.
 float sample=float(age);
 float first=ease((sample-40)/35.f),pass=ease((sample-117)/57.f);
 float turn=.11f*ease((sample-94)/10.f)+.89f*ease((sample-116)/59.f);
 float light=clamp01(min((sample-22)/8.f,(168-sample)/7.f));
 camera.focus=290;camera.eye={11500-3610*first-8050*pass,-900+430*first,-570*first};
 if(alley){
  // The R10D exit has no handle close-up. The camera dollies in during
  // the footsteps before the door swings away from the player.
  float approach=clamp01((age-37)/47.f);
  camera.eye={19800-13300*powf(approach,1.52f),-900,-380*ease((age-58)/23.f)-1400*ease((age-68)/17.f)};
  turn=ease((age-60)/24.f);
  light=clamp01(min((age-29)/9.f,(84-age)/5.f));
  sample=74+(age-51)*2.f;
 }
 camera.forward=unit(V{-11500,700,0});camera.right={0,0,1};camera.down=cross(camera.forward,camera.right);
 map<int,pair<V,Mat>> nodes;
 // Resolve hinges before handles. A DOOR11 padlock can precede its parent.
 for(int pass=0;pass<4;pass++)for(auto&[index,part]:it->second){
  if(nodes.count(index))continue;
  auto p=part.local;
  V at=p.at;Mat rot;
  if(part.parent<0){
   int sign=at.z>0?1:-1;
   p.yaw+=int(sign*turn*1040);
   rot=p.matrix();
  }else{
   if(!nodes.count(part.parent))continue;
   auto&node=nodes.at(part.parent);at=node.first+node.second*p.at;
   p.pitch+=int(430*sinf(pi*clamp01((sample-74)/20.f)));
   rot=node.second*p.matrix();
  }
  nodes[index]={at,rot};
  if(light>0){
   float lit=light*(alley?.69f:.84f);
   draw(s,200000+id*16+part.number,at,rot,{lit,lit,lit});
  }
 }
 // NTSC door shots use a 224-line aperture centered in the 240-line buffer.
 for(int y=0;y<H;y++){
  float f=float(y)/H;
  float level=(f<8.f/240||f>=232.f/240)?0.f:clamp((alley?1.20f:1.04f)-f*f*.92f,.12f,.93f);
  for(auto&c:span(s.pixels.data()+y*W,W))c=tint(c,level,level,level);
 }
 s.cam=old;return true;
}
}
