#pragma once
#include "motion.h"

// Visual state belongs to the simulation tick, never to the paint handler.
// A paused game and a sparse screenshot trace therefore use the same poses.
struct Performer {
 Pose pose{};
 action::Id id;
 int frame=0,blend=0,period=8;
 int state=-1,token=-1,pitch=0,roll=0;
 float heading=0;
 bool facing=false;
 int count()const{return action::find(id).count();}
 void set(const Model&m,action::Id next,int k,int fade,Pt p,float yaw,int room,bool jill=false,int re2Hero=0){
  pose.support={};pose.turn=0;
  auto&bank=action::find(next);
  if(bank.bones!=int(m.bones.size()))throw runtime_error("Animation/skeleton mismatch");
  if(next!=id||k==0&&frame>0&&frame+1<bank.count()){
   id=next;period=fade+1;blend=pose.ready?fade:0;
  }
  frame=clamp(k,0,bank.count()-1);
  auto&f=bank.seq[frame];
  using namespace locomotion;
  if(jill){
   int weight=blend*4096/period;
   blendPose(pose,m,f,re2Hero,bank.split?14:0,weight/256,true,p,yaw,room);
  }else{
   int w=blend*4096/period;
   V root=f.origin;
   if(auto q=action::rootScale.find(token);q!=action::rootScale.end())root.y*=q->second/4096.f;
   pose.origin=root*((4096-w)/4096.f)+pose.origin*(w/4096.f);
   pose.anklesFromBody=false;
   for(int i=0;i<bank.bones;i++){
    auto a=w?hokan(pose.angles[i],f.rot[i],w,false):f.rot[i];
    pose.angles[i]=a;pose.joints[i]=rotation(0,a);
   }
   pose.ready=true;
  }
  if(blend)--blend;
 }
};
