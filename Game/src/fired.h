#pragma once
// EM16 Em10_Firedm, em16.c +121..125 and +1245..1264. The live
// burning variant uses sub-sequence 0 on the trunk and both arms.
struct AttachedFire {
 vector<stage::Emitter> effects;
 int count=0;
 static bool active(const Enemy&e){
  if(e.room==0x10d&&e.type==30)return (enemyData(e).mode&0x80)!=0;
  if(e.room!=0x109||e.type!=32)return false;
  int mode=enemyData(e).mode;
  return (mode&0x80)&&(mode&0x7f)!=10;
 }
 void attach(const Enemy&e,const Model&m,Pose&pose,V at,float yaw,bool dog=false){
  Mat rot[MaxParts];V xyz[MaxParts];
  locomotion::skeleton(m,pose,at,yaw,rot,xyz);
  if(effects.size()<count+4)effects.resize(count+4);
  if(dog||e.type==32){
   // R109.BIN member 2 +0x5b54, em20_esp_tbl in Em20_Esp_set.
   auto spark=[&](int bone,int size,V offset){
    if(!(pose.show&(1u<<bone)))return;
    pose.polyLevel[bone]=0xa0d0e0;
    effects.at(count++)={5,0,size,xyz[bone]+locomotion::mulQ(rot[bone],offset)};
   };
   spark(0,5120,{-200,220,0});spark(1,5120,{600,220,0});
   spark(7,2816,{0,50,0});spark(15,3072,{0,30,0});
   return;
  }
  for(int joint:{6,0,1})pose.polyLevel[joint]=0x404040;
  for(int joint:{4,2,9,7})pose.polyLevel[joint]=0x606060;
  // Offsets and sizes are per actor. Rebuild them deterministically
  // from its SCD identity without advancing the combat RNG.
  stage::smoke::Stream stream{0x9e3779b9u*unsigned(e.pc+e.slot)};
  V local{128.f-stream.next(),428.f-stream.next(),128.f-stream.next()};
  for(int joint:{6,1,4}){
   V anchor=xyz[joint];
   if(joint==6)anchor=anchor+locomotion::mulQ(rot[joint],local);
   int scale=(stream.next()<<4)+(joint==6?0x1a00:0x800);
   effects.at(count++)={5,0,scale,anchor};
  }
 }
 void paint(Surface&s,const Game&g)const{
  if(!count)return;
  // All six sprites start together. Stop them with the picture for
  // the cut change. R10D P13 +1984 clears all six on leaving this shot.
  int phase=g.story==Story::Open?(g.poseTick()-4452)/2:g.propAge+3;
  for(int i=0;i<count;i++)stage::sprite(s,effects[i],max(0,phase),256,true);
 }
};
