#pragma once
// Local cylinders for hard contact, plus a separate clearance envelope
// used when placing long meshes. Render positions use the exact same
// bind offsets and skinning inputs as Surface::drawModel.
namespace lab {
struct BodyDisc {
 Pt at;int radius;
 Pt placed(Pt p,const Mat&axes)const{
  auto q=axes*V{at.x,0,at.z};return {p.x+q.x,p.z+q.z};
 }
};
struct BodySpace {
 vector<BodyDisc> discs,clearance,rotors;
 float reach=0;
};
inline void rotor(Pose&pose,const Spec&s,int age){
 if(s.game!=3||s.ai!=0x3e)return;
 bool lightRotor=s.em==0x3e;
 for(int bone:{lightRotor?1:2,lightRotor?4:7}){
  auto a=pose.angles[bone];
  a.y+=locomotion::rad((age*0x110)&4095);
  pose.joints[bone]=locomotion::rotation(0,a);
 }
}
inline void bounds(const Model&m,const Pose&pose,float yaw,V&lo,V&hi){
 Mat rot[MaxParts];V pos[MaxParts];
 locomotion::skeleton(m,pose,{},yaw,rot,pos);
 lo={1e8f,1e8f,1e8f};hi=lo*-1;
 for(const auto&part:m.bones)for(const auto&v:part.vert){
  auto apply=[&](int i){return pos[i]+rot[i]*(v.p+(v.skin?m.bones[i].bias:V{}));};
  V b=apply(v.a)*(1-v.w)+apply(v.b)*v.w;
  lo={min(lo.x,b.x),min(lo.y,b.y),min(lo.z,b.z)};
  hi={max(hi.x,b.x),max(hi.y,b.y),max(hi.z,b.z)};
 }
}
inline bool gator(const Spec&s){return s.game==2&&s.em==0x23;}
inline bool machine(const Spec&s){return s.game==3&&s.ai==0x3e;}
inline bool oversized(const Spec&s){return gator(s)||machine(s)||(s.game==3&&s.ai==0x38);}
inline void jaws(BodySpace&shape,const Model&m,const Pose&pose){
 // RE2 EM23.C, nOba=3. The fourth prepared descriptor is not active.
 Mat rot[MaxParts];V pos[MaxParts];
 locomotion::skeleton(m,pose,{},0,rot,pos);
 shape.discs.clear();
 auto jaw=[&](float x,int radius){
  V q=pos[7]+rot[7]*V{x,0,0};
  shape.discs.push_back({{q.x,q.z},radius});
  shape.reach=max(shape.reach,q.x+radius);
 };
 jaw(3000,600);jaw(450,1450);jaw(1900,950);
}
inline BodySpace envelope(const Spec&s,int motion){
 BodySpace shape;
 const auto&m=assets.models.at(s.token);
 Performer actor;actor.token=s.token;
 actor.set(m,s.motion(motion),0,0,{},0,0);
 // Keep the stock OBA for motion. During placement also reject the
 // footprint of the individual mesh sections outside the root capsule.
 // Small cells follow asymmetrical arms, tails and wings without treating
 // empty corners of one large bounding rectangle as occupied.
 Mat rot[MaxParts];V pos[MaxParts];
 locomotion::skeleton(m,actor.pose,{},0,rot,pos);
 struct Span{float x0=1e8f,x1=-1e8f,z0=1e8f,z1=-1e8f;};
 map<pair<int,int>,Span> cells;
 const float step=float(clamp(s.radius,160,360));
 for(const auto&part:m.bones)for(const auto&v:part.vert){
  auto apply=[&](int i){return pos[i]+rot[i]*(v.p+(v.skin?m.bones[i].bias:V{}));};
  V b=apply(v.a)*(1-v.w)+apply(v.b)*v.w;
  auto&c=cells[{int(floorf(b.x/step)),int(floorf(b.z/step))}];
  c.x0=min(c.x0,b.x);c.x1=max(c.x1,b.x);c.z0=min(c.z0,b.z);c.z1=max(c.z1,b.z);
 }
 for(auto&[index,c]:cells){
  Pt center={(c.x0+c.x1)*.5f,(c.z0+c.z1)*.5f};
  int r=max(1,int(ceilf(length(c.x1-c.x0,c.z1-c.z0)*.5f)));
  shape.clearance.push_back({center,r});
  shape.reach=max(shape.reach,length(center.x,center.z)+r);
 }
 return shape;
}
} // lab
