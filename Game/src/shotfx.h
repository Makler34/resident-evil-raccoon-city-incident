// CORE00 ESP 00, 01 and 02. Called by smoke::System while all particles
// are still in the common ordering table.
void ordnance(const Game&g){
 auto add=[&](V at,int frame,int clip,int size,int abr){
  auto center=s.cam->project(at);
  if(center.z>=512)effects.push_back({center,frame,0x40000+clip,size,abr});
 };
 for(auto&[i,a]:g.practice.actors){
  int age=g.propAge-a.muzzle;if(a.muzzle<0||age<0||age>2)continue;
  const auto&e=a.body;Mat joints[MaxParts];V pos[MaxParts];
  locomotion::skeleton(assets.models.at(e.type),g.cast.at(i).pose,{e.p.x,e.y-a.altitude,e.p.z},e.yaw,joints,pos);
  // CORE00 sub 14..16 also occurs in the ejection tile set at 9+5.
  for(int bit:{1,2})if(a.volley&bit)
   add(pos[1]+joints[1]*V{30,200,bit==1?-2060.f:2060.f},5+age,5,2048,1);
 }
 for(auto&shot:g.exhaust){
  int age=g.propAge-shot.at;
  if(shot.at<0||age<0||age>24)continue;
  auto local=[&](float x,float y,float z){return shot.origin+shot.hand*V{x,y,z};};
  if(shot.weapon==3&&age<3)add(local(100,450,0),age,1,4096,1);
  if(shot.weapon==4){
   if(age<3)add(local(100,1500,0),age,1,10240,1);
   // pl_w03_t2_move: cross of four short bursts plus two expanding puffs.
   if(age<4)for(auto delta:{V{0,0,-200},V{0,0,200},V{200,0,0},V{-200,0,0}})
     add(local(100+delta.x,1930,delta.z),age,2,4096,1);
   if(age<6)for(int j=0;j<2;j++){
    int size=j?4864:4096;
    for(int k=0;k<=age;k++)size+=size>>3;
    add(local(100.f+5*(age+1)*(age+2),float(1300+400*j+(200+37*j)*age),0),age+2,3,size,1);
   }
   continue;
  }
  // Case momentum is fixed in world coordinates after ejection.
  bool shell=shot.weapon==-4;
  int t=age+1;
  V root=shell?local(157,490,0):local(100,150,0);
  float dy=float((shell?-20:-50)*t+9*t*(t-1)/2);
  V a=root+locomotion::bodyYaw(0,shot.yaw+pi*.5f)*V{float((shell?80:152)*t),dy,0};
  if(a.y<g.height())add(a,(age+1)&7,shell?5:4,shell?2816:2048,4);
 }
 // Esp_24, Esp_2B. Spawn three drops in successive updates.
 for(auto&hit:g.impacts){
  int age=g.propAge-hit.first;
  if(hit.first<0||age<0||age>=14)continue;
  Stream rng{0x9e3779b9u*unsigned(hit.first+1)+unsigned(hit.size)};
  for(int j=0;j<=min(2,age);j++){
   int t=age+1-j;
   int angle=(j==0?0:j==1?0xe00:0xa00)+int(int8_t(rng.next()))*(j==1?4:2);
   int vx=50+10*j,vy=(j==0?-50:j==1?-80:-100)+(rng.next()&15);
   if(t>12)continue;
   V delta{float(vx*t),float(vy*t+9*t*(t-1)/2),0};
   V p=hit.at+locomotion::bodyYaw(0,hit.yaw+locomotion::rad(angle))*delta;
   add(p,min(13,2+t),0,hit.size,0);
  }
 }
}
