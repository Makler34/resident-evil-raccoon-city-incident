#pragma once
// R108.scd, proc 9. The fuse is a room effect, paused with the shot.
// ESP 25, 22 and 28 come from this room's ARD (#8, not the alley fire).
namespace wire {
// P9 +2150, +2168, +2186 leave group 1..3 on the gate until exit.
inline void gate(Surface&s,int age){
 if(s.cam->physical!=0x108||age<0)return;
 stage::sprite(s,{0x10822,0,1280,{-9663,-1426,-21558}},age);
 stage::sprite(s,{0x10822,0,2048,{-9743,-1687,-21588}},age);
 stage::sprite(s,{0x10822,0,2560,{-9663,-1587,-21588}},age);
}
// EM16 Em10_Firedm. Anchor the core ESP 05 sprites to the actual posed
// skeleton. Only a lethal impact of this room's drum ignites a body.
// A separate cosmetic stream keeps a stable offset and the two limb sizes.
inline void bodies(Surface&s,Game&g){
 if(g.blastAge<0||!g.blastHit)return;
 for(int i=0;i<g.w.enemyCount;i++){
  const auto&e=g.w.enemies[i];
  if(e.room!=s.cam->physical||e.hp||e.state==9||e.slot<0||e.slot>=31||
     !(g.blastHit&(1u<<e.slot))||!g.cast.contains(i)||e.type<28||e.type>31)continue;
  const auto&sp=g.cast.at(i);if(!sp.pose.ready)continue;
  const auto&m=assets.models.at(enemyModel(e));if(m.bones.size()!=11)continue;
  Mat rot[MaxParts];V xyz[MaxParts];locomotion::skeleton(m,sp.pose,{e.p.x,e.y,e.p.z},e.yaw,rot,xyz);
  U seed=0x9e3779b9u*unsigned(e.pc+e.slot);
  auto rnd=[&](){seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;return int(seed&255);};
  auto burn=[&](int bone,int size,V at=V{}){
   int scale=(rnd()<<4)+size;
   stage::sprite(s,{5,0,scale,xyz[bone]+rot[bone]*at},g.propAge+rnd());
  };
  burn(6,0x1a00,{128.f-rnd(),428.f-rnd(),128.f-rnd()});
  burn(10,0x800);burn(7,0x800);
 }
}
inline void closeup(Surface&s,int tick){
 if(tick<54380){
  fill(s.pixels.begin(),s.pixels.end(),0xff000000u);return;
 }
 if(tick<54384){
  int subtract=clamp((54384-tick)*48,0,255);
  for(auto&c:s.pixels){
   auto sub=[&](int bit)->U{return U(max(0,int((c>>bit)&255)-subtract))<<bit;};
   c=0xff000000u|sub(16)|sub(8)|sub(0);
  }
  return;
 }
 if(tick<54414)return;
 int age=(tick-54414)/2;
 // Sce_espr_on2 +1568..1622. The two loops cancel and re-issue each
 // group on successive Evt_next calls. A negative screen Y is up.
 const V lower{-9663,-1426,-21558},top{-9743,-1687,-21588},middle{-9663,-1587,-21588};
 int grow=0x600,main=0x600,inc=10;
 for(int k=0;k<min(age/3,10);k++){
  inc+=15;grow+=80+inc;
  inc+=15;main+=256+inc;
 }
 auto flame=[&](int id,int scale,V pos,int phase){
  // Under the gateway close-up camera, limit the additive pass to the
  // room's half-light blend, avoiding clipping where both loops overlap.
  stage::sprite(s,{0x10800+id,0,scale,pos},phase,128);
 };
 flame(0x28,grow,middle,age);
 flame(0x22,grow,top,age+1);
 flame(0x25,main,lower,age);
 flame(0x22,main,lower,age+2);
 // Esp 27 sub-sequence 9, emitted at the end of each pass and again
 // after the lighter sound. Play its own secondary ten-frame loop.
 for(int start:{15,30,50}){
  int t=age-start;
  if(t>=0&&t<12)flame(0x27,768,{-9446,-1882.f+t*62,-21990},10+t%10);
 }
}
}
