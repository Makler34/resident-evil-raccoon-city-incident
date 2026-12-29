// status.c 5422..5440, mojidisp.c Mess_print with proportional spacing.
void drawMapNames(classic::Painter&p,Game&g){
 static constexpr int order[]={0,5,1,2,6,3,4,7,8,9}; // Map_area_list and three message IDs
 auto text=[&](int row,int x,int y,int col=0){
  for(int code:classic::bank.area[order[row]]){
   if(code==254)break;
   x+=p.letter(code,x,y,col);
  }
 };
 text(7,104,52);
 if(g.mapBlink<63)text(8,71,76+16*g.mapAreaRow);
 for(int i=0;i<7;++i){
  bool known=g.mapAreaKnown(i);
  text(known?i:9,85,76+16*i,known?0:3);
 }
}
// Map_room_conv and St_map_draw. The alias lookup and cursor limits are
// shared with input. Keep the two integer divisions of the PS1 renderer.
void drawMap(Canvas&c,Game&g){
 using namespace classic;
 bank.load(dataDir);
 Painter p(c.g);
 auto&j=g.h();auto&w=g.w;
 bool police=g.mapArea==1,here=g.currentMapArea()==g.mapArea;
 bool house=police&&(j.room==Hall||(!here&&w.visited[Hall]));
 int current=here?g.mapRoom(j.room):-1;
 int legend=police?41:40;
 auto [px,py]=g.mapAnchor();
 int cx=house?160:police?315:360,cy=house?120:police?226:240;
 auto [dx,dy]=g.mapOffset();
 if(house&&here){dx=cx-px;dy=cy-py;}
 int zoom=g.mapZoom,panX=dx+g.mapDx,panY=dy+g.mapDy;
 auto pan=[&](int a){return g.mapOverview?a-a*(100-zoom)/50:a*(zoom-50)/50;};
 auto x=[&](int v){return 160+pan(panX)+(v-cx)*zoom/100;};
 auto y=[&](int v){return 120+pan(panY)+(v-cy)*zoom/100;};
 p.block(0,0,320,240,0xff080808);
 for(int i=1;i<20;i++)p.block(x(cx-320+32*i),y(cy-224),1,y(cy+224)-y(cy-224)+1,0xff202020);
 for(int i=1;i<14;i++)p.block(x(cx-320),y(cy-224+32*i),x(cx+320)-x(cx-320)+1,1,0xff202020);
 // In the source the two lines are below the room polygons and stay
 // visible at overview scale. The pulse uses the status screen clock.
 if(!police){
  int pulse=31-abs(g.menuClock%62-31);
  U cross=0x80000000u|U(80+pulse)<<16|U(64+pulse)<<8|U(pulse);
  p.block(0,120,320,1,cross);p.block(160,0,1,240,cross);
 }
 const bool mapped=!police&&g.townMap(),low=current==0x101&&j.y>-5400;
 auto flag=[&](int spec){
  int bit=spec&255;
  switch((spec>>8)&15){
   // sce_at.c identifies door keys by the low six bits. doors.tsv
   // and the save format retain Key_id, including its high mode bits.
   case 0:
    for(int key=bit;key<256;key+=64)if(w.opened[key])return true;
    return false;
   case 1:return bool(w.flags[3][bit]);
   case 2:return bool(w.flags[5][bit]);
   case 3:return bool(w.flags[6][bit]);
  }
  return false;
 };
 auto visible=[&](const Tile&t){
  int room=t.room,i=t.index;
  if(police)return room==(house?Hall:0x110);
  if(room==Hall||room==0x110)return false;
  if(room>=0x1000){
   if(room==0x1010)return mapped||g.visitedMapRoom(0x110);
   if(!mapped)return false;
   if(room==0x101b)return i!=0;
   if(room==0x102f)return i==0;
   return true;
  }
  if(room!=current&&!g.visitedMapRoom(room)&&!mapped)return false;
  if(t.door){
   if(!g.visitedMapRoom(room)&&room!=current)return false;
   if(t.seal>=0&&(flag(t.seal)||(!mapped&&(t.seal&0x1000))))return false;
   if(low&&i==0&&(room==0x100||room==0x101))return false;
   if(room==0x10d&&current!=room)return false;
   if(room==0x107&&current!=room&&!w.taken[12])return false;
   return true;
  }
  if(!mapped&&t.hide>=0&&!flag(t.hide))return false;
  if(room==0x100&&(i==1||(i==0&&low)))return false;
  if(room==0x101&&low!=(i==0))return false;
  if(room==0x10d&&current==room&&i==1)return false;
  if(room==0x104&&((current==room||w.taken[59])?i>=2:i==1))return false;
  if(room==0x107&&((current==room||w.taken[12])?i>0:i==0))return false;
  return true;
 };
 for(int layer:{0,1})for(auto it=bank.pieces.rbegin();it!=bank.pieces.rend();++it){
  const Tile&t=*it;
  if(t.door!=layer||!visible(t))continue;
  const auto&s=bank.sprites.at(t.key);
  int room=t.room;
  bool unvisited=room>=0x1000?room<0x1030:(room!=current&&!g.visitedMapRoom(room))||(t.hide>=0&&!flag(t.hide));
  int variant=house?0:t.door?int(t.mark>=0&&!flag(t.mark)):unvisited?2:int(room==current);
  p.image(t.key+variant,x(t.x),y(t.y),0,0,s.w,s.h,max(1,x(t.x+s.w)-x(t.x)),max(1,y(t.y+s.h)-y(t.y)));
 }
 if(here){
  int u=((locomotion::angle(j.yaw)+256)>>6)&56;
  p.image(43,x(px)-4,y(py)-4,u,0,8,8);
 }
 if(!police&&zoom==100&&!g.mapOverview){
  int d=(g.menuClock/32)&1;
  p.image(12,154,26-d,0,0,13,12);
  p.image(12,154,202+d,14,0,13,12);
  p.image(12,25-d,115,28,0,13,12);
  p.image(12,281+d,115,42,0,13,12);
 }
 p.image(legend,280,16,0,0,26,40);
 p.image(legend,16,16,32,0,144,16);
 p.image(legend,176,16,176,0,38,16);
 if(zoom==100||zoom==50){
  int u=zoom==50?104:32;
  p.image(legend,180,208,u,16,72,15);
  p.image(legend,252,214,u,31,68,9);
 }
 if(g.mapWindow){
  int t=g.mapWindow;
  p.block(61,120-t*8,200,t*16,0xbf000000);
  if(t==10&&!g.mapClosing){
   drawMapNames(p,g);
  }
 }
 if(g.mapFade)p.block(0,0,320,240,U(255*(8-abs(8-g.mapFade))/8)<<24);
}
