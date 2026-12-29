// Separate diagnostic runner. No changes to the game or its recorded inputs.
#include "main.cpp"
#include <iomanip>
#include <set>
#include <sstream>
static string rid(int id){ostringstream s;s<<hex<<uppercase<<id;return s.str();}
static Pt centre(const Zone& z){
 Pt p; for(auto v:z.a){p.x+=v.x/4;p.z+=v.z/4;}return p;
}
// Pose just behind the point being tested. Do not equate to natural travel.
static bool face(Game& g,int src,const Zone& z,int floor,int pc,bool door){
 auto&h=g.h();h.room=src;h.cut=0;h.hp=200;
 Pt mid=centre(z);
 for(int k=-1;k<4;k++)for(int j=0;j<16;j++){
  Pt aim=mid;
  if(k>=0){aim.x+=(z.a[k].x-mid.x)*.69f;aim.z+=(z.a[k].z-mid.z)*.69f;}
  float yaw=locomotion::rad(j*256);Pt p=pointAt(aim,yaw,-620);
  float level=(floor<128?-floor*1800:assets.rooms.at(src).base);
  h.y=locomotion::ground(0,src,p,level);h.yaw=yaw;h.p=p;
  if(!nearZone(h,z,floor))continue;
  auto hit=locomotion::resolve(0,src,p,p,h.y);
  if(dist(hit.p,p)>2)continue;
  if(door){auto d=g.doorAt();if(d&&d->pc==pc)return true;}
  else{auto t=g.target(2);if(t&&t->pc==pc)return true;}
 }
 return false;
}
static void state(Game&g,int order,int stage){
 g.w.order=order;g.w.rng=4171;
 if(stage>=1){
  for(int n:{0,7,27,37,71,72,74,139})g.w.flags[3][n]=1;
  g.w.nemesis=1;
 }
 if(stage>=2){g.w.flags[9][3]=1;g.w.put({67,1});g.w.put({115,1});}
 if(stage>=3)for(int n:{134,156,157})g.w.opened[n]=1;
 g.syncFlags();
}
static void actions(){
 ofstream cases(outputDir/"locker.tsv");
 cases<<"order\troom\tpc\tkey\tlock\tphase\ttrigger\tactual\titem_before\titem_after\tflag93\tkey_used\tkey_retained\tdoor_pc\n";
 ofstream tr(outputDir/"interaction.tsv"),dr(outputDir/"doors.tsv"),st(outputDir/"shapes.tsv"),eq(outputDir/"economy.tsv");
 tr<<"first_pc\tprior_takes\torder\troom\tpc\tid\tamount\tbit\tphase\tallowed\tpose\tprompt\tapplied\tapplied_again\tqty_delta\tfull_bag\tpersonal\tstored\ttaken\tpersisted\tx\tz\tyaw\n";
 dr<<"order\tsrc\tpc\tdst\tlock\tkey\tphase\tzone\tcandidate\tresult\tlock_after\tentered\tfloor\tland_y\treverse\n";
 eq<<"order\tcheck\tpassed\n";
 st<<"room\tindex\tid\ttype\tx\tz\tr\tb\tlo\thi\ttop\tminX\tminZ\tmaxX\tmaxZ\tbase\n";
 locomotion::flags(false,false,false);
 for(auto&[id,r]:assets.rooms)for(size_t i=0;i<r.shapes.size();i++){
  auto&b=r.shapes[i];
  st<<rid(id)<<'\t'<<i<<'\t'<<b.id<<'\t'<<b.type<<'\t'<<b.x<<'\t'<<b.z<<'\t'<<b.r<<'\t'<<b.b<<'\t'<<b.lo<<'\t'<<b.hi<<'\t'<<b.top<<'\t'<<r.cx<<'\t'<<r.cz<<'\t'<<r.xx<<'\t'<<r.zz<<'\t'<<r.base<<'\n';
 }
 for(int o:{0,1}){
  for(auto&t:dataSet.triggers)if(t.action==2){
   for(int stage:{0,1}){
    Game g;state(g,o,stage);g.h().room=t.src;
    bool ok=available(g.w,t);
    // Acquire earlier overlapping objects in order, never mark them as taken by hand.
    int firstPc=-1,previous=0;
    for(auto&u:dataSet.triggers){
     if(&t==&u)break;
     if(u.src!=t.src||u.action!=2||u.floor!=t.floor||!available(g.w,u)||!u.area.hit({centre(t.area).x,0,centre(t.area).z}))continue;
     if(face(g,u.src,u.area,u.floor,u.pc,false)&&g.pickup(u)){if(firstPc<0)firstPc=u.pc;++previous;g.resume();}
    }
    bool pose=face(g,t.src,t.area,t.floor,t.pc,false);
    Game f=g;for(auto&a:f.w.bag)a={1,1};f.w.equipped=0;
    bool full=f.pickup(t);
    Game b=g;bool prompt=false;
    if(pose){b.use();prompt=b.picked==(&t-dataSet.triggers.data())&&(b.reach||b.page==Screen::Pickup);}
    int q=g.w.amount(t.item);bool applied=g.pickup(t);int delta=g.w.amount(t.item)-q;
    auto saved=g.w;bool twice=g.pickup(t);g.w=saved;
    bool store=false;
    if(applied&&delta>0){
     int i=g.w.find(t.item);auto before=g.w.amount(t.item);int free=-1;
     for(int k=0;k<boxSlots;k++)if(!g.w.boxes[0][k].id){free=k;break;}
     if(i>=0&&free>=0)store=g.w.transfer(false,0,i)&&g.w.transfer(true,0,free)&&g.w.amount(t.item)==before;
    }
    bool persists=false;
    if(applied){
     World w=g.w;w.jill.room=0x100;w.jill.cut=0;w.jill.p={-20400,-20790};w.jill.y=0;
     int ribbon=w.amount(129);if(ribbon==0&&!w.put({129,1}))throw runtime_error("ribbon");
     Saves s;s.directory=outputDir/"scratch"/(rid(t.src)+"-"+to_string(t.pc)+"-"+to_string(stage));
     World again;
     persists=s.write(w,1,false)&&s.read(o,1,again)&&again.order==o&&again.taken[t.bit]==w.taken[t.bit]&&again.readFile[t.item]==w.readFile[t.item]&&again.amount(t.item)==w.amount(t.item)&&again.amount(129)==max(0,ribbon-1);
    }
    tr<<firstPc<<'\t'<<previous<<'\t'<<o<<'\t'<<rid(t.src)<<'\t'<<t.pc<<'\t'<<t.item<<'\t'<<t.amount<<'\t'<<t.bit<<'\t'<<stage<<'\t'<<ok<<'\t'<<pose<<'\t'<<prompt<<'\t'<<applied<<'\t'<<twice<<'\t'<<delta<<'\t'<<full<<'\t'<<int(g.w.readFile[t.item])<<'\t'<<store<<'\t'<<int(g.w.taken[t.bit])<<'\t'<<persists<<'\t'<<g.h().p.x<<'\t'<<g.h().p.z<<'\t'<<locomotion::angle(g.h().yaw)<<'\n';
   }
  }
  for(auto&d:dataSet.doors)for(int stage:{0,1,2,3,4}){
   Game g;state(g,o,stage);
   if(stage==4)g.w.flags[9][3]=0;
   bool found=face(g,d.src,d.area,d.floor,d.pc,true);
   const Door*c=g.doorAt();
   bool rev=any_of(dataSet.doors.begin(),dataSet.doors.end(),[&](const Door&z){return z.src==d.dst&&z.dst==d.src;});
   auto initial=d.lock?int(g.w.opened[d.lock]):0;
   if(found){
    Game test=g;
    int before=d.key!=254&&d.key!=255?test.w.amount(d.key):0;
    test.use();
    int after=d.key!=254&&d.key!=255?test.w.amount(d.key):0;
    bool asks=test.page==Screen::Discard;
    string actual=test.pending?"pending":test.scene()?"scene":(d.lock&&test.w.opened[d.lock]!=initial)?"unlock":(test.timer?"message":(test.page==Screen::Inspection?"inspection":"blocked"));
    cases<<o<<'\t'<<rid(d.src)<<'\t'<<d.pc<<'\t'<<d.key<<'\t'<<d.lock<<'\t'<<stage<<'\t'<<found<<'\t'<<actual<<'\t'<<before<<'\t'<<after<<'\t'<<int(test.w.flags[9][3])<<'\t'<<asks<<'\t'<<(test.w.find(115)>=0)<<'\t'<<test.doorPc<<'\n';
   }
   g.open(d);
   string result=g.pending?"pending":g.scene()?"scene":(d.lock&&g.w.opened[d.lock]!=initial)?"unlock":(g.timer?"message":"blocked");
   bool entered=false;
   if(g.pending){
    auto p=g.pending;
    g.enter(*p);
    entered=g.h().room==d.dst&&g.h().cut>=0&&g.h().cut<int(g.room().pics.size());
   }
   dr<<o<<'\t'<<rid(d.src)<<'\t'<<d.pc<<'\t'<<rid(d.dst)<<'\t'<<d.lock<<'\t'<<d.key<<'\t'<<stage<<'\t'<<found<<'\t'<<(c?c->pc:-1)<<'\t'<<result<<'\t'<<(d.lock?int(g.w.opened[d.lock]):0)<<'\t'<<entered<<'\t'<<d.land.y<<'\t'<<g.h().y<<'\t'<<rev<<'\n';
  }
  auto record=[&](string key,bool condition){eq<<o<<'\t'<<key<<'\t'<<condition<<'\n';};
  World w;w.order=o;w.bag[0]={3,9};w.bag[4]={21,15};w.bag[5]={67,1};
  record("reload",w.loadGun(0,4)&&w.bag[0].n==15&&w.bag[4].n==9);
  record("incompatible",!w.loadGun(0,5)&&w.bag[5].id==67);
  record("shared gun",w.transfer(false,1,0)&&w.equipped==-1&&w.boxes[1][0].id==3&&w.boxes[1][0].n==15&&w.transfer(true,1,0)&&w.bag[0].n==15);
  record("shared story",!w.transfer(false,1,5)&&w.bag[5].id==67);
  World l;l.order=o;l.bag[4]={65,1};l.bag[5]={66,1};
  record("lighter",l.combine(4,5)&&l.amount(67)==1&&!l.amount(65)&&!l.amount(66));
  World a;a.order=o;a.bag[0]={};a.equipped=-1;a.bag[4]={97,1};
  record("powder unarmed",a.combine(1,4)&&a.amount(21)>0&&a.skill[0]==1);
  record("press personal",a.transfer(false,1,1)&&a.skill[0]==1&&a.transfer(true,1,0)&&a.skill[0]==1);
  World x;x.order=o;x.bag[4]={97,1};x.skill[0]=7;
  record("advanced",x.combine(1,4,true)&&x.amount(30)>0&&x.skill[0]==8);
 }
}

