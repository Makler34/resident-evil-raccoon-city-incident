// status.c St_item_disp and St_counter_move. Draw from the actual
// equipment, inventory and health; the original tables only lay them out.
static void inventoryIcon(classic::Painter&p,const Item&a,int x,int y){
 int key=a.id>=0&&a.id<134?100+a.id:100;
 p.image(key,x,y);
 int attr=items[a.id].attr,mode=a.infinite()?3:attr&3;
 if(!mode)return;
 int at=x+2,keyColor=12+((attr>>2)&3);
 auto digit=[&](int n){p.image(keyColor,at,y+18,4+n*8,19,8,11);at+=8;};
 if(mode==3){digit(11);digit(12);return;}
 for(auto n:to_string(a.n))digit(n-'0');
 if(mode==2)digit(10);
}
static void caption(Canvas&c,const wstring&text,int x,int y,int width,int size=31){
 c.label(text,float(x*3+2),float(y*3+2),float(size),0xff080811,4,float(width*3),0,float(size*1.35));
 c.label(text,float(x*3),float(y*3),float(size),0xffdddacb,4,float(width*3),0,float(size*1.35));
}
static void controls(Canvas&c,const wstring&text){
 c.label(text,26,674,18,0xffbcbbc4,0,908,1,29);
}
static void itemsFrame(classic::Painter&p,Game&g){
 using namespace classic;
 auto&w=g.w;
 for(int i=3;i<5;i++)p.sprite(1,i,128);
 p.image(1,216,80,224,72,8,121);
 p.image(1,304,72,232,64,8,129);
 p.image(1,216,80,220,120,4,4);
 p.image(1,216,84,220,124,4,4,4,76);
 p.image(1,216,160,220,128,4,4);
 for(int i=8;i<15;i++)p.sprite(1,i,128);
 // The three buttons have two eight-pixel strips in their idle and
 // selected variants, at the same origin as Btn_*_ft4 in SLUS.
 constexpr int left[]={224,266,224},top[]={44,44,24},width[]={38,38,80};
 for(int i=0;i<3;i++){
  int v=g.headerButton==i?184:200;
  p.image(1,left[i],top[i],216,v,8,8,width[i],8);
  p.image(1,left[i],top[i]+8,216,v+8,8,8,width[i],8);
  p.sprite(10,15+i);
 }
 auto&weapon=bank.rect[31];
 inventoryIcon(p,w.equipped>=0?w.bag[w.equipped]:Item{},weapon.x,weapon.y);
 auto&cells=bank.rect[30];
 for(int i=0;i<heroSlots;i++){
  int x=cells.x+i%2*40,y=cells.y+i/2*30;
  if(!(g.mixAge&&i==g.selection))inventoryIcon(p,w.bag[i],x,y);
  if(g.page==Screen::Combine&&g.selection==i&&!g.mixAge)p.image(13,x,y,120,0,40,30);
  bool focus=g.page==Screen::Box?!g.fromBox&&i==g.bagCursor:
       (g.page==Screen::Inventory||g.page==Screen::Combine)&&g.headerButton<0&&g.cursor==i;
  if(focus&&!g.mixAge){
   if(g.page==Screen::Combine)p.image(12,x,y,160,0,40,30);
   else p.image(13,x,y,120,0,40,30);
  }
 }
}
static void vitalFrame(classic::Painter&p,Game&g){
 using namespace classic;
 int hp=g.h().hp;
 int cond=hp>100?0:hp>40?1:hp>20?2:3;
 p.sprite(1,0,128);p.sprite(1,1,128);p.sprite(3,2);
 p.sprite(11,18+cond);
 auto&e=bank.ecg[cond];
 int pos=g.healAge?(g.healAge-1)*3-32:((g.menuClock+32)%113)-32;
 int length=g.healAge?28:32;
 for(int i=0;i<length;i++){
  int col=pos+i;
  if(col<0||col>=74)continue;
  int bottom=g.healAge?2:hp?e.wave[col][0]:15,dy=g.healAge?27:hp?e.wave[col][1]:0;
  U color=0xff000000;
  for(int n=0;n<3;n++)color|=U(max(0,int(e.rgb[n])-int(e.delta[n])*(length-1-i)))<<(16-n*8);
  p.block(75+col,37+bottom+min(0,dy),1,abs(dy)+1,color);
 }
}
void archivePanel(Canvas&c,Game&g){
 using namespace classic;
 Painter p(c.g);
 p.block(0,0,320,240,0xff080808);
 itemsFrame(p,g);vitalFrame(p,g);
 p.panel(8,80,208,112);p.block(12,84,200,104,0xff080808);p.panel(8,192,208,32);
 bool second=g.fileCell>=15;
 for(int i=0;i<15;i++){
  int cell=i+(second?15:0),t=g.fileItem(cell)?g.fileNumber(cell):31;
  int x=(second?40:16)+(i%5)*32,y=88+(i/5)*32;
  p.image(20,x,y,t%4*32,t/4*32,32,32);
  if(g.fileCell==cell)p.image(13,x,y,200,0,32,32);
 }
 p.image(12,second?26:186,130,second?28:42,0,12,12);
 if(g.fileItem(g.fileCell))p.message(bank.item[g.fileNumber(g.fileCell)+133],14,200);
}
static void yesNo(classic::Painter&p,bool no,int x=136,int y=205){
 int cx=x;for(int code:{53,65,79})cx+=p.letter(code,cx,y);
 cx=x+48;for(int code:{42,75})cx+=p.letter(code,cx,y);
 p.letter(2,x-8+48*no,y);
}
static void itemPicture(classic::Painter&p,int id,int dx=0){
 p.panel(8+dx,80,208,88);
 if(id>=1&&id<134)p.image(2000+id,55+dx,88);
}
static void showCommands(classic::Painter&p,Game&g,const Item&selected){
 int count=items[selected.id].attr&0x10?4:3;
 int shift[4]{};
 for(int i=0;i<count;++i)shift[i]=24*clamp(3+i-g.commandAge,0,3);
 auto state=p.g.Save();
 p.g.SetClip(Gdiplus::Rect(p.offset,0,220*3,240*3));
 for(int i=0;i<4;i++)p.sprite(1,(count==4?35:39)+i,128,shift[0]);
 for(int i=0;i<count;++i){
  int dx=shift[i];
  p.sprite(1,43+i,128,dx);
  for(int j=0;j<2;++j){
   auto&r=classic::bank.rect[54+i*4+(g.command==i?2:0)+j];
   p.image(1,r.x+dx,r.y,r.u+128,r.v,8,8,r.w,r.h);
  }
  int label=i==0?(selected.weapon()?47:48):i==1?49:i==2?51:selected.id==14?53:52;
  p.sprite(10,label,0,dx);
 }
 p.g.Restore(state);
}
void inventory(Canvas&c,Game&g){
 using namespace classic;Painter p(c.g);
 p.block(0,0,320,240,0xff080808);
 itemsFrame(p,g);vitalFrame(p,g);p.panel(8,168,208,56);
 const auto&a=g.w.bag[g.cursor];
 if(g.examining){
  itemPicture(p,a.id,(g.examineAge-12)*18);
  if(g.examineAge==12&&a.id<134)p.message(bank.sys[a.id+16],14,173,0,a.id,g.promptPage);
  return;
 }
 if(g.command>=0)showCommands(p,g,g.page==Screen::Combine?g.w.bag[g.selection]:a);
 if(g.mixAge){
  int dx=((g.cursor&1)-(g.selection&1))*40,dy=(g.cursor/2-g.selection/2)*30;
  auto&r=bank.rect[30];inventoryIcon(p,g.w.bag[g.selection],
    r.x+40*(g.selection&1)+dx*g.mixAge/5,r.y+30*(g.selection/2)+dy*g.mixAge/5);
 }
 if(g.menuPrompt>=0){
  p.message(bank.sys[g.menuPrompt],14,173,0,a.id,g.promptPage);
  if(g.menuPrompt==13)yesNo(p,g.choiceNo);
 }else if(g.headerButton<0&&(g.command<0||g.page==Screen::Combine)&&a.id){
  if(a.id<194)p.message(bank.item[a.id],14,173);else caption(c,a.title(),14,174,196,28);
 }
}
void inspectPickup(Canvas&c,Game&g){
 using namespace classic;Painter p(c.g);
 auto&t=dataSet.triggers.at(g.picked);int id=t.item;
 if(id==164||fieldDocument(id)){
  if(id==164){
   int x=34;for(int index:{37,80,58,79,0,80,68,65,0})x+=p.letter(index,x,188);
   x+=p.message(bank.item[164],x,188,1);p.letter(1,x,188);
  }else{
   p.panel(8,168,208,56);p.message(bank.sys[0],14,173,0,id);yesNo(p,g.choiceNo);
  }
  return;
 }
 p.block(0,0,320,240,0xff080808);itemsFrame(p,g);vitalFrame(p,g);
 p.panel(8,168,208,56);itemPicture(p,id);
 int phase=g.pickupStage;
 if(g.pickupSlot<0)p.message(bank.sys[1],14,173);
 else if(!phase){p.message(bank.sys[0],14,173,0,id);yesNo(p,g.choiceNo);}
 else if(phase<=10&&id<134){
  int x=111+((g.pickupSlot&1)*40+244-111)*phase/10;
  int y=124+((g.pickupSlot/2)*30+81-124)*phase/10;
  int w=56-3*phase,h=36-2*phase;
  p.image(2000+id,x-w,y-h,0,0,112,72,2*w,2*h);
 }else if(phase==11)p.message(bank.sys[6],14,173,0,id);
}
static int statusText(classic::Painter&p,const string&s,int x,int y,int color=0){
 for(char ch:s){
  int code=ch>='A'&&ch<='Z'?ch-'A'+29:ch>='a'&&ch<='z'?ch-'a'+61:
           ch>='0'&&ch<='9'?ch-'0'+12:ch=='/'?56:ch=='.'?1:ch=='?'?27:ch=='-'?59:0;
  x+=p.letter(code,x,y,color);
 }
 return x;
}
void boxes(Canvas&c,Game&g){
 using namespace classic;
 Painter p(c.g);
 p.block(0,0,320,240,0xff080808);
 // SLUS Box_frame_spr and Box_inv_frame_spr. The centre of the
 // five-row carousel corresponds to the selected storage slot.
 p.image(21,24,16,32,64,96,32);
 p.image(21,112,16,32,96,88,32);
 p.image(21,8,16,0,0,16,152);
 p.image(21,200,16,16,0,16,152);
 p.image(21,216,16,32,0,96,64);
 p.block(16,48,184,120,0xff101020);
 for(int j=-2;j<=2;++j){
  int slot=(g.cursor+j+boxSlots)%boxSlots,y=96+j*24;
  auto a=g.w.boxes[g.box][slot];
  if(!j){
   p.block(16,y,184,24,g.fromBox?0xff34151c:0xff080808);
   p.block(16,y,184,1,0xff61302a);p.block(16,y+23,184,1,0xff61302a);
  }
  if(a.id>=0&&a.id<194)p.message(bank.item[a.id?a.id:171],20,y+5,a.id?0:3);
  else caption(c,a.title(),20,y+5,142,24);
  p.image(a.id>=0&&a.id<134?100+a.id:100,165,y,0,0,40,30,29,24);
  if(a.id&&(a.infinite()||(items[a.id].attr&3))){
   int x=166,color=12+((items[a.id].attr>>2)&3);
   auto digit=[&](int n){p.image(color,x,y+13,4+n*8,19,8,11,7,10);x+=7;};
   if(a.infinite()){digit(11);digit(12);}
   else{
    for(char ch:to_string(a.n))digit(ch-'0');
    if((items[a.id].attr&3)==2)digit(10);
   }
  }
 }
 p.image(1,216,80,224,72,8,136);p.image(1,304,72,232,64,8,144);
 p.block(216,208,96,16,0xff080808);
 for(int i=8;i<15;i++)p.sprite(1,i,128);
 inventoryIcon(p,g.w.equipped<0?Item{}:g.w.bag[g.w.equipped],221,24);
 for(int i=0;i<heroSlots;++i){
  int x=224+(i%2)*40,y=66+(i/2)*30;
  inventoryIcon(p,g.w.bag[i],x,y);
  if(!g.fromBox&&i==g.bagCursor)p.image(13,x,y,120,0,40,30);
 }
 auto selected=g.fromBox?g.w.boxes[g.box][g.cursor]:g.w.bag[g.bagCursor];
 p.panel(8,168,208,56);
 if(selected.id>0&&selected.id<194)p.message(bank.item[selected.id],14,173);
 else if(selected.id)caption(c,selected.title(),14,173,196,28);
 // Both compartments are a city rule. Tab changes compartment,
 // left/right changes side, Enter moves, Escape leaves.
 statusText(p,g.box?"Tab  Shared":"Tab  Personal",14,201,g.box?1:0);
 if(g.timer&&!g.message.empty())caption(c,g.message,14,187,190,20);
}
void savePage(Canvas&c,Game&g){
 using namespace classic;
 bank.load(dataDir);
 Painter p(c.g);
 p.image(22,0,0);statusText(p,"Memory card 1",93,20);
 p.block(23,50,275,106,0x522d2d3f);
 int top=clamp(g.slotNo-3,1,11);
 for(int k=0;k<5;k++){
  int slot=top+k,y=55+20*k;
  World old;
  bool loaded=g.saves.read(g.w.order,slot,old);
  if(slot==g.slotNo&&g.page!=Screen::Overwrite)p.letter(2,24,y);
  statusText(p,to_string(slot)+".",slot<10?44:34,y);
  if(loaded){
   const char* name=old.jill.room==0x100?"Warehouse":old.jill.room==Hall?"Police Station":"Uptown";
   statusText(p,name,69,y);
   statusText(p,string(old.saveCount<10?"/ 0":"/ ")+to_string(old.saveCount),216,y);
  }else statusText(p,g.saves.used(g.w.order,slot)?"Damaged data":"No data",69,y);
 }
 if(g.page==Screen::Overwrite){
  statusText(p,"Overwrite?",110,169,1);
  statusText(p,"Yes",139,187);statusText(p,"No",139,205);p.letter(2,126,187+18*g.choiceNo);
 }
}
