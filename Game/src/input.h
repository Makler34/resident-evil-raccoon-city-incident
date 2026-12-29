#pragma once
#include "game.h"
struct Controls {
 U prev=0,held=0,tapped=0;
 static U vk(int key){
  switch(key){
   case 'W':case VK_UP:return Up;case 'S':case VK_DOWN:return Down;
   case 'A':case VK_LEFT:return Left;case 'D':case VK_RIGHT:return Right;
   case VK_SHIFT:case VK_LSHIFT:case VK_RSHIFT:return Run;
   case 'E':case VK_SPACE:return Use;case 'Q':return Aim;
   case 'R':return Reload;case 'F':return Flip;case 'M':return MapKey;
   case VK_TAB:return Menu;case VK_ESCAPE:return Cancel;case VK_RETURN:return OK;
   case VK_F2:return Practice;case VK_F3:return TravelKey;case VK_DELETE:return RemoveActor;case VK_BACK:return EndPractice;
   case 'J':return Page;case VK_PRIOR:return Prev;case VK_NEXT:return Next;
   case 'C':return CerberusKey;case 'T':return CerberusStart;
   case 'V':return DogVariant;case 'B':return DogWeapon;case 'H':return DogHero;
   case 'N':return DogBuddy;case 'G':return DogSignal;case 'X':return DogPulse;
   case 'K':return DogBank;case 'L':return DogPanel;
  }return 0;
 }
 static U token(const string&key){
  static const map<string,int> values={{"W",'W'},{"A",'A'},{"S",'S'},{"D",'D'},{"E",'E'},{"R",'R'},{"F",'F'},{"Q",'Q'},{"M",'M'},{"J",'J'},{"SHIFT",VK_SHIFT},{"TAB",VK_TAB},{"ENTER",VK_RETURN},{"ESC",VK_ESCAPE},{"UP",VK_UP},{"DOWN",VK_DOWN},{"LEFT",VK_LEFT},{"RIGHT",VK_RIGHT},{"SPACE",VK_SPACE},{"PGUP",VK_PRIOR},{"PGDN",VK_NEXT},{"F2",VK_F2},{"F3",VK_F3},{"DELETE",VK_DELETE},{"DEL",VK_DELETE},{"BACKSPACE",VK_BACK}};
  if(key=="-")return 0;
  if(key.size()==1&&string_view("CTVBHNGXKL").find(key[0])!=string_view::npos)return vk(key[0]);
  auto it=values.find(key);if(it==values.end())throw runtime_error("Unknown control "+key);return vk(it->second);
 }
 static U decode(string keys){U v=0;istringstream s(keys);string word;while(getline(s,word,'+'))v|=token(word);return v;}
 void down(int key){U a=vk(key);tapped|=a&~held;held|=a;}
 void up(int key){held&=~vk(key);}
 void reset(){prev=held=tapped=0;}
 Input next(U v){
  Input in{};in.held=v;in.pressed=(v&~prev)|tapped;prev=v;tapped=0;
  in.x=float(bool(v&Right))-float(bool(v&Left));in.y=float(bool(v&Up))-float(bool(v&Down));return in;
 }
 Input read(){
  U v=held;XINPUT_STATE state{};
  bool pad=XInputGetState(0,&state)==ERROR_SUCCESS;auto&s=state.Gamepad;
  if(pad){
   U b=s.wButtons;
   auto key=[&](U mask,U a){if(b&mask)v|=a;};
   key(XINPUT_GAMEPAD_DPAD_UP,Up);key(XINPUT_GAMEPAD_DPAD_DOWN,Down);
   key(XINPUT_GAMEPAD_DPAD_LEFT,Left);key(XINPUT_GAMEPAD_DPAD_RIGHT,Right);
   key(XINPUT_GAMEPAD_A,Use);key(XINPUT_GAMEPAD_B,Cancel);key(XINPUT_GAMEPAD_X,Run);
   key(XINPUT_GAMEPAD_Y,Menu);key(XINPUT_GAMEPAD_START,OK);key(XINPUT_GAMEPAD_BACK,MapKey);
   key(XINPUT_GAMEPAD_RIGHT_SHOULDER,Aim);key(XINPUT_GAMEPAD_LEFT_SHOULDER,Reload);
   key(XINPUT_GAMEPAD_LEFT_THUMB,Flip);key(XINPUT_GAMEPAD_RIGHT_THUMB,Page);
   if(s.bLeftTrigger>60)v|=Aim;if(s.bRightTrigger>60)v|=Use;
   if(s.sThumbLX>16000)v|=Right;if(s.sThumbLX< -16000)v|=Left;
   if(s.sThumbLY>16000)v|=Up;if(s.sThumbLY< -16000)v|=Down;
  }
  Input in=next(v);in.pad=pad;
  if(pad&&(abs(int(s.sThumbLX))>16000||abs(int(s.sThumbLY))>16000)){
   in.stick=true;in.lx=s.sThumbLX;in.ly=s.sThumbLY;
  }
  return in;
 }
};
#include "encounters.h"
struct Trace {
 EncounterLog encounters;
 ofstream out,practice,status,travel,cerberus,dogAudio,dogState,dogRush,dogField,dogPack,dogClimb,dogContact;
 Trace(fs::path p):encounters(p.parent_path()/"encounters.tsv"),out(p),practice(p.parent_path()/"practice.tsv"),status(p.parent_path()/"status.tsv"),travel(p.parent_path()/"travel.tsv"){
  cerberus.open(p.parent_path()/"cerberus.tsv");
  dogAudio.open(p.parent_path()/"cerberus-audio.tsv");
  dogRush.open(p.parent_path()/"cerberus-rush.tsv");
  dogRush<<"tick\tactor\tpc\ttrigger\tstate\tage\tx\ty\tz\tyaw\tmove\tkey\tmode\thp\tevent\n";
  dogState.open(p.parent_path()/"cerberus-state.tsv");
  dogContact.open(p.parent_path()/"cerberus-contact.tsv");
  dogContact<<"tick\tactor\thero\tdonor\tcheck\tkey\ttestX\ttestY\ttestZ\tvisibleX\tvisibleY\tvisibleZ\theroX\theroY\theroZ\tclip\tpose\tprotected\thpBefore\thpAfter\tlimit\tgap\thigh\tlow\tsweep\tdx\tdz\n";
  dogClimb.open(p.parent_path()/"cerberus-climb.tsv");
  dogClimb<<"tick\tactor\tstage\tshape\tdown\tkey\tedgeX\tedgeZ\tyaw\tx\ty\tz\tfloor\tonTop\trun\tmomentum\timpulse\tangle\tspeed\tvy\tstop\towner\tabort\tp7\tp10\tp13\tp16\tnormal\tinset\tdx\tdz\tclearance\tcalm\tfollow\n";
  dogPack.open(p.parent_path()/"cerberus-pack.tsv");
  dogPack<<"tick\tactor\tgroup\trole\tleader\tflank\treached\tgoalX\tgoalZ\tfrontX\tfrontZ\tyield\tattack\toriginX\toriginZ\tlastAttack\twishX\twishZ\tpushX\tpushZ\taction\n";
  dogField.open(p.parent_path()/"cerberus-field.tsv");
  dogField<<"tick\tactor\tphase\tplan\tnode\tnodes\tgoalX\tgoalZ\tground\tworldY\tstartY\tpeak\tairStep\tlandY\tjump\tblocked\twounds\tdrips\tpool\thalfX\thalfZ\ttravel\tfireTick\tdirected\tfromX\tfromY\tfromZ\tcoverGoal\tvisible\tinCone\tlock\n";
  dogState<<"tick\tactor\ttarget\tgoalX\tgoalZ\tarea\tfrom\tphase\tsense\tcontact\tsignal\tbodyX\tbodyZ\tneck2\tneck3\ttilt\tweapon\tband\treaction\tblood\thero\tbuddy\tactive\trank\tbuddyHP\tbuddyX\tbuddyZ\tvariant\tchoice\tvia\troute\tdirect\tignoreShot\twaiting\tbarred\twarning\tevade\tprotected\tbodyHit\tpartnerHit\tpieces\telement\tdrops\tcorpse\tsideTilt\tlookX\tlookZ\tevent\theroClip\theroKey\tmotionBank\tneckTrack\tbiteBlocked\tdogSteps\theroBusy\n";
  dogAudio<<"tick\troom\tactor\tid\twave\tgain\tbank\tpan\tdistance\tleft\tright\tpriority\tmask\tvoice\taccepted\tlock\tcut\toccluded\tattenuation\tsourceX\tsourceY\tsourceZ\n";
  cerberus<<"tick\troom\tactor\ttoken\thp\tstate\tmode\tclock\tmove\tkey\tx\ty\tz\tyaw\tground\tspeed\tvy\tairborne\tneck\tjawX\tjawY\tjawZ\tgap\tstress\tfix\tstuck\thit\tpending\talert\tjhp\tjbank\tjmove\tjkey\thurt\tdodge\tpair\tbiteD\tdy1\tdy11\tfire\tnoBite\tdetached\tpc\tevent\n";
  travel<<"tick\troom\tmenu\trow\tselected\tbranch\tpractice\tknown\tvisited\ttaken\topened\tactors\tevent\n";
  status<<"tick\tpage\tcursor\theader\tcommand\ttarget\tprompt\tpart\tcheck\tpickup\theal\tmix\tsound\tequipped\tevent\n";
  practice<<"tick\troom\tmenu\tgroup\trow\tselection\ttotal\tevent\tuid\tmodel\thp\tmode\tx\ty\tz\tyaw\tfamily\tmove\tframe\n";
  out<<"tick\troom\tcut\tx\ty\tz\tyaw\thp\tclip\tframe\tmode\tkeys\tpage\tcursor\tscene\tsceneTick\tflags\tribbons\tinventory\tenemies\tsfx\tvoice\tevent\ttarget\tstep\tseed\ttheme\tslot\tlocks\tactor_state\tpose\tcast\tscript_poses\ttown_map\n";}
 void audio(Game&g){
  for(auto&s:g.dogSounds)
   dogAudio<<g.frame<<'\t'<<hexId(g.h().room)<<'\t'<<s.actor<<'\t'<<s.number<<'\t'<<s.wave<<'\t'<<s.gain<<'\t'<<hexId(s.bank)<<'\t'<<s.pan<<'\t'<<s.distance<<'\t'<<s.left<<'\t'<<s.right<<'\t'<<s.priority<<'\t'<<s.mask<<'\t'<<s.voice<<'\t'<<s.accepted<<'\t'<<s.lock<<'\t'<<s.cut<<'\t'<<s.occluded<<'\t'<<s.attenuation<<'\t'<<s.sourceX<<'\t'<<s.sourceY<<'\t'<<s.sourceZ<<'\n';
 }
 void line(Game&g,Input in){
  encounters.sample(g);
  if(g.h().room==0x109)for(int index=0;index<g.w.enemyCount;++index){
   auto&e=g.w.enemies[index];if(e.room!=0x109||e.type!=32||!g.cast.contains(index))continue;
   auto&pose=g.cast.at(index);
   dogRush<<g.frame<<'\t'<<index<<'\t'<<e.pc<<'\t'<<int(g.w.flags[3][29])<<'\t'<<e.state<<'\t'<<e.age
    <<'\t'<<int(e.p.x)<<'\t'<<int(e.y-g.dogAir(index))<<'\t'<<int(e.p.z)<<'\t'<<locomotion::angle(e.yaw)
    <<'\t'<<pose.id.move<<'\t'<<pose.frame<<'\t'<<(g.dogs.contains(index)?int(g.dogs.at(index).mode):-1)
    <<'\t'<<e.hp<<'\t'<<g.event<<'\n';
  }
  for(auto&[index,d]:g.dogs){
   auto&e=g.combatant(index);if(e.room!=g.h().room||!g.cast.contains(index))continue;
   auto&pose=g.cast.at(index);auto&j=g.playerPose;
   auto heroClip=g.dogHero?g.dogActorClip(g.dogHero):pair<int,int>{-1,j.frame};
   auto&team=d.pack;auto front=g.dogFront(e.p,e.yaw);
   auto&c=d.contact;
   if(c.frame==g.frame||((pose.id.move==20||pose.id.move==21)&&d.stamp==g.frame)){
    auto pos=c.frame==g.frame?c.origin:V{g.h().p.x,g.height(),g.h().p.z};
    dogContact<<g.frame<<'\t'<<index<<'\t'<<g.dogHero<<'\t'<<(d.re3?3:2)<<'\t'<<c.reason<<'\t'<<(c.reason?c.stage:pose.frame)
     <<'\t'<<c.jaw.x<<'\t'<<c.jaw.y<<'\t'<<c.jaw.z<<'\t'<<d.jaw.x<<'\t'<<d.jaw.y<<'\t'<<d.jaw.z
     <<'\t'<<pos.x<<'\t'<<pos.y<<'\t'<<pos.z<<'\t'<<(g.dogHero?heroClip.first:j.id.move)<<'\t'<<heroClip.second
     <<'\t'<<c.protectedNow<<'\t'<<(c.reason?c.hp:g.h().hp)<<'\t'<<(c.reason?c.after:g.h().hp)<<'\t'<<c.limit
     <<'\t'<<d.biteDistance<<'\t'<<d.highGap<<'\t'<<d.lowGap<<'\t'<<c.blocked<<'\t'<<c.adjust.x<<'\t'<<c.adjust.z<<'\n';
   }
   dogPack<<g.frame<<'\t'<<index<<'\t'<<team.group<<'\t'<<team.role<<'\t'<<team.leader<<'\t'<<team.flank<<'\t'<<team.arrived
    <<'\t'<<int(team.goal.x)<<'\t'<<int(team.goal.z)<<'\t'<<int(front.x)<<'\t'<<int(front.z)<<'\t'<<team.yield
    <<'\t'<<(d.mode==Game::Canine::Leap)<<'\t'<<int(team.origin.x)<<'\t'<<int(team.origin.z)<<'\t'<<team.release
     <<'\t'<<int(team.wish.x)<<'\t'<<int(team.wish.z)<<'\t'<<int(team.push.x)<<'\t'<<int(team.push.z)<<'\t'<<team.action<<'\n';
   auto&l=d.lift;
   if(l.action||l.site>=0||l.impact||l.aborts){
    auto paws=l.track()?g.dogLiftTrack(l.descending).at(l.key).paws:array<int,4>{};
    dogClimb<<g.frame<<'\t'<<index<<'\t'<<int(l.action)<<'\t'<<l.site<<'\t'<<l.descending<<'\t'<<l.key
     <<'\t'<<int(l.edge.x)<<'\t'<<int(l.edge.z)<<'\t'<<l.yaw<<'\t'<<int(e.p.x)<<'\t'<<int(e.y-d.air)<<'\t'<<int(e.p.z)
     <<'\t'<<int(e.y)<<'\t'<<l.top<<'\t'<<l.run<<'\t'<<l.momentum<<'\t'<<l.impact<<'\t'<<l.vector<<'\t'<<l.velocity
     <<'\t'<<d.vy<<'\t'<<l.braked<<'\t'<<l.actor<<'\t'<<l.aborts;
    for(int paw:paws)dogClimb<<'\t'<<paw;
    dogClimb<<'\t'<<l.normal<<'\t'<<l.inset<<'\t'<<l.dx<<'\t'<<l.dz<<'\t'<<l.lift<<'\t'<<l.calm<<'\t'<<l.follow<<'\n';
   }
   auto&nav=d.path;
   auto mark=nav.waypoint<int(nav.points.size())?nav.points[nav.waypoint]:d.aimPoint;
   dogField<<g.frame<<'\t'<<index<<'\t'<<int(nav.phase)<<'\t'<<nav.revision<<'\t'<<nav.waypoint<<'\t'<<nav.points.size()<<'\t'<<int(mark.x)<<'\t'<<int(mark.z)
     <<'\t'<<int(e.y)<<'\t'<<int(e.y-d.air)<<'\t'<<int(nav.baseY)<<'\t'<<int(nav.peak)<<'\t'<<nav.steps<<'\t'<<int(nav.landingY)
     <<'\t'<<nav.attempt<<'\t'<<nav.obstacle<<'\t'<<d.hits<<'\t'<<d.drips<<'\t'<<d.pool<<'\t'<<(d.pool?1200+8*d.pool:0)<<'\t'<<(d.pool?600+8*d.pool:0)<<'\t'<<nav.travel
     <<'\t'<<d.danger.fired<<'\t'<<d.danger.kind<<'\t'<<int(d.danger.hand.x)<<'\t'<<int(d.danger.hand.y)<<'\t'<<int(d.danger.hand.z)
     <<'\t'<<d.danger.shelter<<'\t'<<(d.danger.kind?int(g.dogFireVisible(d)):-1)<<'\t'<<(d.danger.seen==g.frame)<<'\t'<<g.aimTarget<<'\n';
   dogState<<g.frame<<'\t'<<index<<'\t'<<d.target<<'\t'<<int(d.aimPoint.x)<<'\t'<<int(d.aimPoint.z)<<'\t'<<d.toArea<<'\t'<<d.fromArea<<'\t'<<d.walkPhase<<'\t'<<d.sense<<'\t'<<d.walkContact<<'\t'<<d.released<<'\t'<<int(d.body.x)<<'\t'<<int(d.body.z)<<'\t'<<d.neck<<'\t'<<d.neck3<<'\t'<<d.tilt<<'\t'<<d.weapon<<'\t'<<d.band<<'\t'<<d.reaction<<'\t'<<d.blood<<'\t'<<g.dogHero<<'\t'<<g.dogBuddy.model<<'\t'<<g.dogBuddy.active<<'\t'<<g.dogBuddy.rank<<'\t'<<g.dogBuddy.hp<<'\t'<<int(g.dogBuddy.p.x)<<'\t'<<int(g.dogBuddy.p.z)<<'\t'<<d.variant<<'\t'<<d.choice<<'\t'<<d.via<<'\t'<<d.rootCount<<'\t'<<d.direct<<'\t'<<d.ignoreShot<<'\t'<<d.waitingSignal<<'\t'<<d.barred<<'\t'<<d.warning<<'\t'<<g.dogEvadeMove<<'\t'<<g.dogProtected<<'\t'<<d.bodyHit<<'\t'<<d.partnerHit<<'\t'<<d.pieces<<'\t'<<d.element<<'\t'<<d.drops<<'\t'<<d.corpse<<'\t'<<d.sideTilt<<'\t'<<int(d.lookPoint.x)<<'\t'<<int(d.lookPoint.z)<<'\t'<<g.event<<'\t'<<heroClip.first<<'\t'<<heroClip.second<<'\t'<<pose.id.key<<'\t'<<d.neckTrack<<'\t'<<(d.blockedFrame==g.frame)<<'\t'<<d.stepsThisTick<<'\t'<<g.dogBusy<<'\n';
   cerberus<<g.frame<<'\t'<<hexId(e.room)<<'\t'<<index<<'\t'<<d.token<<'\t'<<e.hp<<'\t'<<e.state
    <<'\t'<<int(d.mode)<<'\t'<<d.tick<<'\t'<<pose.id.move<<'\t'<<pose.frame
    <<'\t'<<int(e.p.x)<<'\t'<<int(e.y-d.air)<<'\t'<<int(e.p.z)<<'\t'<<locomotion::angle(e.yaw)<<'\t'<<int(e.y)
    <<'\t'<<d.speed<<'\t'<<d.vy<<'\t'<<d.airborne<<'\t'<<d.neck
    <<'\t'<<int(d.jaw.x)<<'\t'<<int(d.jaw.y)<<'\t'<<int(d.jaw.z)<<'\t'<<int(d.gap)
    <<'\t'<<d.stress<<'\t'<<d.fix<<'\t'<<d.stuck<<'\t'<<d.hit<<'\t'<<d.pending<<'\t'<<g.dogAlert
    <<'\t'<<g.h().hp<<'\t'<<j.id.family<<':'<<j.id.key<<'\t'<<j.id.move<<'\t'<<j.frame
    <<'\t'<<g.hurt<<'\t'<<g.dodge<<'\t'<<(g.dogFatal==index&&g.dogPaired)
    <<'\t'<<d.biteDistance<<'\t'<<d.highGap<<'\t'<<d.lowGap<<'\t'<<d.fire<<'\t'<<d.noBite
    <<'\t'<<d.detached<<'\t'<<e.pc<<'\t'<<g.event<<'\n';
  }
  if(g.page!=Screen::Play||g.sound||!g.event.empty()){
   status<<g.frame<<'\t'<<int(g.page)<<'\t'<<g.cursor<<'\t'<<g.headerButton<<'\t'<<g.command<<'\t'
      <<(g.page==Screen::Combine?g.selection:-1)<<'\t'<<g.menuPrompt<<'\t'<<g.promptPage<<'\t'<<g.examining<<'\t'
      <<g.pickupStage<<'\t'<<g.healAge<<'\t'<<g.mixAge<<'\t'<<g.sound<<'\t'<<g.w.equipped<<'\t'<<g.event<<'\n';
  }
  if(g.travel.browser||g.event.starts_with("travel-")||g.beforeTravel&&!g.event.empty()){
   auto&state=g.travel;auto&w=g.w;
   travel<<g.frame<<'\t'<<hexId(g.h().room)<<'\t'<<state.browser<<'\t'<<state.row<<'\t'
         <<(state.rooms.empty()?"-":hexId(state.rooms[state.row]))<<'\t'<<bool(g.beforeTravel)<<'\t'<<bool(g.beforePractice);
   auto bits=[&](auto&list){travel<<'\t';for(size_t i=0;i<size(list);i++)if(list[i])travel<<i<<',';};
   bits(w.known);bits(w.visited);bits(w.taken);bits(w.opened);travel<<'\t';
   for(int i=0;i<w.enemyCount;i++){
    auto&e=w.enemies[i];travel<<hexId(e.room)<<':'<<e.slot<<':'<<e.hp<<':'<<e.state<<':'<<int(e.p.x)<<':'<<int(e.p.z)<<',';
   }
   travel<<'\t'<<g.event<<'\n';
  }
  auto&test=g.practice;
  if(test.browser||g.beforePractice||g.event.starts_with("test-")){
   auto head=[&](){practice<<g.frame<<'\t'<<hexId(g.h().room)<<'\t'<<test.browser<<'\t'<<test.tab<<'\t'<<test.row()<<'\t'<<test.choice()<<'\t'<<test.actors.size()<<'\t'<<g.event;};
   if(test.actors.empty()) {head();practice<<"\t-\t-\t-\t-\t-\t-\t-\t-\t-\t-\t-\n";}
   for(auto&[uid,actor]:test.actors){
    auto&e=actor.body;auto&v=g.cast.at(uid);head();
    practice<<'\t'<<(uid-enemyMax+1)<<'\t'<<e.type<<'\t'<<e.hp<<'\t'<<e.state<<'\t'<<int(e.p.x)<<'\t'<<int(e.y)<<'\t'<<int(e.p.z)
            <<'\t'<<locomotion::angle(e.yaw)<<'\t'<<v.id.family<<'\t'<<v.id.move<<'\t'<<v.frame<<'\n';
   }
  }
  auto&h=g.h();auto&w=g.w;
  out<<g.frame<<'\t'<<hexId(h.room)<<'\t'<<h.cut<<'\t'<<int(h.p.x)<<'\t'<<int(g.height())<<'\t'<<int(h.p.z)<<'\t'<<locomotion::angle(h.yaw)<<'\t'<<h.hp<<'\t'<<g.driver.clip<<'\t'<<g.driver.counter<<'\t'<<g.driver.mode<<'\t'<<in.held<<'\t'<<int(g.page)<<'\t'<<g.cursor<<'\t'<<int(g.story)<<'\t'<<g.sceneTick<<'\t';
  for(int j:{2,3,4,5,7,9})for(int k=0;k<256;k++)if(w.flags[j][k])out<<j<<'.'<<k<<',';
  for(int i:{2,33})if(w.omFlags[i])out<<"45."<<i<<',';
  out<<'\t'<<w.amount(129)<<'\t';
  for(auto a:w.bag)out<<a.id<<':'<<a.n<<',';
  out<<'\t';for(int i=0;i<w.enemyCount;i++){auto&e=w.enemies[i];if(e.room==h.room)out<<e.slot<<':'<<e.hp<<',';}
  out<<'\t'<<g.sound<<'\t'<<g.speech<<'\t'<<g.event<<'\t';
  if(auto d=g.doorAt())out<<"door-"<<d->pc<<',';
  if(g.boundRope()&&hitAt(w,1488))out<<"aot-1488,";
  if(g.climbable())out<<"climb,";
  for(int a:{2,8,9})if(auto t=g.target(a))out<<"aot-"<<t->pc<<',';
  if(h.room==0x104&&hitAt(w,1034))out<<"gate";
  out<<'\t'<<g.steps<<'\t'<<w.rng<<'\t'<<themeSession(h.room,w.theme)<<'\t'<<w.slot<<'\t';
  for(int i=0;i<256;i++)if(w.opened[i])out<<i<<',';
  out<<'\t';
  for(int i=0;i<w.enemyCount;i++){auto&e=w.enemies[i];if(e.room==h.room)out<<e.slot<<':'<<e.state<<':'<<int(e.p.x)<<':'<<int(e.p.z)<<',';}
  auto pose=[&](auto&sp){out<<sp.id.family<<':'<<sp.id.key<<':'<<sp.id.move<<':'<<sp.frame;};
  out<<'\t';pose(g.playerPose);out<<'\t';
  for(auto&[i,sp]:g.cast)if(i<enemyMax){out<<w.enemies[i].slot<<':';pose(sp);out<<',';}
  out<<'\t';
  if(g.scene())for(auto&[i,sp]:g.scripted){out<<i<<':';pose(sp);out<<',';}
  out<<'\t'<<int(g.townMap())<<'\n';
 }
};
template<class Sample,class Capture> void readTape(Game&g,const fs::path&path,const fs::path&folder,Sample snd,Capture capture){
 ifstream f(path);if(!f)throw runtime_error("Tape not readable");
 Trace log(folder/"trace.tsv");Controls controls;string line;log.line(g,{});
 while(getline(f,line)&&!g.exit){
  istringstream row(line);int duration=0;string keys,name;
  if(line.empty()||line[0]=='#')continue;
  if(!(row>>duration>>keys)||duration<0||duration>108000)throw runtime_error("Expected ticks keys [image]");
  U held=Controls::decode(keys);
  for(int j=0;j<duration&&!g.exit;j++){
   auto in=controls.next(held);g.tick(in);log.line(g,in);snd(g);log.audio(g);
  }
  if(row>>name&&name[0]!='#'){
   if(name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")!=string::npos)throw runtime_error("Screenshot name");
   capture(g,folder/(name+".bmp"));
  }
 }
}
