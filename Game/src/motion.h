#pragma once
#include "action.h"
namespace locomotion {
inline Mat transposeM(Mat a){return {{a.a.x,a.b.x,a.c.x},{a.a.y,a.b.y,a.c.y},{a.a.z,a.b.z,a.c.z}};}
inline int ticks(float a){return int(lroundf(a*(4096.f/tau)));}
inline Mat rows(int a,int b,int c,int d,int e,int f,int g,int h,int i){
 constexpr float q=1.f/4096;
 return {{a*q,d*q,g*q},{b*q,e*q,h*q},{c*q,f*q,i*q}};
}
inline void trig(int game,int v,int&s,int&c){
 int i=(abs(v)&4095)*2;
 auto t=game?rotate2:rotate3;
 s=v<0?-t[i]:t[i];c=t[i+1];
}
inline Mat bodyYaw(int actor,float yaw){
 int s,c;trig(actor,ticks(yaw),s,c);return rows(c,0,s,0,4096,0,-s,0,c);
}
inline int mul12(int a,int b){return (a*b)>>12;}
inline Mat rotation(int actor,V a){
 int sx,cx,sy,cy,sz,cz;
 int table=actor==1; // RotMatrix in RE3 uses its own sine table.
 trig(table,ticks(a.x),sx,cx);trig(table,ticks(a.y),sy,cy);trig(table,ticks(a.z),sz,cz);
 auto q=mul12;
 // RotMatrix (RE2) and RotMatrix_gte (RE3) round intermediate products
 // in different orders, especially at negative angles.
 if(actor==3){ // RotMatrixZYX_gte, SLUS-00923 80089ee4
  int a=q(cx,sy),b=q(sx,sy);
  return rows(q(cz,cy),q(cz,b)-q(cx,sz),q(cz,a)+q(sx,sz),
              q(sz,cy),q(sz,b)+q(cx,cz),q(sz,a)-q(sx,cz),
              -sy,q(cy,sx),q(cy,cx));
 }
 if(actor){
  int yz=q(-sy,cz),ys=q(-sy,sz);
  return rows(q(cz,cy),q(-sz,cy),sy,
    q(sz,cx)-q(yz,sx),q(cz,cx)+q(ys,sx),q(-cy,sx),
    q(sz,sx)+q(yz,cx),q(cz,sx)-q(ys,cx),q(cy,cx));
 }
 int a0=q(cx,sy),b0=q(sx,sy);
 return rows(q(cz,cy),-q(sz,cy),sy,
   q(b0,cz)+q(cx,sz),q(cx,cz)-q(b0,sz),-q(cy,sx),
   q(sx,sz)-q(a0,cz),q(sx,cz)+q(a0,sz),q(cy,cx));
}
inline V normalized12(V raw){
 V v=raw*4096;
 unsigned n=unsigned(int(v.x)*int(v.x)+int(v.y)*int(v.y)+int(v.z)*int(v.z));
 if(!n)return {};
 int shift=0;
 while(n>255){n>>=2;shift++;}
 while(n<64){n<<=2;shift--;}
 float scale=float(normalTable[n-64])/float(1<<(shift+3));
 return quantized(v*scale)*(1.f/4096);
}
inline Mat hMatrix(Mat old,Mat target,int rate){
 auto avg=[&](V a,V b){
  return (quantized(a*float(4096-rate))+quantized(b*float(rate)))*(1.f/4096);
 };
 auto outer=[](V a,V b){return quantized(cross(a,b)*4096)*(1.f/4096);};
 Mat m=transposeM({avg(old.a,target.a),avg(old.b,target.b),avg(old.c,target.c)});
 V c=outer(m.a,m.b),a=outer(m.b,c);
 if(dot(a,a)<1e-6f||dot(c,c)<1e-6f)return target;
 return transposeM({normalized12(a),normalized12(m.b),normalized12(c)});
}
inline V hokan(V old,V next,int weight,bool re2){
 auto mix=[&](int a,int b){
  if(re2){
   a&=4095;
   if(abs(b-a)>2048)b+=b<a?4096:-4096;
  }else{
   b&=4095;
   if(abs(a-b)>2048)a+=a<b?4096:-4096;
  }
  return (mul12(a,weight)+mul12(b,4096-weight))*(tau/4096);
 };
 return {mix(ticks(old.x),ticks(next.x)),mix(ticks(old.y),ticks(next.y)),mix(ticks(old.z),ticks(next.z))};
}
// RE3 sub.c: Leg_ik, Leg_ik_kan, Leg_ik_floor and Leg_ik_set.
// Targets and joint offsets use eighths, and the two bone lengths in the
// PLW record are more precise than the mesh's rounded bind translations.
inline void bendLeg(Mat&hip,Mat&knee,V v,int a,int b){
 int x=int(v.x),y=int(v.y),z=-int(v.z);
 int dxy=SquareRoot0(x*x+y*y),d=SquareRoot0(x*x+y*y+z*z);
 if(!dxy||!d)return;
 int c=dxy*4096/d,s=z*4096/d;
 Mat tilt=rows(4096,0,0,0,c,s,0,-s,c);
 c=y*4096/dxy;s=x*4096/dxy;
 Mat bend=compose(rows(c,s,0,-s,c,0,0,0,4096),tilt);
 if(d<a+b){
  c=((d*d+a*a-b*b)*8/a)*256/d;
  c=clamp(c,-4096,4096);
  s=SquareRoot0(0x1000000-c*c);
  bend=compose(bend,rows(c,s,0,-s,c,0,0,0,4096));
  c=((a*a+b*b-d*d)*16/a)*128/b;
  c=clamp(c,-4096,4096);
  s=SquareRoot0(0x1000000-c*c);
  knee=rows(-c,-s,0,s,-c,0,0,0,4096);
 }
 hip=compose(hip,bend);
}
inline void legs(const Model&m,const Frame&f,Mat*local,V root,Pt p,float yaw,Pose&pose,int room){
 Mat facing=bodyYaw(0,yaw);
 Mat upper=compose(facing,local[0]),pelvis=compose(upper,local[8]);
 V origin=(mulQ(facing,root)+mulQ(upper,m.bones[8].delta))*8;
 auto rise=flight(room,p,800);
 for(int j=0;j<2;j++){
  int hip=9+3*j,knee=hip+1,foot=knee+1;
  V&ang=pose.angles[hip];ang.y=f.rot[hip].y;
  Mat ma=rotation(0,ang),mb=rows(4096,0,0,0,4096,0,0,0,4096);
  auto q=&legData[j*4];
  V pivot{float(q[0]),float(q[1]),float(q[2])};
  int len1=legData[3],len2=legData[7];
  V start=origin+mulQ(pelvis,pivot);
  V target=mulQ(facing,f.feet[j]*8);
  Pt footXZ{p.x+floorf(target.x/8),p.z+floorf(target.z/8)};
  // Sca_get_ground flag 0x69 includes an 800 unit margin for foot tests.
  // sub.c:774 leaves the second target untouched for G.pEnemy[0] (player).
  if(j==0&&rise){
   auto localFoot=locomotion::local(*rise,footXZ);
   float step=float(riseAt(*rise,localFoot)-riseAt(*rise,locomotion::local(*rise,p)));
   if(root.y<step)target.y=min(target.y,step*8);
  }
  V v=mulQ(transposeM(compose(pelvis,ma)),target-start);
  bendLeg(ma,mb,v,len1,len2);
  local[hip]=ma;local[knee]=mb;
  V t=pose.angles[foot]=f.rot[foot];
  local[foot]=rotation(3,t);
 }
}
inline void blendPose(Pose&pose,const Model&m,const Frame&f,int hero,int clip,int blend,bool quick,Pt p,float yaw,int room=0){
 bool re2=hero!=0;
 pose.actor=hero;pose.anklesFromBody=!hero&&clip>=14;
 int w=pose.ready?blend*(quick?256:512):0;
 V origin=f.origin;
 V root=quantized(origin*((4096-w)/4096.f))+quantized(pose.origin*(w/4096.f));
 Mat local[16];
 for(int i=0;i<15;i++){
  V a=f.rot[i];
  if((re2||i<9)&&w)a=hokan(pose.angles[i],a,w,hero||clip>=14);
  if(re2||i<9||(!w&&clip<14))pose.angles[i]=a;
  local[i]=rotation(re2?1:!hero&&i==1?2:0,a);
 }
 if(!hero&&clip>=14)legs(m,f,local,root,p,yaw,pose,room);
 for(int i=0;i<15;i++){
  if(w&&!re2&&i>=9)pose.joints[i]=hMatrix(pose.joints[i],local[i],(clip<14||i==14?4095:4096)-w);
  else pose.joints[i]=local[i];
 }
 pose.ready=true;pose.origin=root;
}

// RE3 em_sub.c Neck_Dir_ZY / Rot_neck. A supplied point is the world
// position of the target joint, never a precomputed angle or player pose.
inline int atan12(int y){
 int x=4096,z=0;
 for(int k=0;k<12;k++){
  int s=y<0?-1:1,prev=x;
  x+=s*(y>>k);y-=s*(prev>>k);z+=s*atanTable[k];
 }
 return z;
}
struct Look{
 bool active=false;V point{};
 int turn=0,tilt=0;
 void apply(Pose&pose,V from,int facing,int speedY=96,int speedZ=64){
  if(!active&&!turn&&!tilt)return;
  V a=pose.angles[1];
  int y=0,z=0;
  if(active){
   int dx=int(point.x-from.x),dz=int(point.z-from.z),dy=int(from.y-point.y);
   int r=SquareRoot0(dx*dx+dz*dz);
   int heading=dx?-atan12((dz*4096)/dx)-(dx<0?2048:0):(dz>0?3072:1024);
   int pitch=r?-atan12((dy*4096)/r):(dy>0?-1024:1024);
   y=clamp(delta(heading-facing-ticks(pose.angles[0].y)),-512,512)-ticks(a.y);
   z=clamp(delta(pitch),-312,312)-ticks(a.z);
  }
  auto approach=[](int prev,int goal,int speed){
   int d=delta(goal-prev);
   return delta(prev+(abs(d)<speed?d:delta(d+speed)<0?-speed:speed));
  };
  turn=approach(turn,y,speedY);tilt=approach(tilt,z,speedZ);
  a.y+=turn*(tau/4096.f);a.z+=tilt*(tau/4096.f);
  pose.joints[1]=rotation(2,a);
 }
};
struct Driver {
 bool usingWalk=false,walkingBack=false;
 int walkTransition=0;
 Look look;
 int stride=-1,strideKey=-1,strideBlend=0;
 Actor e;
 Pose pose;
 int clip=2,counter=0,mode=-1,hero=-1,room=-1,weapon=0;
 action::Id current;
 int delay=0,nearCheck=0,quiet=0;
 bool wasRunning=false,edgeRun=false,edgeFlip=false;
 int lastSequence=0;
 bool stepping=false,fast=false;
 void reset(){*this=Driver{};}
 void start(int id,const Person&h,const Model&m,int hand=0){
  reset();hero=id;room=h.room;e.Life=h.hp;weapon=hand;
  int level=e.Life<21?2:e.Life<101?1:0;
  e.D_life_u=SCHAR(level);clip=2+level*3;
  current=action::gait(room,clip,weapon);
  blendPose(pose,m,action::find(current).seq[0],id,clip,0,false,h.p,h.yaw);
  auto hit=resolve(id,h.room,h.p,h.p,h.y);e.Col={hit.flags,hit.slope};
 }
 void readPad(Input in,bool direct){
  using namespace original;
  U held=0; bool analog=in.stick&&!direct;
  auto ps=[](int v){return clamp((v+32768)/256,0,255);};
  int x=analog?ps(in.lx):in.x<-.1f?0:in.x>.1f?255:128;
  int y=analog?ps(-int(in.ly)):in.y<-.1f?255:in.y>.1f?0:128;
  if(y<48)held|=1;if(x>176)held|=2;if(y>208)held|=4;if(x<80)held|=8;
  if(in.held&Run)held|=512;
  U trig=(edgeRun||(!wasRunning&&(held&512)))?512:0;
  wasRunning=bool(held&512);edgeRun=false;
  if(!hero&&edgeFlip&&e.Routine_1!=6){
   e.routine(6);
  }
  edgeFlip=false;
  bool pivot=hero&&!((held&5))&&(e.Routine_1==4||e.Routine_1==0);
  if(!hero||(!pivot&&((e.Col.Hit_flg&64)||e.Routine_1>=10))){
   if(hero)trig=0; // No RE3 quick-turn binding for Leon or Claire.
   using namespace bio3;
   Pl_life_u=e.D_life_u;
   switch(e.Routine_1){
    case 0:pl_mv00_pad(&e,held,trig);break;case 1:pl_mv01_pad(&e,held,trig);break;
    case 2:pl_mv02_pad(&e,held,trig);break;case 3:pl_mv03_pad(&e,held,trig);break;
    case 4:pl_mv04_pad(&e,held,trig);break;case 6:break;
    case 10:pl_mv_slope_walk_pad(&e,held,trig);break;
    case 14:pl_mv_slope_back_pad(&e,held,trig);break;
    case 15:pl_mv_slope_run_pad(&e,held,trig);break;
    default:throw runtime_error("RE3 movement");
   }
   e.D_life_u=SCHAR(Pl_life_u);
  }else{
   using namespace bio2;
   Pl_stk_in=!analog;Ana_mode=10;
   if(analog)Ana_mode=x<80?(80-x)/8:x==255?10:x>176?(x-176)/8:0;
   switch(e.Routine_1){
    case 0:pl_mv00_pad(&e,held,trig);break;case 1:pl_mv01_pad(&e,held,trig);break;
    case 2:pl_mv02_pad(&e,held,trig);break;case 3:pl_mv03_pad(&e,held,trig);break;
    case 4:pl_mv04_pad(&e,held,trig);break;
    default:throw runtime_error("RE2 movement");
   }
  }
 }
 void select(const Model&m,bool enemyFront){
  int state=e.Routine_1,life=e.D_life_u;
  bool init=e.Routine_2==0||mode!=state;
  if(mode!=state||state)quiet=0;
  if(init)nearCheck=0;
  mode=state;fast=state==6;
  if(fast){
   bio3::pl_mv06(&e,nullptr,nullptr,0);
   clip=e.Move_no;return;
  }
  bool stair=state==10||state==14||state==15;
  if(stair){
   if(e.Routine_2==0){
    U a=state==15?bio3::Pl_slope_dir_run(&e,1):bio3::Pl_slope_dir(&e,1);
    e.Routine_2=(a&4096)?1:2;
   }
   if(e.Routine_2==1){
    clip=14+(e.Move_no&3)+(life?4:0);
    e.Move_cnt%=int(m.clips[clip].size());return;
   }
   init=e.Routine_2==2;
   state=state==10?1:state==14?3:2;
  }
  int next=life*3;
  switch(state){
   case 0:
    next+=2;
    if(!hero&&life==0&&weapon!=10&&weapon!=11){
     if(++quiet>241)next=quiet<=241+int(m.clips[12].size())?12:13;
    }
    break;
   case 1:case 4:break;
   case 2:next+=1;break;
   case 3:
    next=life?10:9;
    if(!life){
     if(nearCheck<=0){nearCheck=15;next=enemyFront?11:9;}
     else if(clip==11)next=11;
     nearCheck--;
    }
    break;
  }
  if(init||next!=clip){
   bool changeBack=state==3&&!init;
   e.Move_no=next;e.Hokan_flg=7;
   e.Move_cnt=changeBack?(next==9?e.Move_cnt/7*7:e.Move_cnt):0;
   clip=next;e.Move_cnt%=int(m.clips[clip].size());
  }
  e.Routine_2=stair?3:1;
 }
 // Forward/reverse Spd_get for the already decoded EDD/EMR records.
 // Frame zero resets the base. RE2 pl_mv02 subtracts 17 from the healthy run.
 void travel(const vector<Frame>&frames,int index,bool reverse,bool first){
  if(fast)return;
  bool stairs=clip>=14;
  V d=frames[index].travel;
  if(reverse){
   auto base=index+1<int(frames.size())?frames[index+1].travel:frames.front().travel+frames.back().travel;
   d=d-base;
  }else if(index)d=d-frames[index-1].travel;
  // RE3 pl_mv_slope_back and pl_mv_slope_walk call Spd_get twice
  // on entry. Only the logical frame zero rebuilds the speed base on
  // both calls. For reverse playback its sample index is count - 1.
  if(first&&stairs&&e.Move_cnt!=0)d={};
  if(stairs){
   if(mode==15&&index==0)d.x=30;
   d.x=float(int(d.x*4)/3);
  }
  if(hero&&mode==2&&e.D_life_u<2)d.x-=17;
  e.Spd_x=SHORT(d.x);e.Spd_y=SHORT(d.y);e.Spd_z=SHORT(d.z);
  if(mode==0||mode==4){e.Spd_x=SHORT(!hero&&mode==4?21:0);e.Spd_z=0;return;}
  if(hero&&mode<10)bio2::Add_speedXZ(&e,0);
  else{
   if(mode==10||mode==14||mode==15){
    auto facing=mode==15?bio3::Pl_slope_dir_run(&e,0):bio3::Pl_slope_dir(&e,0);
    int turning=(e.Col.Hit_flg&32)?16:4;
    e.Cdir_y+=clamp(delta(int(facing)-e.Cdir_y),-turning,turning);
   }
   bio3::Add_speedXZ(&e,0);
  }
 }
 bool update(const Model&m,int id,Person&h,Input in,bool direct,bool enemyFront,Body body={},int hand=0){
  if(id!=hero||room!=h.room)start(id,h,m,hand);
  if(weapon!=hand){e.Hokan_flg=7;weapon=hand;}
  // This port is called once per original tick, regardless of the presentation rate.
  edgeRun|=bool(in.pressed&Run);edgeFlip|=bool(in.pressed&Flip);
  stepping=false;
  
  e.Cdir_y=SHORT(lroundf(h.yaw*(4096/tau)));e.Life=h.hp;
  e.Pos_x=int(lroundf(h.p.x));e.Pos_z=int(lroundf(h.p.z));
  V priorHead{};
  if(!hero&&look.active){
   Mat y=bodyYaw(0,h.yaw);
   priorHead=V{h.p.x,ground(0,room,h.p,h.y),h.p.z}+mulQ(y,pose.origin)+mulQ(compose(y,pose.joints[0]),m.bones[1].delta);
  }
  readPad(in,direct);
  bool first=e.Routine_2==0;
  select(m,enemyFront);
  current=action::gait(room,clip,weapon);
  const auto&frames=action::find(current).seq;
  const int count=int(frames.size());
  bool reverse=mode==14&&clip>=14;
  int i=e.Move_cnt%count;if(reverse)i=count-1-i;
  const auto&frame=frames.at(i);
  counter=i;
  if(!hero)blendPose(pose,m,frame,hero,clip,e.Hokan_flg,fast,h.p,rad(e.Cdir_y),room);
  travel(frames,i,reverse,first);
  if(!hero)look.apply(pose,priorHead,e.Cdir_y);
  Contact hit=resolve(hero,h.room,h.p,{float(e.Pos_x),float(e.Pos_z)},h.y,body);
  h.yaw=float(SHORT(e.Cdir_y))*(tau/4096.f);
  bool moved=dist(h.p,hit.p)>.1f;
  h.p=hit.p;h.y=ground(id,h.room,h.p,h.y);e.Col={hit.flags,hit.slope};
  if(e.Hokan_flg)--e.Hokan_flg;
  if(fast)stepping=i==0||i==7;
  else if(mode)stepping=(hero&&clip<14)?(frame.sequence&0x4000)!=0:((mode==3?frame.sequence:lastSequence)&0x200)!=0;
  lastSequence=frame.sequence;e.Move_cnt=(e.Move_cnt+1)%count;
  return moved;
 }
};
}
