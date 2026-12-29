// Debug room selector. The thumbnail reads the packaged camera image
// without decoding a live room, scheduling an event or changing the map.
static wstring travelCode(int id){
 auto p=location(id);
 return Details::decode(p.id);
}
void travelBadge(Canvas&c,Game&g){
 if(g.travel.browser||g.practice.browser||g.fade)return;
 c.block(20,18,440,36,0xd8091214);
 c.label(L"F3   Тест локаций     Backspace   Вернуться",33,23,18,gold,0,418);
}
void travelPanel(Canvas&c,Game&g){
 auto&b=g.travel;
 constexpr U steel=0xff779593,light=0xffd0ded4;
 c.block(0,0,W,H,0x9905090b);c.block(54,39,852,644,0xf8091012);c.rect(53,38,854,646,steel);
 c.label(L"Выбор локации",82,58,29,light,1,388);
 int here=g.h().room;
 c.label(L"Сейчас   "+travelCode(here)+L"   "+location(here).name,423,68,17,grey,0,454,2);
 c.line(82,110,878,110,0xff3d5656);
 int count=int(b.rooms.size());
 if(!count){c.label(L"Нет доступных помещений",84,146,21,grey);return;}
 int index=clamp(b.row,0,count-1),id=b.rooms[index];
 int start=clamp(index-3,0,max(0,count-8));
 c.label(L"Помещения города",82,125,18,grey,1);
 c.label(to_wstring(index+1)+L" / "+to_wstring(count),375,126,18,grey,2,123,2);
 for(int i=start;i<min(start+8,count);++i){
  int room=b.rooms[i];float y=165+(i-start)*44.f;
  bool active=i==index;
  if(active){c.grad(82,y,416,40,0xff71372b,0xff281e1b);c.block(82,y,4,40,0xffdd9b71);}
  c.label(travelCode(room),98,y+9,19,active?gold:grey,2,52);
  c.label(location(room).name,155,y+6,19,active?ivory:light,active?1:0,312);
  if(room==here)c.dot(480,y+20,4,green);
 }
 float bar=346.f*min(8,count)/count;
 c.block(506,166,3,346,0xff253330);
 c.block(506,166+346.f*start/count,3,bar,steel);
 const auto&pics=assets.rooms.at(id).pics;
 int cut=clamp(g.travelPreview(id),0,int(pics.size())-1);
 auto&pic=pics[cut];
 c.label(id==Hall?L"Resident Evil 2":L"Resident Evil 3",538,125,18,grey,1,200);
 c.label(Details::decode(sceneId(id,cut)),696,127,17,grey,2,177,2);
 // The original background is BGRA, not a rescaled frame of the
 // previous scene. The buffer stays resident for the draw only.
 gd::Bitmap roomPicture(320,240,320*4,PixelFormat32bppRGB,const_cast<BYTE*>(pic.raw.data()));
 c.g.DrawImage(&roomPicture,gd::Rect(544,166,320,240),0,0,320,240,gd::UnitPixel);
 c.rect(543,165,322,242,steel);
 c.label(location(id).name,535,423,21,ivory,1,338,1);
 if(b.message.empty()){
  c.label(id==here?L"Вы здесь":g.w.visited[id]?L"Уже посещено":L"Ещё не посещено",534,460,17,green,0,340,1);
 }else c.label(b.message,530,457,16,brick,0,347,1,54);
 c.line(82,529,878,529,0xff3d5656);
 c.label(L"↑ ↓   Выбор         PgUp / PgDn   Страница        Enter   Перейти        Esc   Закрыть",82,546,18,ivory,0,795);
 c.line(82,586,878,586,0xff293a3b);
 c.label(L"Тестовый сеанс сохраняет состояние города между переходами.",82,602,18,grey,0,796);
 c.label(L"Backspace   Завершить тест и вернуться к первому месту отправления",82,633,18,gold,0,800);
}
