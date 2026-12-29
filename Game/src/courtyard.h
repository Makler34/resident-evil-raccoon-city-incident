#pragma once
#include "events.h"
// SLUS-00923 R110.scd proc15.  Timings below are relative to the cut-4
// switch or to AOT 1's escape sequence. The angular units are 1/4096 turn.
// These keys describe locked shots only. There is no input in a shot.
namespace courtyard {
struct Mark {int tick,cut,x,z,yaw,nx,nz,nyaw;};
constexpr Mark approach[]={
 {0,4,12880,-18500,512,20687,-24889,2539},
 {203,4,12880,-18500,512,20687,-24889,2539},
 {221,4,12880,-18500,512,20281,-24525,2541},
 {245,4,12658,-18288,512,19698,-23848,2537},
 {262,5,12465,-18104,512,19270,-23337,2529},
 {265,5,13490,-18075,512,17150,-23000,2643},
 {289,5,13446,-18033,512,17072,-22904,2643},
 {344,7,12855,-17470,512,14961,-19656,2571},
 {408,7,12396,-17031,512,13781,-18427,2527},
 {428,1,12196,-16840,512,13476,-18030,2549}
};
// Early choice, main 59857..60082. The camera changes before Jill evades.
constexpr Mark escape[]={
 {0,7,12475,-17696,512,17040,-18870,2624},
 {12,7,12450,-17672,512,17040,-18870,2624},
 {24,7,12144,-17379,512,17040,-18870,2624},
 {36,7,12122,-17358,3904,17040,-18870,2624},
 {48,7,12407,-16805,3360,16853,-18647,2624},
 {60,7,13377,-14717,3360,14721,-16288,2624},
 {72,7,13373,-14711,3360,14391,-15444,2624},
 {84,7,13363,-14714,3360,14027,-13611,2624},
 {96,7,13413,-14093,3104,12951,-12564,2624},
 {108,7,13565,-11377,3104,12221,-11724,2624},
 {112,7,13583,-10652,3104,12155,-11644,2624}
};
// If cut 5 or 7 was already active the original uses cut 3, then cut 1.
constexpr Mark late[]={
 {0,3,12199,-16260,512,15352,-20099,2573},
 {9,3,12178,-16240,512,15148,-19891,2573},
 {62,3,13602,-20111,3666,11908,-16013,3133},
 {70,1,14572,-18558,3322,11937,-15750,3413},
 {103,1,14769,-13041,3064,13097,-14327,3413}
};
inline void sample(World&w,span<const Mark> keys,int tick){
 auto next=upper_bound(keys.begin(),keys.end(),tick,[](int t,const Mark&k){return t<k.tick;});
 auto&a=next==keys.begin()?keys.front():*prev(next);
 auto&b=next==keys.end()?a:*next;
 float f=b.tick==a.tick?0:clamp01(float(tick-a.tick)/(b.tick-a.tick));
 auto pos=[&](int x,int z,int x2,int z2){return Pt{x+(x2-x)*f,z+(z2-z)*f};};
 auto rot=[&](int start,int dest){return locomotion::rad(start+int(lround(locomotion::delta(dest-start)*f)));};
 auto&h=w.jill;h.cut=a.cut;h.p=pos(a.x,a.z,b.x,b.z);h.yaw=rot(a.yaw,b.yaw);
 for(int i=0;i<w.enemyCount;i++){
  auto&e=w.enemies[i];if(e.room!=h.room||e.type!=52)continue;
  e.p=pos(a.nx,a.nz,b.nx,b.nz);e.yaw=rot(a.nyaw,b.nyaw);e.age++;
  e.state=(a.nx==b.nx&&a.nz==b.nz)?0:1;
 }
}
inline void retreat(World&w,bool lateChoice,int elapsed){
 if(lateChoice)sample(w,late,elapsed);else sample(w,escape,elapsed);
}
}