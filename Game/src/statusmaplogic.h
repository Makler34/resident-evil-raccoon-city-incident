// status.c St_map_pos_init, St_map_ctrl, St_map_zoom and St_map_area_select.
// The area list in SLUS-00923 is [0,5,1,2,6,3,4]. Only Uptown and
// Police Station have visitable rooms in this chapter.
int mapArea=0,mapAreaRow=0,mapWindow=0,mapBlink=0,mapRepeat=0,mapFade=0;
bool mapClosing=false;
static int mapRoom(int id){
 // Map_room_alias 800A0430. R122..124 skip the bar, unlike R11D..121.
 if(id==0x125)return 0x110;
 if(id>=0x11d&&id<=0x121)return id-0x1b;
 if(id>=0x122&&id<=0x124)return id-0x1a;
 return id;
}
int currentMapArea()const{
 int id=mapRoom(w.jill.room);
 return int(id==0x110||id==Hall);
}
bool visitedMapRoom(int id)const{
 if(w.visited[id])return true;
 for(int k=0x11d;k<=0x125;++k)if(mapRoom(k)==id&&w.visited[k])return true;
 return false;
}
bool mapAreaKnown(int row)const{
 if(row==currentMapArea())return true;
 if(row==1)return visitedMapRoom(0x110)||w.visited[Hall];
 if(row==0){
  if(townMap())return true;
  for(int id=0x100;id<=0x10f;++id)if(visitedMapRoom(id))return true;
 }
 return false;
}
pair<int,int> mapAnchor()const{
 int id=mapRoom(w.jill.room);
 auto&pieces=classic::bank.pieces;
 auto it=find_if(pieces.begin(),pieces.end(),[&](const classic::Tile&t){return t.room==id;});
 if(it==pieces.end())throw runtime_error("Missing map reference");
 return {it->px+(int(w.jill.p.x)-it->bx)/450,it->py-(int(w.jill.p.z)-it->bz)/450};
}
pair<int,int> mapOffset()const{
 if(currentMapArea()!=mapArea||mapArea==1)return {0,0};
 auto [x,y]=mapAnchor();
 return {360-x,240-y};
}
void resetMapView(){
 classic::bank.load(dataDir);
 mapArea=currentMapArea();mapAreaRow=mapWindow=mapBlink=mapRepeat=mapFade=0;
 mapClosing=false;
}
void mapInput(Input in){
 sound=Silent;
 auto k=in.pressed;
 bool close=k&(Cancel|MapKey|Menu);
 bool areas=k&(Aim|Reload|Page);
 if(mapFade){
  if(--mapFade==8){
   mapArea=mapAreaRow;mapDx=mapDy=0;
   mapOverview=mapArea==0&&currentMapArea()!=0;
   mapZoom=mapOverview?50:100;mapWindow=0;mapClosing=false;
  }
  return;
 }
 if(mapWindow){
  if(mapClosing){if(!--mapWindow)mapClosing=false;return;}
  if(mapWindow<10){++mapWindow;return;}
  mapBlink=(mapBlink+2)%126;
  if(close||areas){mapClosing=true;sound=CancelFX;return;}
  if(k&(OK|Use)){
   if(!mapAreaKnown(mapAreaRow)){sound=ErrorFX;return;}
   mapFade=16;sound=OpenMenu;return;
  }
  int row=int(bool(in.held&Down))-int(bool(in.held&Up));
  if(!row)mapRepeat=0;
  if(row&&((k&(Up|Down))||(++mapRepeat>=15&&mapRepeat%4==0))){
   mapAreaRow=(mapAreaRow+row+7)%7;sound=Click;
  }
  return;
 }
 if(close){
  if(mapItem>=0){
   // The plaque stays in the room. Map ownership is personal (RC-21..25).
   w.readFile[164]=1;w.flags[7][mapItem]=1;
   mapItem=-1;say(itemName(164));note("map-164");
  }
  if(returnSlot>=0&&!(k&Menu)){
   pausePage(Screen::Inventory);cursor=returnSlot;headerButton=returnHeader;
  }else resume();
  returnSlot=-1;sound=CancelFX;return;
 }
 if(mapZoom!=(mapOverview?50:100)){mapZoom+=mapOverview?-10:10;return;}
 if(areas){mapWindow=1;mapBlink=mapRepeat=0;sound=Find;return;}
 if(k&Flip)mapDx=mapDy=0;
 if(k&(Use|OK|Next|Prev)){
  // B10 is the only accessible precinct floor. Keep the chapter's
  // magnification shortcut here as well. Never reveal an unvisited floor.
  mapOverview=!mapOverview;sound=mapOverview?Find:CancelFX;
  mapZoom+=mapOverview?-10:10;return;
 }
 if(mapOverview)return;
 // Held pan changes the map origin without a cursor sound. Keep the
 // on-screen centre within 320/224 of the area origin, not of Jill.
 // St_map_ctrl advances four pixels per 60 Hz refresh, two per Windows tick.
 mapDx+=8*(int(bool(in.held&Left))-int(bool(in.held&Right)));
 mapDy+=8*(int(bool(in.held&Up))-int(bool(in.held&Down)));
 auto [dx,dy]=mapOffset();
 mapDx=clamp(mapDx,-320-dx,320-dx);
 mapDy=clamp(mapDy,-224-dy,224-dy);
}
