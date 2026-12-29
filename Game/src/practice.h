// Included by Game. A single room snapshot includes in-flight EDD blending,
// ammunition, script flags, actors and RNG. Keep only the presentation clock
// monotonic when the branch is discarded, including on death.
void leavePractice(){
 if(beforePractice){
  int now=frame;
  auto checkpoint=move(beforePractice);
  *this=move(*checkpoint);frame=now;syncFlags();
 }
 practice={};dogLab={};dogHero=0;dogBuddy={};
 speech=-1;driver.stepping=false;doorCue=nullptr;closing=false;auxSound=Silent;
 sound=CancelFX;note("test-restore");
}
bool practiceInput(Input in){
 auto keys=in.pressed;auto&list=practice;
 bool finish=beforePractice&&((keys&EndPractice)||
             (page==Screen::GameOver&&(keys&(OK|Use|Cancel|Practice))));
 if(!finish&&!list.browser&&!(keys&Practice))return false;
 if(!finish&&!list.browser&&(page!=Screen::Play||scene()||fade||movie||ropeKind||waiting||(carAge>=0&&carAge<=carReturnLast)||barTick||reach||rise||climb))return false;
 ++frame;speech=-1;event.clear();sound=auxSound=Silent;doorCue=nullptr;closing=false;skipVoice=false;
 if(finish){leavePractice();return true;}
 if(!list.browser){
  list.browser=true;list.clock=list.repeat=0;list.message.clear();sound=Find;note("test-open");
 }else if(keys&(Practice|Cancel|Menu)){
  list.browser=false;carriedActions|=in.held&~U(Up|Down|Left|Right|Run);sound=CancelFX;note("test-resume");return true;
 }else if(keys&EndPractice){
  leavePractice();return true;
 }
 try{
  lab::catalogue.open();
  int oldTab=list.tab,oldRow=list.row();
  if(in.held&(Up|Down|Prev|Next)){
   if(++list.repeat>=15&&list.repeat%4==0)keys|=in.held&(Up|Down|Prev|Next);
  }else list.repeat=0;
  if(keys&(Left|Right))list.tab=(list.tab+((keys&Left)?2:1))%3;
  int delta=bool(keys&Down)-bool(keys&Up)+8*(bool(keys&Next)-bool(keys&Prev));
  list.row()=clamp(list.row()+delta,0,max(0,list.count()-1));
  if(keys&CerberusKey)for(int n=1;n<=list.count();++n){
   int row=(list.row()+n)%list.count();
   if(lab::catalogue.get(list.at(row)).ai==0x20){list.row()=row;break;}
  }
  if(oldTab!=list.tab||oldRow!=list.row()){
   list.message.clear();list.clock=list.motion=0;sound=Click;note("test-select");
  }
  int token=list.choice();
  if(list.tab==2&&(keys&RemoveActor)&&token>=0){
   int id=list.instance(list.row());
   if(grabber==id||list.attached==id){
    list.message=L"Освободитесь из захвата, чтобы убрать нападающего.";return true;
   }
   if(aimTarget==id)aimTarget=-1;
   list.actors.erase(id);cast.erase(id);dogs.erase(id);
   list.row()=min(list.row(),max(0,list.count()-1));token=list.choice();
   list.clock=list.motion=0;list.message=L"Противник убран.";
   note("test-remove-"+to_string(id));sound=CancelFX;
  }
  if(token<0){list.preview=-1;return true;}
  if(token<3000000&&dogStarts[dogStart].mode==Canine::Entry)dogStart=0;
  const auto&bank=lab::catalogue.load(token);
  if(lab::catalogue.get(token).ai==0x20)dogLabChange(keys,in.held,token);
  if((keys&CerberusStart)&&lab::catalogue.get(token).ai==0x20){
   dogStart=(dogStart+1)%(size(dogStarts)-(token<3000000));
   list.message.clear();list.clock=0;sound=Click;note("test-dog-"+to_string(dogStart));
   for(int i=0;i<int(bank.movements.size());++i)
    if(bank.movements[i].move==dogStarts[dogStart].motion)list.motion=i;
  }
  if(keys&(Reload|Flip)){
   int n=int(bank.movements.size());
   list.motion=(list.motion+((keys&Reload)?1:n-1))%n;
   list.clock=0;sound=Click;note("test-motion");
  }
  list.preview=token;++list.clock;
  if(keys&(OK|Use))addPractice(token);
 }catch(const exception&ex){
  list.preview=-1;list.message=L"Модель недоступна. "+Details::decode(ex.what());
  sound=CancelFX;note("test-unavailable");
 }
 return true;
}
bool practiceZone(Pt p){
 auto&zones=room().extents;
 auto zone=find_if(zones.begin(),zones.end(),[&](const Zone&z){return z.src==h().cut;});
 return h().room==Hall||zone==zones.end()||zone->hit({p.x,0,p.z});
}
bool practiceFree(Pt p,float y,int r,int skip=-1,Pt*old=nullptr){
 auto hit=[&](const Enemy&e,int other){
  if(e.room!=h().room||!e.alive()||abs(e.y-y)>1250)return false;
  float d=dist(e.p,p);
  return d<r+other&&(!old||d<dist(e.p,*old));
 };
 for(auto&[index,a]:practice.actors){
  if(skip==index||!a.body.alive()||a.hidden||a.riding||a.parent>=0)continue;
  if(hit(a.body,a.spec().radius))return false;
  auto&extra=skip<0?a.space.clearance:a.space.discs;
  if(extra.empty()||dist(p,a.body.p)>a.space.reach+r)continue;
  auto axes=locomotion::bodyYaw(0,a.body.yaw);
  for(auto&disc:extra){
   auto ref=a.body;ref.p=disc.placed(ref.p,axes);
   if(hit(ref,disc.radius))return false;
  }
 }
 for(int i=0;i<w.enemyCount;i++){
  auto&e=w.enemies[i];
  if(e.state!=9&&i!=skip&&hit(e,e.type==52?500:390))return false;
 }
 return true;
}
// Do not accept an isolated cell just because a ray from the weapon can
// reach it. Sample the floor corridor with the same SCA masks used by the
// approaching body. It must leave its starting circle and reach the hero.
bool practiceRoute(Pt p,float ground,int radius){
 auto&j=h();
 float angle=direction(p,j.p),length=dist(p,j.p);
 float range=length-radius-450;
 if(range<180)return false;
 float increment=float(clamp(radius/2,80,240));
 Pt prev=p;
 for(float at=0;;at=min(at+increment,range)){
  auto candidate=pointAt(p,angle,at);
  auto y=locomotion::ground(0,j.room,candidate,ground);
  if(abs(ground-y)>480)return false;
  auto hit=j.room==Hall?locomotion::collision2(prev,candidate,j.room,radius):
                        locomotion::collision3(prev,candidate,j.room,ground,{},radius,0x4000);
  if((hit.flags&0x100)||dist(candidate,hit.p)>3)return false;
  if(auto drum=intactBarrel(w);drum&&dist(candidate,drum->center)<radius+660)return false;
  if(at<min(480,radius+120)&&!practiceFree(candidate,y,radius))return false;
  if(at>=range)break;
  prev=candidate;ground=y;
 }
 // Reject disconnected islands even when enemies can cross a hero-only border.
 // Walk the last section backwards at Jill's own radius.
 prev=j.p;ground=j.y;
 float toward=direction(j.p,p);
 for(float step=160;step<length;step+=160){
  auto q=pointAt(j.p,toward,step);
  auto result=locomotion::resolve(0,j.room,prev,q,ground,{},min(radius,450));
  if((result.flags&0x100)||dist(q,result.p)>4)return false;
  ground=locomotion::ground(0,j.room,q,ground);prev=q;
 }
 return true;
}
bool practiceEnvelope(const lab::BodySpace&shape,Pt p,float altitude,float yaw,int skip=-1,Pt*old=nullptr){
 auto axes=locomotion::bodyYaw(0,yaw);bool first=skip<0;
 auto probe=[&](const lab::BodyDisc&c,bool solid){
  Pt v=c.placed(p,axes),prev=old?c.placed(*old,axes):v;
  if(solid&&(abs(v.x)>=32768||abs(v.z)>=32768))return false;
  float separation=dist(v,h().p);
  if(separation<450+c.radius&&(!old||separation<dist(prev,h().p)))return false;
  if(!practiceFree(v,altitude,c.radius,skip,old?&prev:nullptr))return false;
  if(!solid)return true;
  auto r=locomotion::resolve(0,h().room,prev,v,altitude,{},c.radius);
  if((r.flags&0x100)||dist(v,r.p)>4)return false;
  if(auto drum=intactBarrel(w);drum&&dist(v,drum->center)<c.radius+660)return false;
  return true;
 };
 for(auto&disc:shape.rotors){
  auto center=disc.placed(p,axes);
  for(auto&[id,other]:practice.actors)if(skip!=id&&other.body.alive()&&!other.space.rotors.empty()){
   auto tilt=locomotion::bodyYaw(0,other.body.yaw);
   for(auto&rotor:other.space.rotors)
    if(dist(center,rotor.placed(other.body.p,tilt))<disc.radius+rotor.radius)return false;
  }
 }
 for(auto&disc:shape.discs)if(!probe(disc,true))return false;
 if(first)for(auto&disc:shape.clearance)if(!probe(disc,true))return false;
 return true;
}
optional<Pt> practicePlace(const lab::Spec&s,const lab::BodySpace&shape){
 int radius=s.radius;
 // Start in Jill's line of sight. A ring search expands to other visible
 // floor points, not through doors or an intervening solid volume.
 auto&j=h();auto&pic=room().pics.at(j.cut);
 float step=float(clamp(radius,260,850));
 auto test=[&](Pt p)->bool{
  if(abs(p.x)>31000||abs(p.z)>31000)return false;
  float y=locomotion::ground(0,j.room,p,j.y);
  if(abs(y-j.y)>1200||!practiceFree(p,y,radius))return false;
  auto check=locomotion::resolve(0,j.room,p,p,y,{},radius);
  if((check.flags&0x100)||dist(check.p,p)>2)return false;
  if(auto drum=intactBarrel(w);drum&&dist(p,drum->center)<radius+660)return false;
  return true;
 };
 bool distant=s.ai==0x20&&dogStarts[dogStart].farStart;
 for(int pass=distant?-1:0;pass<2;pass++){
  for(float range=max(float(radius+800),pass<0?5400.f:pass?1200.f:3200.f);range<=(pass>0?28500.f:12000.f);range+=step*1.6f){
   int n=max(8,int(tau*range/(1.55f*step)));
   for(int i=0;i<n;++i){
    float angle=j.yaw+((i&1)?1:-1)*float((i+1)/2)*tau/n;
    auto p=pointAt(j.p,angle,range);
    if(pass<=0){
     auto v=pic.project({p.x,j.y-1250,p.z});
     if(v.z<1200||v.x<50||v.x>W-50||v.y<32||v.y>H-25||!practiceZone(p))continue;
    }
    if(!test(p))continue;
    float y=locomotion::ground(0,j.room,p,j.y);
    float angleToPlayer=direction(p,j.p);
    if(!practiceEnvelope(shape,p,y,angleToPlayer))continue;
    Pt first=pointAt(p,angleToPlayer,float(clamp(radius/3,32,140)));
    if(!practiceEnvelope(shape,first,y,angleToPlayer))continue;
    if(clearShot(j.room,j.p,j.y-950,p,y-950)&&practiceRoute(p,y,radius))return p;
   }
  }
 }
 return {};
}
int practiceHP(const lab::Spec&s){
 if(!s.zombie()){
  if(s.life<1)return 1;
  if(s.maxLife<=s.life)return s.life;
  auto roll=w.random();int i=roll&15;
  if(s.ai==32){
   constexpr int dog2[]={129,95,95,95,129,80,95,95,80,95,69,80,69,95,69,80};
   constexpr int dog3[]={129,93,81,69,129,81,69,93,81,69,69,81,69,93,69,81};
   return s.game==2?dog2[i]+(w.random()&3):dog3[(roll>>(w.random()&3))&15];
  }
  if(s.game==3){
   constexpr int hunter[]={109,82,130,82,130,109,104,82,82,109,82,104,104,130,104,109};
   constexpr int drain[]={101,94,84,84,101,140,94,101,140,125,84,94,125,94,94,101};
   constexpr int spider[]={83,109,98,98,109,98,98,116,109,98,83,116,98,83,98,83};
   if(s.ai==34)return hunter[i];
   if(s.ai==35)return drain[i];
   if(s.ai==37)return spider[i]+(w.random()&3);
  }else if(s.ai==42){
   constexpr int tyrant[]={250,450,300,300,220,300,400,300,400,350};
   return tyrant[w.random()%10];
  }
  return s.life+int(w.random()%U(1+s.maxLife-s.life));
 }
 // EM10.C, em16.c. Spawn health comes from the respective overlay.
 constexpr int re2[]={80,94,128,75,60,95,58,75,50,83,79,66,80,65,82,65};
 constexpr int em10[]={80,94,138,85,60,105,58,85,50,93,89,66,90,45,92,65};
 constexpr int re3[]={80,94,138,85,60,105,58,85,50,93,89,46,90,65,92,65};
 auto roll=w.random();int index=(roll>>(w.random()&3))&15;
 int count=0;for(auto&[i,a]:practice.actors)count+=a.body.alive();
 for(int i=0;i<w.enemyCount;++i)count+=w.enemies[i].room==h().room&&w.enemies[i].alive();
 if(s.em==0x4a)return s.life+int(w.random()%U(1+s.maxLife-s.life));
 return s.game==2?re2[index]+(count<4?15:0):(s.ai==16?em10:re3)[index];
}
void addPractice(int token){
 auto&s=lab::catalogue.get(token);auto&bank=lab::catalogue.load(token);
 // Inspect the exact first key. A failed search must not consume the
 // campaign RNG or change the snapshot taken before the first addition.
 U previousSeed=w.rng;
 int life=practiceHP(s),wait=16+(w.random()&15);
 int course=s.zombie()?int(w.random()%3):0;
 U nextSeed=w.rng;w.rng=previousSeed;
 int start=s.walk<0?s.idle:s.walk;
 if(s.ai==0x20)start=1000+dogStarts[dogStart].motion;
 if(s.zombie())start=1000+(s.game==2?(course&1)*2:course);
 auto shape=lab::envelope(s,start);
 auto p=practicePlace(s,shape);
 if(!p){
  practice.message=L"Мало места. Отойдите или уберите противника.";sound=CancelFX;note("test-no-space");return;
 }
 if(!beforePractice){
  beforePractice=make_shared<Game>(*this);
  beforePractice->practice={};
 }
 w.rng=nextSeed;
 int id=practice.next++;auto&a=practice.actors[id];auto&e=a.body;
 a.space=move(shape);e.room=h().room;e.p=*p;e.y=locomotion::ground(0,e.room,e.p,h().y);e.yaw=direction(e.p,h().p);
 e.type=token;e.slot=id;e.key=-1;e.pc=s.em;
 e.hp=e.startHP=life;e.state=1;
 a.wait=wait;a.course=course;
 auto&viz=cast[id];viz.token=token;
 a.move=start;a.phaseClock=0;
 if(s.flies())a.altitude=s.em==0x21?1900.f:s.ai==0x3e?4200.f:1200.f;
 viz.set(assets.models.at(token),s.motion(start),0,0,e.p,e.yaw,e.room);
 if(s.ai==0x20){
  dogLabAttach(id);
  dogInit(id,dogStarts[dogStart].mode);
 }
 practice.message=L"Добавлен №"+to_wstring(id-enemyMax+1)+L".   F2   вернуться в комнату";
 note("test-add-"+to_string(token)+"-"+to_string(id));sound=Find;
}