static void motion(){
 ofstream slopes(outputDir/"slopes.tsv"),edges(outputDir/"edges.tsv");
 slopes<<"room\tindex\tlane\tdirection\tmode\tx0\tz0\ty0\tx1\tz1\ty1\tprojected\tspan\tdymax\tstepmax\tstartclear\tcrossed\tslope_ticks\tcut_changes\tstop_delta\tinvalid\tturned\n";
 edges<<"room\tphase\tshapes\tsamples\teligible\tcontact\tblocked\tdeflected\tdynamic\tbodyhits\tdynblocked\tunsafe\tdxmax\tdymax\n";
 ofstream risk(outputDir/"grade.tsv");
 risk<<"room\tphase\tindex\tside\tu\tx\tz\ty\tground_again\tdest_x\tdest_z\thit_x\thit_z\thit_y\tflags\thitflags\n";
 ofstream grounded(outputDir/"grounded.tsv");
 grounded<<"room\tphase\tsource_inconsistent\tnot_converged\tblocked_origin\tvalid\tnear_wall\tdynamic\tdyn_reject\tmaxstep\tmaxrise\tunsafe\n";
 for(int stateKey:{0,1}){
  locomotion::flags(stateKey,stateKey,stateKey);
  for(auto&[id,r]:assets.rooms){
   int drifted=0,unstable=0,blockedStart=0,used=0,corrected=0,moving=0,pushed=0,hard=0;float maxstep=0,maxrise=0;
   int shapes=0,n=0,eligible=0,contact=0,stuck=0,deflect=0,dynamic=0,bodyhits=0,dynblocked=0,unsafe=0;
   float dx=0,dy=0;
   for(size_t idx=0;idx<r.shapes.size();++idx){
    auto b=r.shapes[idx]; if(!(b.id&0x8000))continue;
    ++shapes;
    int type=b.id&15;
    auto world=[&](Pt p){return id==Hall?p:locomotion::globalPoint(b,p);};
    for(int side=0;side<4;side++)for(float u:{0.06f,.25f,.5f,.75f,.94f}){
     Pt p{b.x+(b.r-b.x)*u,b.z+(b.b-b.z)*u},v{};
     if(side==0){p.x=b.x-480;v.x=1;}
     if(side==1){p.x=b.r+480;v.x=-1;}
     if(side==2){p.z=b.z-480;v.z=1;}
     if(side==3){p.z=b.b+480;v.z=-1;}
     Pt src=world(p), dst=world({p.x+155*v.x,p.z+155*v.z});
     if(abs(src.x)>=32768||abs(src.z)>=32768)continue;
     n++;float y=locomotion::ground(0,id,src,b.lo>=0&&b.lo<16?-1800*b.lo:r.base);
     // Independent second measurement. Keep the unmodified raw placement result below.
     float z0=y, z1=locomotion::ground(0,id,src,z0);
     if(abs(z1-z0)>.5f)drifted++;
     for(int q=0;q<8&&abs(z1-z0)>.5f;q++){z0=z1;z1=locomotion::ground(0,id,src,z0);}
     if(abs(z0-z1)>.5f)unstable++;
     else{
      auto start=locomotion::resolve(0,id,src,src,z1);
      if(dist(start.p,src)>2||(start.flags&0x100))blockedStart++;
      else{
       used++;
       auto end=locomotion::resolve(0,id,src,dst,z1);
       float h1=locomotion::ground(0,id,end.p,z1), deltaY=abs(h1-z1);
       maxrise=max(maxrise,deltaY);maxstep=max(maxstep,dist(end.p,src));
       if(dist(dst,end.p)>1)corrected++;
       if(!isfinite(h1)||deltaY>650||dist(end.p,src)>940||abs(end.p.x)>=32768||abs(end.p.z)>=32768)hard++;
       if(id!=Hall&&dist(dst,end.p)<=2){
        Pt target=world({p.x+875*v.x,p.z+875*v.z});
        if(abs(target.x)<32760&&abs(target.z)<32760){
         ++moving;auto withBody=locomotion::resolve(0,id,src,dst,z1,{int(target.x),int(target.z),390});
         if(dist(withBody.p,target)>=837)++pushed;
        }
       }
      }
     }
     auto rest=locomotion::resolve(0,id,src,src,y);
     if(dist(src,rest.p)>2||(rest.flags&0x100))continue;
     eligible++;auto hit=locomotion::resolve(0,id,src,dst,y);
     float h=locomotion::ground(0,id,hit.p,y);float ds=dist(hit.p,src);
     dx=max(dx,ds);dy=max(dy,abs(y-h));
     if(dist(dst,hit.p)>1)contact++;
     if(ds<=1)stuck++;else if(dist(dst,hit.p)>1)deflect++;
     if(!isfinite(ds)||!isfinite(h)||ds>940||abs(y-h)>650||abs(hit.p.x)>=32768||abs(hit.p.z)>=32768){
      unsafe++;
      risk<<rid(id)<<'\t'<<stateKey<<'\t'<<idx<<'\t'<<side<<'\t'<<u<<'\t'<<src.x<<'\t'<<src.z<<'\t'<<y<<'\t'<<locomotion::ground(0,id,src,y)<<'\t'<<dst.x<<'\t'<<dst.z<<'\t'<<hit.p.x<<'\t'<<hit.p.z<<'\t'<<h<<'\t'<<rest.flags<<'\t'<<hit.flags<<'\n';
     }
     if(id!=Hall&&ds>145&&dist(dst,hit.p)<=2){
      auto q=world({p.x+875*v.x,p.z+875*v.z});
      if(abs(q.x)>=32760||abs(q.z)>=32760)continue;
      dynamic++;
      auto dh=locomotion::resolve(0,id,src,dst,y,{int(q.x),int(q.z),390});
      if(dh.flags&0x10)bodyhits++;
      if(dist(dh.p,q)>=837)dynblocked++;
      if(!isfinite(dh.p.x)||!isfinite(dh.p.z)||dist(src,dh.p)>940)unsafe++;
     }
    }
    if(stateKey)continue;
    if(id==Hall){
     if(type!=12&&type!=11)continue;
     if(type==12){if(b.type&32){b.z-=450;b.b+=450;}else{b.x-=450;b.r+=450;}}
     b.id=0x8000|(type==12?10:9)|(b.type&48);b.top=-1800*(1+int((b.type>>6)&31));b.type=0;
    }else if(type!=10&&type!=9)continue;
    int axis=(b.id>>4)&3;
    int span=axis>=2?b.b-b.z:b.r-b.x;
    int width=axis>=2?b.r-b.x:b.b-b.z;
    if(span<1||width<1)continue;
    for(float lane:{.08f,.25f,.5f,.75f,.92f})for(int d:{0,1})for(int mode:{0,1,2}){
     bool inv=bool(axis%2)^bool(d);
     auto linear=[&](float a){
      if(inv)a=span-a;
      return world(axis>=2?Pt{b.x+width*lane,b.z+a}:Pt{b.x+a,b.z+width*lane});
     };
     Pt src=linear(-340),dest=linear(span+340);
     float len=dist(src,dest);
     float angle=direction(src,dest);
     Game g;state(g,0,1);auto&h=g.h();h.room=id;h.cut=0;h.p=src;h.yaw=angle;h.y=locomotion::ground(0,id,src,d?b.top+1800:-1800*b.lo);
     float y0=h.y;bool clear=dist(src,locomotion::resolve(0,id,src,src,h.y).p)<3;
     Controls c;int slopeTicks=0,cut=0,invalid=0,stop=-1;float drift=0;bool turn=false;
     float maxRise=0,maxMove=0;
     auto progress=[&](){return ((h.p.x-src.x)*(dest.x-src.x)+(h.p.z-src.z)*(dest.z-src.z))/len;};
     auto tick=[&](U key){
      Pt was=h.p;float wy=h.y;int old=h.cut;
      g.tick(c.next(key));
      auto step=dist(was,h.p),dh=abs(h.y-wy);maxMove=max(maxMove,step);maxRise=max(maxRise,dh);
      if(!isfinite(step)||!isfinite(h.y)||step>940||dh>650||h.cut<0||h.cut>=int(r.pics.size())||h.room!=id)invalid++;
      if(old!=h.cut)++cut;
      if(locomotion::flight(id,h.p))++slopeTicks;
     };
     tick(0);int still=0;
     for(int t=0;t<220&&!invalid;t++){
      if(progress()>len-210)break;
      if(mode==2&&progress()>.45f*len&&stop<0){
       stop=t;for(int u=0;u<14;++u)tick(0);auto idle=h.p;
       for(int u=0;u<8;++u)tick(0);drift=dist(idle,h.p);
       auto a=h.yaw;
       for(int u=0;u<4;++u)tick(Right);
       turn=abs(wrap(h.yaw-a))>.01f;
       for(int u=0;u<4;++u)tick(Left);
       tick(0);
      }
      Pt prev=h.p;tick(Up|(mode==1?Run:0));
      still=dist(prev,h.p)<1?still+1:0;
      if(still>25)break;
     }
     float lateral=abs((h.p.x-src.x)*(dest.z-src.z)-(h.p.z-src.z)*(dest.x-src.x))/len;
     bool crossed=progress()>len-210&&lateral<width*.55f&&abs(h.y-y0)>850&&!invalid;
     slopes<<rid(id)<<'\t'<<idx<<'\t'<<lane<<'\t'<<d<<'\t'<<mode<<'\t'<<src.x<<'\t'<<src.z<<'\t'<<y0<<'\t'<<h.p.x<<'\t'<<h.p.z<<'\t'<<h.y<<'\t'<<progress()<<'\t'<<len<<'\t'<<maxRise<<'\t'<<maxMove<<'\t'<<clear<<'\t'<<crossed<<'\t'<<slopeTicks<<'\t'<<cut<<'\t'<<(stop<0?-1:drift)<<'\t'<<invalid<<'\t'<<turn<<'\n';
    }
    locomotion::flags(false,false,false);
   }
   grounded<<rid(id)<<'\t'<<stateKey<<'\t'<<drifted<<'\t'<<unstable<<'\t'<<blockedStart<<'\t'<<used<<'\t'<<corrected<<'\t'<<moving<<'\t'<<pushed<<'\t'<<maxstep<<'\t'<<maxrise<<'\t'<<hard<<'\n';
   edges<<rid(id)<<'\t'<<stateKey<<'\t'<<shapes<<'\t'<<n<<'\t'<<eligible<<'\t'<<contact<<'\t'<<stuck<<'\t'<<deflect<<'\t'<<dynamic<<'\t'<<bodyhits<<'\t'<<dynblocked<<'\t'<<unsafe<<'\t'<<dx<<'\t'<<dy<<'\n';
  }
 }
}

