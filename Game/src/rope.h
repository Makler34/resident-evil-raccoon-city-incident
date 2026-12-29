// R108. The door AOT (5), the two inventory flags (12/13) and the
// inspection message (11) have independent lifetimes and rectangles.
int ropeReturn=-1,ropeKind=0,ropeClock=0;
bool boundRope()const{return w.jill.room==0x108&&w.flags[3][37]&&!w.flags[9][3];}
bool backPassage()const{
 // P9+2294 restores slot 5 at t54613. A later visit starts with it live.
 return w.flags[9][3]&&story!=Story::Fire&&(wireAge<0||wireAge>=30);
}
void ropeIdle(){
 aim=kick=0;fireAge=-1;
 driver.start(0,h(),assets.actor(),weaponId());
 playerPose.id=driver.current;playerPose.pose=driver.pose;
 playerPose.frame=driver.counter;playerPose.blend=0;
}
void ropeRead(int kind){
 static const vector<wstring> emptyOil={L"You can't use the lighter\nwithout oil."};
 ropeKind=kind;ropeClock=0;ropeReturn=kind==66?7:h().cut;
 inspection=kind==66?&emptyOil:details.line(0x108,1488);
 if(!inspection||inspection->empty())throw runtime_error("R108 message");
 detailPage=0;timer=0;pausePage(Screen::Inspection);
 note(kind==66?"lighter-empty":"read-1488");
}
void ropePage(Input in){
 ++ropeClock;
 const int start=ropeKind==66?8:2;
 if(ropeClock==start)h().cut=6;
 if(ropeClock<start||!(in.pressed&(Use|OK|Cancel|Menu|Next|Prev|Right|Left)))return;
 if(in.pressed&(Left|Prev)){detailPage=max(0,detailPage-1);return;}
 if(!(in.pressed&(Cancel|Menu))&&detailPage+1<int(inspection->size())){
  ++detailPage;note("page-"+to_string(detailPage));return;
 }
 h().cut=ropeReturn;ropeReturn=-1;ropeKind=ropeClock=0;
 resume();ropeIdle();note("rope-return");
}
void useLighter(int id){
 // Sce_at_check tests Jill's point 620 ahead and her current floor.
 if(!boundRope()||!hitAt(w,id==67?540:560)){
  say(L"I don't need to use this right now.");return;
 }
 if(id==66){ropeRead(66);return;}
 resume();ropeIdle();
 // After V2=67 at 54336 P9 takes over at 54351. PS1 updates once
 // per two VBlanks. Select the first step at or after each boundary.
 start(Story::Fire,13,54336,54554);
}
void ropeStep(){
 sceneTick+=2;
 if(sceneTick==54352){
  w.flags[9][3]=1;h().cut=6;
  // Plc_motion is the normal stand even at low HP on the locked shot.
  playerPose.set(assets.actor(),action::gait(h().room,2,weaponId()),0,0,h().p,h().yaw,h().room,true);
  note("rope-lit");
 }
 if(sceneTick==54530){
  // Cut_replace 7->3 followed by Cut_chg(3). Hold the last close-up
  // through the background swap, independently of the logical cut.
  h().cut=3;ropeIdle();note("rope-cut-3");
 }
 if(sceneTick>=stopTick){
  story=Story::None;wireAge=0;blocked=false;scripted.clear();
  note("rope-control");
 }
}
bool ropeLastImage()const{
 return w.jill.room==0x108&&wireAge>=0&&wireAge<2;
}