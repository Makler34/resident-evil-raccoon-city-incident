// Transient state belongs to this play session. Only items, life, files
// and actual exploration flags go into the save.
int menuClock=0,headerButton=-1,command=-1,commandAge=0,menuRepeat=0;
bool examining=false,archive=false;
int menuPrompt=-1,promptPage=0,mixAge=0,healAge=0,healValue=0;
int pickupStage=0,pickupSlot=-1,examineAge=0;
bool enhanced=false;
int mapDx=0,mapDy=0,mapItem=-1,returnSlot=-1,returnHeader=-1;
bool mapOverview=false;
int mapZoom=100;
bool townMap()const{
 return w.readFile[164]||w.taken[249]||w.flags[7][249]||mapItem>=0;
}
void openMap(int itemBit=-1){
 returnSlot=page==Screen::Inventory?cursor:-1;
 mapDx=mapDy=0;mapOverview=false;mapZoom=100;mapItem=itemBit;resetMapView();returnHeader=headerButton;
 pausePage(Screen::Map);sound=OpenMenu;
 if(itemBit>=0)for(int j=0x100;j<=0x10f;++j)w.known[j]=1;
}
#include "statusmaplogic.h"
void closeFile(bool all=false){
 sound=CancelFX;
 if(page==Screen::Files&&returnSlot>=0&&!all){
  if(!archive){archive=true;detailPage=0;return;}
  pausePage(Screen::Inventory);cursor=returnSlot;headerButton=returnHeader;
 }else resume();
 returnSlot=-1;
}
// File_order_tbl 800A00B0. The archive index is a grid position, not
// an item number. Unread cells remain selectable but reveal no titles.
int fileCell=0;
static int fileNumber(int cell){
 static constexpr int order[]={0,28,27,22,4,5,17,2,6,23,24,7,16,18,3,1,8,10,9,13,26,19,25,12,11,20,14,15,21,29};
 return order[cell];
}
int fileItem(int cell)const{
 int n=fileNumber(cell),id=n==0?131:n==28?132:n+133;
 return personalFile(id)&&w.readFile[id]?id:0;
}
void openArchive(bool index){
 returnSlot=index&&page==Screen::Inventory?cursor:-1;returnHeader=headerButton;
 pausePage(Screen::Files);fileCell=0;cursor=fileItem(0);detailPage=0;archive=index;
 headerButton=0;sound=OpenMenu;
}
void archiveInput(int row,int col,bool ok){
 if(ok){
  if(cursor&&details.pageCount(cursor)){archive=false;detailPage=0;sound=Find;}
  else sound=ErrorFX;
  return;
 }
 int old=fileCell;
 if(col>0&&fileCell%5==4&&fileCell<15)fileCell+=11;
 else if(col<0&&fileCell%5==0&&fileCell>=15)fileCell-=11;
 else if(row&&fileCell%15+row*5>=0&&fileCell%15+row*5<15)fileCell+=row*5;
 else if(col&&fileCell%5+col>=0&&fileCell%5+col<5)fileCell+=col;
 if(old!=fileCell){sound=Click;cursor=fileItem(fileCell);detailPage=0;}
}
static bool moreText(int index,int section){
 if(index<0||index>=151)return false;
 classic::bank.load(dataDir);
 auto&msg=classic::bank.sys[index];
 return count(msg.begin(),msg.end(),0xfd)>section;
}
void alertItem(int id){
 menuPrompt=id;promptPage=0;choiceNo=false;
}
int pickupPlace(const Trigger&t)const{
 Item a{t.item,max(1,t.amount)};
 if(!a.valid())return -1;
 if(a.stack())for(int i=0;i<heroSlots;++i)if(w.bag[i].id==a.id&&w.bag[i].n+a.n<=items[a.id].maxNum)return i;
 return w.find(0);
}
void finishPickup(){
 rise=lowPickup()?action::find({0,-1,5}).count():0;
 if(page==Screen::Pickup)resume();
}
void pickupInput(bool moveChoice,bool ok,bool back){
 auto&t=dataSet.triggers.at(picked);
 if(t.item==164||fieldDocument(t.item)){
  if(t.item!=164&&moveChoice){choiceNo=!choiceNo;sound=Click;}
  if(ok||back){
   bool accept=ok&&(t.item==164||!choiceNo);
   sound=accept?Find:CancelFX;
   if(accept)pickup(t);
   finishPickup();
  }
  return;
 }
 if(pickupStage>0&&pickupStage<=10){
  if(++pickupStage==11){
   if(!pickup(t)){pickupSlot=-1;pickupStage=0;sound=ErrorFX;}
  }
  return;
 }
 if(pickupSlot<0||pickupStage==11){
  if(ok||back){sound=CancelFX;finishPickup();}return;
 }
 if(moveChoice){choiceNo=!choiceNo;sound=Click;}
 if(back||(ok&&choiceNo)){sound=CancelFX;finishPickup();return;}
 if(ok){pickupStage=1;sound=Find;}
}
void invokeItem(){
 auto&a=w.bag[cursor];int id=a.id;
 if(a.weapon()){w.equipped=w.equipped==cursor?-1:cursor;command=-1;note("equip-"+to_string(weaponId()));return;}
 if(beforePractice&&(id==129||id==67||id==66||id==115)){alertItem(7);return;}
 if(id==129&&target(8)){resume();use();return;}
 if((id==67||id==66)&&boundRope()&&hitAt(w,id==67?540:560)){useLighter(id);return;}
 if(id==115&&doorAt()&&doorAt()->key==115){auto d=doorAt();resume();open(*d);return;}
 if(id>=32&&id<=42){
  if(id==35){alertItem(7);return;}
  if(id==42&&!a.n){alertItem(14);return;}
  // St_item_use gives the healing sweep 28 columns and advances it
  // from -32 through +80 in steps of three before consuming the item.
  healValue=id==34?0:(id==33||id==37)?50:(id==36||id==40)?100:200;
  healAge=1;return;
 }
 alertItem(items[id].kind==2?5:7);
}
void finishHealing(){
 auto&a=w.bag[cursor];
 h().hp=min(200,h().hp+healValue);if(healValue)lifeGuard=false;
 note("use-"+to_string(a.id));
 if(a.id==42)--a.n;else{w.erase(cursor);cursor=w.compact(cursor);}
 driver.reset();menuClock=0;healAge=0;command=-1;
}
void beginMix(){
 selection=cursor;page=Screen::Combine;command=1;commandAge=6;mixAge=0;menuPrompt=-1;enhanced=false;
}
void tryMix(bool advanced){
 World test=w;
 if(!test.combine(selection,cursor,advanced)){
  const auto&a=w.bag[selection];const auto&b=w.bag[cursor];
  if(selection!=cursor){
   for(auto r:recipes)if((r.first==a.id&&r.second==b.id)||(r.first==b.id&&r.second==a.id)){
    if(r.kind==0)alertItem(r.first==12?10:items[r.first].kind==1?2:3);
    if(r.kind==3)alertItem(8);
    break;
   }
  }
  sound=ErrorFX;note("mix-denied");return;
 }
 sound=Find;enhanced=advanced;mixAge=1;note("mix-start");
}
void commitMix(){
 mixAge=0;
 if(!w.combine(selection,cursor,enhanced)){sound=ErrorFX;return;}
 int dest=w.bag[selection].id?selection:cursor;
 cursor=w.compact(dest);command=-1;page=Screen::Inventory;note("combine");
}
void examineInput(bool ok,bool back){
 if(examineAge<12){++examineAge;return;}
 if(!ok&&!back)return;
 auto&a=w.bag[cursor];int id=a.id;
 if(id<134&&moreText(id+16,promptPage)){++promptPage;sound=Notify;return;}
 examining=false;command=-1;sound=CancelFX;
 if(id==55){a.id=56;note("check-56");sound=Find;}
 if(id==131||id==132){
  w.erase(cursor);w.compact(cursor);readDocument(id);sound=OpenMenu;
 }
}
void selectCell(int row,int col){
 // Entry indices -4..-1 are the two halves of EXIT, FILE and MAP.
 int from=headerButton==2?(cursor&1)-4:headerButton>=0?headerButton-2:cursor;
 int index=from;
 if(row<0&&index>=(page==Screen::Combine?2:-2))index-=2;
 if(row>0&&index<heroSlots-2)index+=2;
 if(col<0&&(index&1))--index;
 if(col>0&&!(index&1))++index;
 if(index==from)return;
 if(index>=-2||from>=-2)sound=Click;
 headerButton=index< -2?2:index<0?index+2:-1;
 cursor=index<0?index&1:index;
}
void inventoryInput(Input in,int row,int col,bool ok,bool back){
 auto k=in.pressed;
 if(healAge){if(++healAge>38)finishHealing();return;}
 if(mixAge){if(++mixAge>5)commitMix();return;}
 if(examining){examineInput(ok,back);return;}
 if(menuPrompt>=0){
  if(menuPrompt==13){
   if(row||col){choiceNo=!choiceNo;sound=Click;}
   if(ok||back){menuPrompt=-1;tryMix(ok&&!choiceNo);}
  }else if(ok||back){
   if(moreText(menuPrompt,promptPage)){++promptPage;sound=Notify;}
   else{menuPrompt=-1;if(page!=Screen::Combine)command=-1;sound=CancelFX;}
  }
  return;
 }
 if(!(in.held&(Up|Down|Left|Right))||(k&(Up|Down|Left|Right)))menuRepeat=0;
 else if(++menuRepeat>=15&&menuRepeat%4==0){
  row=bool(in.held&Down)-bool(in.held&Up);col=bool(in.held&Right)-bool(in.held&Left);
 }
 if(page==Screen::Combine){
  if(back){cursor=selection;command=-1;page=Screen::Inventory;sound=CancelFX;return;}
  if(ok||(k&Reload)){
   if(w.enhancedChoice(selection,cursor))alertItem(13);else tryMix(false);
  }else selectCell(row,col);
  return;
 }
 if(command>=0){
  commandAge=min(commandAge+1,6);
  if(back||k&Flip){command=-1;sound=CancelFX;return;}
  auto&a=w.bag[cursor];
  int count=(items[a.id].attr&0x10)?4:3;
  if(ok){
   sound=Find;
   if(command==2||(command==0&&(a.id==131||a.id==132))){
    examining=true;examineAge=promptPage=0;note("check-"+to_string(a.id));
   }else if(command==0)invokeItem();
   else if(command==1)beginMix();
   else if(command==3&&count==4){a.id=a.id==14?15:14;note("switch-"+to_string(a.id));}
  }else if(row){command=(command+row+count)%count;sound=Click;}
  return;
 }
 if(back||k&Menu){resume();sound=CancelFX;return;}
 if(k&MapKey){openMap();return;}
 if(k&Page){openArchive(true);return;}
 if(k&Aim){headerButton=headerButton>=0?-1:0;sound=Click;return;}
 if(headerButton>=0&&ok){
  if(headerButton==0)openArchive(true);else if(headerButton==1)openMap();
  else{resume();sound=CancelFX;}
  return;
 }
 if(headerButton<0&&(ok||(k&(Flip|Reload)))){
  if(!w.bag[cursor].id){sound=ErrorFX;return;}
  sound=Find;
  if(k&Reload)beginMix();else{command=0;commandAge=0;}
  return;
 }
 selectCell(row,col);
}