// Diagnostic controls independent of the old route. Each case starts with its
// own World. See v5/research/wire-pairs.tsv and wire-changes.tsv (SLUS-00923).
static void gating(){
 ofstream gate(outputDir/"qa3-14.tsv"),shots(outputDir/"qa-gun.tsv");
 gate<<"order\tcase\titem\tpath\tzone\tlit\tsix\tlogical_return\tvisible_return\tcontrol\tdoor_ready\titem_left\tinspected\tat_gate\tdid_enter\toutcome\n";
 shots<<"order\tshot\tframe\tyaw\tleft\thp0\thp1\tclip\tpose\tstate0\tstate1\toutcome\n";
 View view;
 for(int o:{0,1}){
  for(int point=0;point<2;point++)for(int item:{67,66})for(int path:{0,1}){
   Game g;g.init(o,false,4171);
   g.w.flags[3][37]=1;g.w.flags[3][27]=1;g.w.flags[3][0]=1;
   g.place(0x108,point?Pt{-9622,-22361}:Pt{-9691,-22513},point?2611:2419,3,0);
   g.h().hp=80;g.w.enemyCount=0;g.blocked=false;g.resetActors();
   g.w.bag[0]={3,11};g.w.bag[1]={130,249};g.w.bag[4]={4,7};g.w.bag[5]={129,2};g.w.bag[6]={item,1};
   g.animateLive();
   Controls c;auto step=[&](U keys){g.tick(c.next(keys));};
   bool zone=hitAt(g.w,540)||hitAt(g.w,560);
   if(path){
    step(Menu);for(int j=0;j<3;j++){step(0);step(Down);}
    step(0);if(g.cursor!=6||g.page!=Screen::Inventory)throw runtime_error("R108 inventory control");step(OK);
   }else step(Use);
   int f=-1,cut=-1,logical=-1,visual=-1,control=-1,door=-1;
   bool inspected=false;
   for(int t=0;t<=170;t++){
    if(g.w.flags[9][3]&&f<0)f=t;
    if(g.h().cut==6&&cut<0)cut=t;
    if(cut>=0&&g.h().cut==3&&logical<0)logical=t;
    if(g.page==Screen::Inspection)inspected=true;
    if(cut>=0&&!g.scene()&&g.page==Screen::Play&&control<0)control=t;
    if(g.w.flags[9][3]&&g.page==Screen::Play&&g.h().room==0x108){
     if(t>=95&&t<=115){
      view.render(g);
      if(view.previous==&g.room().pics.at(3)&&visual<0)visual=t;
     }
     if(door<0){
      Game test=g; Controls probe=c;test.tick(probe.next(Use));
      if(test.pending&&test.pending->pc==262)door=t+1; // probe.tick consumed the next input
     }
    }
    if(t==170)break;
    step(g.page==Screen::Inspection&&(t==20||t==33||t==46)?OK:0);
   }
   bool shouldLight=point&&path&&item==67;
   bool examine=point&&(!path||item==66);
   auto remaining=g.w.amount(item);
   bool atGate=g.h().room==0x108&&!g.pending;
   bool enter=false;
   if(shouldLight&&atGate){
    step(Use);for(int t=0;t<190&&g.h().room==0x108;t++)step(0);
    enter=g.h().room==0x109;
   }
   // PS1 menu origin = V2 = 67. Changes after 15,194,221,218 and 277
   // VBlanks. Quantize to the first complete 30 Hz update.
   bool ok=(zone==bool(point))&&remaining==1&&atGate;
   if(shouldLight)ok=ok&&f==(15+1)/2&&cut==f&&logical==194/2&&visual==(221+1)/2&&control==218/2&&door==(277+1)/2&&enter;
   else ok=ok&&f==-1&&inspected==examine&&((cut>=0)==examine);
   gate<<o<<'\t'<<(point?"overlap":"anchor")<<'\t'<<item<<'\t'<<(path?"menu":"action")<<'\t'<<zone<<'\t'<<f<<'\t'<<cut<<'\t'<<logical<<'\t'<<visual<<'\t'<<control<<'\t'<<door<<'\t'<<remaining<<'\t'<<inspected<<'\t'<<atGate<<'\t'<<enter<<'\t'<<(ok?"MATCH":"REVIEW")<<'\n';
  }
  Game h;h.init(o,false,4171);Controls c;
  const int want[6][2]={{46,85},{32,85},{18,85},{4,85},{4,72},{4,59}};
  auto enemy=[&](int slot)->const Enemy&{
   for(int i=0;i<h.w.enemyCount;i++)if(h.w.enemies[i].room==0x10d&&h.w.enemies[i].slot==slot)return h.w.enemies[i];
   throw runtime_error("missing R10D actor");
  };
  if(enemy(0).hp!=60||enemy(1).hp!=85)throw runtime_error("R10D initial HP");
  h.tick(c.next(0));
  for(int i=0;i<19;++i)h.tick(c.next(Aim));
  for(int i=0;i<6;i++){
   h.tick(c.next(Aim|Use));
   // Record both the trigger tick and the settled result. A hit can trail input.
   auto sample=[&](bool settled){
    bool match=enemy(0).hp==want[i][0]&&enemy(1).hp==want[i][1]&&h.w.bag[0].n==14-i;
    shots<<o<<'\t'<<i+1<<'\t'<<h.frame<<'\t'<<locomotion::angle(h.h().yaw)<<'\t'<<h.w.bag[0].n<<'\t'<<enemy(0).hp<<'\t'<<enemy(1).hp<<'\t'<<h.playerPose.id.move<<'\t'<<h.playerPose.frame<<'\t'<<enemy(0).state<<'\t'<<enemy(1).state<<'\t'<<(settled?(match?"MATCH":"REVIEW"):"TRIGGER")<<'\n';
   };
   sample(false);for(int t=1;t<24;t++)h.tick(c.next(Aim));sample(true);
  }
 }
}


