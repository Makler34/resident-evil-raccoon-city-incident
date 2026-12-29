// Placing a fallen zombie only by its standing disc lets the face, trunk
// and arms go through scenery. Fit the actual blended skinned pose at its
// current height. Room geometry, collision flags and all doors stay intact.
void fitFall(Enemy&e,const Performer&sp){
 using namespace locomotion;
 if(!sp.pose.ready||sp.token<0)return;
 const auto&m=assets.models.at(sp.token);
 const auto&r=assets.rooms.at(e.room);
 bool hall=e.room==Hall;
 int floor=int(-e.y/1800);
 vector<const original::Shape*> nearby;
 for(const auto&b:r.shapes){
  int k=b.id&15;
  if(floor<b.lo||floor>b.hi||!(b.id&0x8000)||b.r<=b.x||b.b<=b.z)continue;
  if(hall?(k==11||k==12||(b.id&256)):(k>=9))continue;
  auto p=hall?e.p:local(b,e.p);
  if(inside(b,int(p.x),int(p.z),2200))nearby.push_back(&b);
 }
 if(nearby.empty())return;
 Pt origin=e.p,chosen=origin;
 float heading=e.yaw,score=FLT_MAX;
 auto fit=[&](int turn,Pt start){
 float yaw=wrap(e.yaw+rad(turn));
 Mat rot[MaxParts];V pos[MaxParts];
 skeleton(m,sp.pose,{},yaw,rot,pos);
 vector<V> verts;
 for(int k=0;k<int(m.bones.size());++k){
  const auto&part=m.bones[k];
  if(part.vert.size()<=3||!(sp.pose.show&(1u<<k)))continue;
  for(const auto&v:part.vert){
   auto tr=[&](int i){return pos[i]+rot[i]*(v.p+(v.skin?m.bones[i].bias:V{}));};
   V q=tr(v.a)*(1-v.w)+tr(v.b)*v.w;
   if(q.y<0)verts.push_back(q);
  }
 }
 Pt at=start;
 // Treat a corner as two independent constraints, walking the displacement
 // through the normal floor resolver. No jump across a narrow obstruction.
 for(int pass=0;pass<6;++pass){
  Pt prev=at,deepest{};float residual=0;
  for(const auto*ptr:nearby){
   const auto&b=*ptr;int kind=b.id&15;
   bool box=hall?kind==0:kind==1||kind==5||kind==7||kind==8;
   bool diag=!hall&&(b.type&4096);
   Pt c=diag?local(b,at):at;
   float x0=0,x1=0,z0=0,z1=0;
   Pt normal{};
   for(V p:verts){
    if(e.y+p.y<=-(b.hi+1)*1800)continue;
    Pt wpt{at.x+p.x,at.z+p.z};
    Pt q=diag?local(b,wpt):wpt;
    if(q.x<=b.x||q.x>=b.r||q.z<=b.z||q.z>=b.b)continue;
    if(box){
     if(c.x<=b.x)x0=min(x0,b.x-q.x-3);
     if(c.x>=b.r)x1=max(x1,b.r-q.x+3);
     if(c.z<=b.z)z0=min(z0,b.z-q.z-3);
     if(c.z>=b.b)z1=max(z1,b.b-q.z+3);
    }else{
     Pt n{};
     if(hall){
      auto test=collision2(at,wpt,e.room,3);
      if(!(test.flags&0x20))continue;
      n={test.p.x-wpt.x,test.p.z-wpt.z};
     }else{
      // Query just this obstacle. Running the room solver on each point
      // would count the neighbouring wall a second time at a corner.
      using namespace original::bio3;
      COL_OBJ body{int(wpt.x),int(wpt.z),int(at.x),int(at.z),3,3,0};
      SCA_DATA shape{SHORT(b.x),SHORT(b.z),SHORT(b.r),SHORT(b.b),b.id,b.type};
      U old=(U(body.Old_x)<<16)|USHORT(body.Old_z);
      Sca_work.X=int(q.x);Sca_work.Z=int(q.z);
      U hit=0;
      switch(kind){
       case 0:hit=Sca_hit_circle(&body,3,&shape,old);break;
       case 2:hit=Sca_hit_koban_x(&body,3,&shape,old);break;
       case 3:hit=Sca_hit_koban_z(&body,3,&shape,old);break;
       case 4:hit=Sca_hit_hishi(&body,3,&shape,old);break;
       case 6:hit=Sca_hit_naname(&body,3,&shape,old);break;
      }
      if(!hit)continue;
      n={body.Pos_x-wpt.x,body.Pos_z-wpt.z};
     }
     if(n.x*p.x+n.z*p.z<0&&dist(n,{})>dist(normal,{}))normal=n;
    }
   }
   if(box){
    float dx=x0+x1,dz=z0+z1;
    if(dx&&dz){if(abs(dx)<abs(dz))dz=0;else dx=0;}
    normal=diag?Pt{(dx+dz)*128/181,(dz-dx)*128/181}:Pt{dx,dz};
   }
   float d=dist(normal,{});
   if(d<1)continue;
   residual+=d+(box?3200.f:0.f);
   if(d>dist(deepest,{}))deepest=normal;
  }
  if(residual){
   auto normal=deepest;
   float scale=min(1.f,920.f/dist(deepest,{}));
   Pt target{roundf(at.x+normal.x*scale),roundf(at.z+normal.z*scale)};
   float stand=ground(0,e.room,at,e.y);
   auto test=resolve(0,e.room,at,target,stand,{},360);
   if(!(test.flags&0x100)&&dist(test.p,origin)<1700&&abs(ground(0,e.room,test.p,e.y)-e.y)<=1300)
    at=test.p;
  }
  float penalty=residual*40+dist(prev,origin)+abs(turn)*.75f;
  if(penalty<score){score=penalty;chosen=prev;heading=yaw;}
  if(!residual){chosen=prev;heading=yaw;return true;}
  if(dist(prev,at)<1)break;
 }
 return false;
 };
 // If shoulders and legs press on opposite walls, turn along the free
 // tangent. Test alternate headings from the original support, not from
 // a failed attempt on the far side of a corner.
 auto settle=[&](){
  if(fit(0,origin))return;
  for(int delta:{32,64,96,128,160,192,224,256,320,384,448,512,576,672,768,896,1024}){
   if(fit(delta,origin)||fit(-delta,origin))return;
  }
  // With two surfaces meeting at an acute angle the only open space
  // can be to one side. Walk the support out of the corner in short
  // steps, always checking the path to the candidate, not just its end.
  for(float radius:{400.f,800.f,1200.f}){
   for(int a=0;a<4096;a+=512){
    Pt p=origin;bool ok=true;
    for(float d=0;d<radius;){
     d=min(d+260.f,radius);Pt next=pointAt(origin,rad(a),d);
     auto safe=resolve(0,e.room,p,next,ground(0,e.room,p,e.y),{},340);
     if((safe.flags&0x100)||dist(safe.p,next)>12){ok=false;break;}
     p=safe.p;
    }
    if(!ok||abs(ground(0,e.room,p,e.y)-e.y)>1300)continue;
    for(int delta:{0,256,-256,512,-512,768,-768,1024,-1024}){
     if(fit(delta,p))return;
    }
   }
  }
 };
 settle();
 if(dist(origin,chosen)>=1){e.p=chosen;e.y=ground(0,e.room,chosen,e.y);}
 e.yaw=heading;
}
// Exact frozen poses are common after death. Cache only the accepted
// transform. An actor waking, blending, or crossing an updated SCA
// boundary must be evaluated using the live pose and live obstacles.
struct RestingPose {
 Pose pose{};
 int token=-1,room=-1;
 U layout=0;
 Pt p{};
 float y=0,yaw=0;
};
map<int,RestingPose> settled;
void placeFalls(){
 U layout=0;bool indexed=false;
 for(auto&[index,sp]:cast){
  auto it=practice.actors.find(index);
  if(index>=enemyMax&&(it==practice.actors.end()||it->second.hidden||!it->second.spec().zombie()))continue;
  if(index<enemyMax&&(index<0||index>=w.enemyCount||!w.enemies[index].zombie()))continue;
  auto&e=combatant(index);
  if(e.room!=h().room||!(e.state==3||e.state==5||prone(e)||(e.state==6&&index==grabber&&gripPhase==2&&!legBite)))continue;
  if(!sp.pose.ready||sp.token<0)continue;
  sp.pose.support={};sp.pose.turn=0;
  if(!indexed){indexed=true;layout=dogLayout(e.room);}
  auto&last=settled[index];
  if(last.token==sp.token&&last.room==e.room&&last.layout==layout&&
     last.p.x==e.p.x&&last.p.z==e.p.z&&last.y==e.y&&last.yaw==e.yaw&&
     !memcmp(&last.pose,&sp.pose,offsetof(Pose,support))){sp.pose.support=last.pose.support;sp.pose.turn=last.pose.turn;continue;}
  auto body=e;
  fitFall(body,sp);
  last={sp.pose,sp.token,e.room,layout,e.p,e.y,e.yaw};
  // Keep the authored OBA path used by the throw. Moving its disc a
  // second time pushes the player back into the attacker when released.
  // The actual skeleton, including the weapon test, uses the adjusted
  // stance. Blending starts from the original clip on the next step.
  sp.pose.support={body.p.x-e.p.x,body.y-e.y,body.p.z-e.p.z};
  sp.pose.turn=wrap(body.yaw-e.yaw);
  last.pose=sp.pose;
 }
}
