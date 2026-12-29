// EM20-only adapter for the two pBlock formats (ROOT_CK.C / game/root_ck.c).
// The room supplies the graph. The animal supplies the cadence of requests.
struct DogGuide {
 struct Area{int x,z,w,h,level;U links;};
 Bytes bytes;
 bool old;
 int count;
 DogGuide(int room):bytes(assets.rooms.at(room).dogBlocks),old(room==Hall),
  count(unbounded(Read{bytes}.u(),1,16)){}
 Bytes row(int i)const{return offset(bytes,old?4+12*i:8+48*i);}
 Area area(int i)const{
  auto s=row(i);Read q{s};
  int x=int(q.h()),z=int(q.h());
  int w=old?int(q.h()):q.u(),h=old?int(q.h()):q.u();
  int level=old?0:int(Read{offset(s,46)}.h());
  U links=Read{offset(s,old?10:40)}.u()&((1u<<count)-1);
  return {x,z,w,h,level,links};
 }
 int locate(Pt p,int floor)const{
  for(int i=count-1;i>=0;--i){
   auto n=area(i);
   if(n.level&&n.level!=floor+17)continue;
   if(U(int(p.x)-n.x)<U(old?n.w-n.x:n.w)&&U(int(p.z)-n.z)<U(old?n.h-n.z:n.h))return i;
  }
  return -1;
 }
 Pt center(int i)const{
  auto n=area(i);
  // Mode 1 reads the two signed words at +4 and +6, even in RE3.
  return {float((n.x+SHORT(n.w))>>1),float((n.z+SHORT(n.h))>>1)};
 }
 struct Gate{Pt p;int radius;bool vertical;};
 Gate gate(int a,int b)const{
  if(!old){
   int id=Read{offset(row(a),8+b)}.b();
   Read q{offset(bytes,Read{offset(bytes,4)}.u()+8*id)};
   return {{q.h(),q.h()},q.u(),bool(q.b())};
  }
  auto p=area(a),q=area(b);
  bool across=p.z==q.h||p.h==q.z;
  int lo=across?max(p.x,q.x):max(p.z,q.z);
  int hi=across?min(p.w,q.w):min(p.h,q.h);
  float mid=float((lo+hi)>>1);
  return {across?Pt{mid,float(max(p.z,q.z))}:Pt{float(max(p.x,q.x)),mid},(hi-lo)/2,!across};
 }
 int cost(int prev,int node,int next)const{
  auto s=row(node);
  int p=Read{offset(s,24+prev)}.b(),n=Read{offset(s,24+next)}.b();
  int table=Read{offset(bytes,6)}.u()+Read{offset(s,42)}.u();
  return Read{offset(bytes,table+p*Read{offset(s,44)}.b()+n)}.b();
 }
 // Search simple paths. RE3 has stored edge costs between entry/exit
 // gates, RE2 measures the segments between shared boundaries.
 bool route(int from,int to,Pt p,Pt target,Pt&dest,int&via)const{
  int best=INT_MAX;
  auto distance=[&](Pt a,Pt b){return int(dist(a,b))>>(old?0:8);};
  Pt second{};
  auto visit=[&](auto&&self,int prev,int node,int first,Pt here,Pt after,U seen,int length)->void{
   if(node==to){
    length+=distance(here,target);
    if(length<best){best=length;via=first;second=first==to?target:after;}
    return;
   }
   for(U links=area(node).links&~seen;links;links&=links-1){
    int i=countr_zero(links);
    Pt q=gate(node,i).p;
    int k=length+(old||prev<0?distance(here,q):cost(prev,node,i));
    if(k<best)self(self,node,i,prev<0?i:first,q,node==first?q:after,seen|(1u<<i),k);
   }
  };
  via=-1;visit(visit,-1,from,-1,p,{},1u<<from,0);
  if(via<0)return false;
  auto g=gate(from,via);
  dest=g.p;
  // Look through a portal only if the moving cylinder fits on both sides.
  float a=g.vertical?p.x:p.z,b=g.vertical?second.x:second.z,c=g.vertical?g.p.x:g.p.z;
  float t=b==a?-1:(c-a)/(b-a);
  if(t>=0&&t<=1){
   float s=g.vertical?p.z:p.x,w=g.vertical?second.z:second.x;
   float gap=abs(s+t*(w-s)-(g.vertical?g.p.z:g.p.x));
   if(gap+600<=g.radius)dest=second;
  }
  return true;
 }
};
bool dogRequest(Dog&d,Pt goal,float y,bool random){
 auto&e=combatant(d.index);
 DogGuide guide(e.room);
 if(!d.rootCount)d.rootCount=d.re3?8:7;
 --d.rootCount;
 if(!d.re3||!d.rootCount){
  if(d.stamp>=0&&d.re3){
   auto a=d.neckRoot,b=d.heroFocus;
   d.direct=clearShot(e.room,{a.x,a.z},a.y,{b.x,b.z},b.y);
  }else d.direct=clearShot(e.room,e.p,e.y-950,goal,y-950);
 }
 d.fromArea=guide.locate(e.p,int(-e.y/1800));
 d.toArea=random?d.walkArea:guide.locate(goal,int(-y/1800));
 if(d.toArea<0||d.fromArea<0){d.via=-1;if(!random)d.walkGoal=goal;return false;}
 if(random)goal=guide.center(d.walkArea);
 if(d.fromArea==d.toArea){
  d.walkGoal=goal;d.via=-1;return true;
 }
 if(d.rootCount)return false;
 return guide.route(d.fromArea,d.toArea,e.p,goal,d.walkGoal,d.via);
}
int dogChase(Dog&d,Pt goal,float y,bool run){
 auto&e=combatant(d.index);
 bool fresh=dogRequest(d,goal,y,false);
 if((run&&d.re3&&d.direct)||(!fresh&&d.via<0))d.walkGoal=goal;
 d.aimPoint=d.walkGoal;
 return dogRoute(d,d.walkGoal);
}