static void visibility(){
 ofstream out(outputDir/"qa-visibility.tsv");
 out<<"case\tsource_tick\tvariant\tstep\tcut\tx\tz\tyaw\tpixels\toutcome\n";
 View v;
 // At these two PS1 frames the body is visible although its root is outside
 // the viewport. Test visibility by counterfactual removal in a private copy.
 Game g;g.init(0,false,4171);g.start(Story::Alley,0,5556,6696);g.animateScene();
 for(int tick=5556;tick<=6572;tick+=2){
  if(g.sceneTick!=tick)throw runtime_error("R10D scene time");
  if(tick==6512||tick==6570){
   int slot=tick==6512?0:2;
   v.render(g);
   auto frame=v.screen.pixels;Game omitted=g;omitted.scripted.erase(slot);
   v.render(omitted);int pixels=0;
   for(size_t p=0;p<frame.size();++p)if(frame[p]!=v.screen.pixels[p])++pixels;
   auto shot=dataSet.at(g.sequence,tick);
   out<<"R10D-"<<slot<<'\t'<<tick<<"\t0\t"<<g.frame<<'\t'<<shot.cut<<"\t-\t-\t-\t"<<pixels<<'\t'<<(pixels>0&&shot.cut==9?"MATCH":"REVIEW")<<'\n';
  }
  g.tick({});
 }
 for(int branch:{0,1}){
  Game a;a.init(0,false,4171);a.place(0x104,{1739,-11565},3536,3,-3600);a.blocked=false;a.animateLive();
  Controls keys;a.tick(keys.next(Use));
  if(a.story!=Story::BradGate)throw runtime_error("R104 trigger");
  int time=0;
  while(a.scene()&&time<180){a.tick(keys.next(branch?(Down|Left):0));++time;}
  auto&p=a.h();
  bool pos=roundf(p.p.x)==5411&&roundf(p.p.z)==-16704&&p.y==-3600&&locomotion::angle(p.yaw)==2767;
  out<<"R104-release\t23576\t"<<branch<<'\t'<<time<<'\t'<<p.cut<<'\t'<<p.p.x<<'\t'<<p.p.z<<'\t'<<locomotion::angle(p.yaw)<<"\t-\t"<<(pos&&p.cut==3&&!a.scene()?"MATCH":"REVIEW")<<'\n';
 }
}

int wmain(int argc,wchar_t**argv){
 try{
  if(argc!=3)return 5;
  install=fs::absolute(argv[1]);outputDir=fs::absolute(argv[2]);
  if(!fs::create_directories(outputDir))return 6;
  saveDir=outputDir/"unused";dataDir=install/"data";
  CoInitializeEx(nullptr,COINIT_MULTITHREADED);
  GdiContext graphics;
  hd.init(outputDir/"views.log");assets.load();dataSet.load();
  actions();
  gating();
  visibility();
  motion();
  cout<<"rooms "<<assets.rooms.size()<<" triggers "<<dataSet.triggers.size()<<" doors "<<dataSet.doors.size()<<endl;
  return 0;
 }catch(const exception&e){cerr<<e.what()<<endl;return 3;}
}
