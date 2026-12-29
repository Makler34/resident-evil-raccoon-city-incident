// Included by Game. Travel and enemy tests are separate, nested branches.
// The shared world and the first checkpoint are never written to a slot.
struct TravelRoom{
 Person last{};
 map<int,Performer> actors;
 map<int,Dog> dogs;
 bool alert=false,wake=false;
 vector<pair<int,int>> invulnerable;
 CarScript traffic{};
 int elapsed=0,carClock=-1,rattle=-1,gate=-1,wire=-1,blast=-1;
 U blastHit=0;
};
struct TravelState{
 vector<int> rooms;
 map<int,TravelRoom> seen;
 bool browser=false;
 int row=0,repeat=0;
 wstring message;
} travel;
shared_ptr<Game> beforeTravel;
static bool travelRoom(int room){
 return (room==Hall||(room>=0x100&&room<=0x110))&&assets.rooms.contains(room);
}
vector<Person> travelEntrances(int id)const{
 vector<Person> points;
 if(!travelRoom(id))return points;
 if(id==w.jill.room)points.push_back(w.jill);
 else if(auto saved=travel.seen.find(id);saved!=travel.seen.end())points.push_back(saved->second.last);
 // R10D is the starting room, not the zeroed landing of its exit AOT.
 if(id==0x10d)points.push_back({{13209,-14515},locomotion::rad(2048),id,0});
 for(auto&d:dataSet.doors){
  if(d.dst!=id||d.src==id||!travelRoom(d.src)||(d.src==0x10d&&d.pc==130))continue;
  if(d.cut<0||d.cut>=int(assets.rooms.at(id).pics.size()))continue;
  points.push_back({{d.land.x,d.land.z},locomotion::rad(d.yaw),id,d.cut,0,d.land.y});
 }
 return points;
}
int travelPreview(int id)const{
 auto p=travelEntrances(id);
 return p.empty()?0:p.front().cut;
}
void storeTravelRoom(){
 auto&state=travel.seen[h().room];
 state.dogs=dogs;state.alert=dogAlert;state.wake=dogWake;
 state.last=h();state.actors=cast;state.invulnerable.clear();
 for(int i=0;i<w.enemyCount;i++)if(w.enemies[i].room==h().room&&damageCount[i])
  state.invulnerable.emplace_back(i,damageCount[i]);
 state.traffic=car;state.elapsed=propAge;state.carClock=carAge;
 state.rattle=rattleAge;state.gate=barricadeAge;state.wire=wireAge;
 state.blast=blastAge;state.blastHit=blastHit;
}
void recallTravelRoom(int room){
 auto it=travel.seen.find(room);if(it==travel.seen.end())return;
 auto&state=it->second;
 cast=state.actors;
 dogs=state.dogs;dogAlert=state.alert;dogWake=state.wake;
 for(auto&[index,d]:dogs)d.lastShot=shotCount;
 for(auto [i,cnt]:state.invulnerable)damageCount[i]=cnt;
 car=state.traffic;propAge=state.elapsed;carAge=state.carClock;
 rattleAge=state.rattle;barricadeAge=state.gate;wireAge=state.wire;
 blastAge=state.blast;blastHit=state.blastHit;
}
bool clearLanding(const Person&door,Pt p,float&floor){
 // Probe the same vertical band and radius as live Jill; don't pull her
 // through walls or relocate an existing enemy to get an empty circle.
 int id=door.room;
 floor=locomotion::ground(0,id,p,door.y);
 if(abs(floor-door.y)>540)return false;
 auto v=assets.rooms.at(id).pics.at(door.cut).project({p.x,floor-1150,p.z});
 if(v.z<300||v.x<0||v.x>W||v.y<0||v.y>H)return false;
 auto fixed=locomotion::resolve(0,id,p,p,floor);
 if((fixed.flags&0x100)||dist(fixed.p,p)>4)return false;
 if(auto b=intactBarrel(w);b&&dist(b->center,p)<1110)return false;
 for(int i=0;i<w.enemyCount;i++){
  auto&e=w.enemies[i];
  if(e.room!=id||e.state==9||abs(e.y-floor)>1250||!e.alive())continue;
  if(dist(e.p,p)<(e.type==52?1050:910))return false;
 }
 for(int n=0;n<8;n++){
  Pt step=pointAt(p,door.yaw+n*tau/8,180);
  auto hit=locomotion::resolve(0,id,p,step,floor);
  if(!(hit.flags&0x100)&&dist(hit.p,step)<4)return true;
 }
 return false;
}
bool arriveTravel(int id){
 auto points=travelEntrances(id);if(points.empty())return false;
 if(id==h().room)return true;
 auto checkpoint=make_shared<Game>(*this);
 checkpoint->travel.browser=false;checkpoint->travel.message.clear();
 for(auto&door:points){
  // Door landing metadata is sufficient. Opening a real door would
  // consume keys and could start a transition cutscene in another room.
  auto copy=make_unique<Game>(*checkpoint);
  if(!copy->beforeTravel)copy->beforeTravel=checkpoint;
  copy->place(id,door.p,locomotion::angle(door.yaw),door.cut,door.y);
  for(int radius=0;radius<=1800;radius+=225){
   for(int n=0;n<(radius?16:1);n++){
    float angle=door.yaw+((n&1)?1:-1)*float((n+1)/2)*tau/16;
    Pt p=pointAt(door.p,angle,float(radius));
    if(!radius){
     auto hit=locomotion::resolve(0,id,p,p,door.y);
     if(!(hit.flags&0x100)&&dist(hit.p,p)<=450)p=hit.p;
    }
    float floor;
    if(!copy->clearLanding(door,p,floor))continue;
    if(radius>450&&!clearShot(id,door.p,door.y-1000,p,floor-1000))continue;
    copy->h().p=p;copy->h().y=floor;
    copy->driver.start(0,copy->h(),assets.actor(),copy->weaponId());
    copy->aimTarget=-1;copy->doorSource=copy->doorPc=-1;
    copy->blocked=false;copy->travel.browser=false;
    copy->animatePlayer();
    if(copy->cast.empty())copy->animateLive();
    *this=move(*copy);return true;
   }
  }
 }
 return false;
}
void restoreTravel(){
 int now=frame;auto checkpoint=move(beforeTravel);
 *this=move(*checkpoint);frame=now;syncFlags();travel={};
 sound=CancelFX;auxSound=Silent;speech=-1;doorCue=nullptr;closing=false;
 note("travel-restore");
}
bool travelInput(Input in){
 auto k=in.pressed;
 if(beforePractice||practice.browser)return false;
 bool finish=beforeTravel&&((k&EndPractice)||(page==Screen::GameOver&&(k&(OK|Use|Cancel|TravelKey))));
 if(!finish&&!travel.browser&&!(k&TravelKey))return false;
 if(!finish&&!travel.browser&&(page!=Screen::Play||scene()||fade||movie||ropeKind||waiting||grabber>=0||
    (carAge>=0&&carAge<=carReturnLast)||barTick||reach||rise||climb||reloadTick||hurt>12))return false;
 ++frame;event.clear();speech=-1;sound=auxSound=Silent;doorCue=nullptr;closing=false;skipVoice=false;
 if(finish){restoreTravel();return true;}
 if(!travel.browser){
  auto&v=travel.rooms;v.clear();
  for(int i=0x100;i<=0x110;i++)if(travelRoom(i))v.push_back(i);
  if(travelRoom(Hall))v.push_back(Hall);
  travel.row=int(find(v.begin(),v.end(),h().room)-v.begin());
  if(travel.row>=int(v.size()))travel.row=0;
  travel.message.clear();travel.browser=true;travel.repeat=0;
  sound=OpenMenu;note("travel-open");return true;
 }
 if(k&(TravelKey|Cancel|EndPractice)){
  travel.browser=false;carriedActions|=in.held&~U(Up|Down|Left|Right|Run);
  sound=CancelFX;note("travel-cancel");return true;
 }
 if(in.held&(Up|Down|Next|Prev)){
  if(++travel.repeat>=15&&travel.repeat%4==0)k|=in.held&(Up|Down|Next|Prev);
 }else travel.repeat=0;
 int old=travel.row;
 int step=bool(k&Down)-bool(k&Up)+8*(bool(k&Next)-bool(k&Prev));
 travel.row=clamp(old+step,0,int(travel.rooms.size())-1);
 if(old!=travel.row){travel.message.clear();sound=Click;note("travel-select");}
 if(k&(OK|Use)){
  int id=travel.rooms[travel.row];
  if(arriveTravel(id)){
   travel.browser=false;carriedActions|=in.held&~U(Up|Down|Left|Right|Run);
   sound=Find;note("travel-enter-"+hexId(id));
  }else{
   travel.message=L"Нет безопасной точки входа.";note("travel-blocked-"+hexId(id));sound=ErrorFX;
  }
 }
 return true;
}
