// A separate camera draws the actual selected EMD at the simulation time.
// It neither edits the room camera nor advances the actor being inspected.
unique_ptr<Surface> turntable;
void previewActor(Canvas&c,int token,action::Id id,int tick){
 if(!turntable)turntable=make_unique<Surface>();
 auto&out=*turntable;const auto&m=assets.models.at(token);
 Performer actor;actor.token=token;
 actor.set(m,id,(tick/2)%action::find(id).count(),0,{},0,0);
 auto&s=lab::catalogue.get(token);
 lab::rotor(actor.pose,s,tick);
 V lo,hi;
 // Tall figures face forward. Give long-bodied enemies enough lateral
 // projection for their head, torso and tail to be distinguishable.
 float yaw=pi*.50f+max(0,tick-30)*.013f;
 auto&memo=lab::catalogue.banks.at(token);
 if(!memo.extent){
  lab::bounds(m,actor.pose,0,lo,hi);auto d=hi-lo;
  memo.extent=(d.x>1.7f*d.y&&d.x>1.45f*d.z)?1.f:-1.f;
 }
 if(memo.extent>0)yaw-=pi*.35f;
 lab::bounds(m,actor.pose,yaw,lo,hi);
 V centre=(lo+hi)*.5f;float range=max({hi.x-lo.x,hi.y-lo.y,hi.z-lo.z,400.f});
 Pic camera;camera.focus=500;camera.forward=unit({0,.12f,1});camera.right={1,0,0};
 camera.down=cross(camera.forward,camera.right);camera.eye=centre-camera.forward*(range*2.85f);
 out.cam=&camera;
 fill(out.z.begin(),out.z.end(),1e9f);
 for(int y=0;y<H;++y)fill_n(out.pixels.begin()+y*W,W,mix(0xff081214,0xff293735,180*y/H));
 out.drawModel(m,{},yaw,0,0,{1,1,1},1,&actor.pose,nullptr,nullptr,s.ai==32);
 gd::Bitmap bmp(W,H,W*4,PixelFormat32bppRGB,reinterpret_cast<BYTE*>(out.pixels.data()));
 c.g.SetInterpolationMode(gd::InterpolationModeHighQualityBilinear);
 c.g.DrawImage(&bmp,gd::Rect(544,174,320,290),80,0,800,720,gd::UnitPixel);
 out.cam=nullptr;
}
// Key by source game and original EM, independent of the model suffix.
static const wchar_t* enemyNameRu(const lab::Spec&s){
 switch(s.game*256+s.em){
  case 0x210:return L"Зомби-полицейский";
  case 0x211:return L"Брэд (зомби)";
  case 0x212:return L"Зомби-мужчина";
  case 0x213:return L"Зомби-женщина";
  case 0x215:return L"Зомби-подопытный";
  case 0x216:return L"Зомби-учёный";
  case 0x217:return L"Обнажённый зомби";
  case 0x218:return L"Зомби-горожанин";
  case 0x21E:return L"Зомби-горожанин";
  case 0x21F:return L"Зомби-горожанин";
  case 0x220:return L"Цербер";
  case 0x221:return L"Ворона";
  case 0x222:return L"Лизун";
  case 0x224:return L"Мутировавший лизун";
  case 0x225:return L"Гигантский паук";
  case 0x226:return L"Паучок";
  case 0x227:return L"Эмбрион G";
  case 0x228:return L"Взрослая особь G";
  case 0x229:return L"Таракан";
  case 0x22A:return L"Тиран (Мистер Икс)";
  case 0x22B:return L"Супертиран";
  case 0x22E:return L"Плющ";
  case 0x230:return L"Уильям Биркин G1";
  case 0x231:return L"Уильям Биркин G2";
  case 0x233:return L"Уильям Биркин G3";
  case 0x234:return L"Уильям Биркин G4";
  case 0x239:return L"Ядовитый плющ";
  case 0x23A:return L"Гигантская моль";
  case 0x23B:return L"Опарыш";
  case 0x24A:return L"Марвин (зомби)";
  case 0x310:return L"Зомби-мужчина";
  case 0x311:return L"Зомби-женщина";
  case 0x312:return L"Тучный зомби";
  case 0x313:return L"Зомби-женщина";
  case 0x314:return L"Зомби-полицейский";
  case 0x315:return L"Зомби-мужчина";
  case 0x316:return L"Зомби-мужчина";
  case 0x317:return L"Зомби-мужчина";
  case 0x318:return L"Обнажённый зомби";
  case 0x319:return L"Зомби-мужчина";
  case 0x31A:return L"Зомби-мужчина";
  case 0x31B:return L"Зомби-учёный";
  case 0x31C:return L"Зомби-женщина";
  case 0x31D:return L"Зомби-полицейский";
  case 0x31E:return L"Зомби-мужчина";
  case 0x31F:return L"Зомби-мужчина";
  case 0x320:return L"Цербер";
  case 0x321:return L"Ворона";
  case 0x322:return L"Охотник Бета";
  case 0x323:return L"Дрейн Деймос";
  case 0x324:return L"Охотник Гамма";
  case 0x325:return L"Гигантский паук";
  case 0x326:return L"Паучок";
  case 0x327:return L"Личинка";
  case 0x328:return L"Мозгосос";
  case 0x32F:return L"Марвин (зомби)";
  case 0x332:return L"Скользящий червь";
  case 0x334:return L"Немезис I";
  case 0x335:return L"Немезис I со щупальцем";
  case 0x336:return L"Немезис II";
  default:return s.name.c_str();
 }
}
void practicePanel(Canvas&c,Game&g){
 auto&b=g.practice;
 constexpr U steel=0xff779593,bright=0xffd0ded4;
 c.block(0,0,W,H,0x9905090b);c.block(54,39,852,644,0xf4091012);c.rect(53,38,854,646,steel);
 c.label(L"Выбор противника",83,57,27,bright,1);
 auto room=sceneId(g.h().room,g.h().cut);
 c.label(L"Комната  "+wstring(room.begin(),room.end()),430,61,19,grey,0,444,2);
 for(int tab=0;tab<3;tab++){
  float x=82+267.f*tab;bool active=b.tab==tab;
  c.block(x,111,261,40,active?0xff355653:0xff162322);
  c.label(tab==0?L"Resident Evil 3":tab==1?L"Resident Evil 2":L"В комнате   "+to_wstring(b.actors.size()),
    x+6,117,19,active?ivory:grey,active?1:0,249,1);
  if(active)c.block(x,149,261,2,gold);
 }
 int n=b.count(),start=clamp(b.row()-3,0,max(0,n-8));
 if(!n)c.label(b.tab==2?L"В этой комнате нет тестовых противников.":L"Модели недоступны.",96,204,21,grey);
 for(int i=start;i<min(start+8,n);++i){
  auto&spec=lab::catalogue.get(b.at(i));float y=174+(i-start)*42.f;
  bool active=b.row()==i;
  if(active){c.grad(82,y,433,39,0xff71372b,0xff281e1b);c.block(82,y,4,39,0xffdd9b71);}
  wstring line=enemyNameRu(spec);
  if(b.tab==2){
   auto&a=b.actors.at(b.instance(i));line=L"#"+to_wstring(a.body.slot-enemyMax+1)+L"   "+line;
   c.label(a.body.alive()?to_wstring(a.body.hp)+L" HP":L"Погиб",412,y+7,15,a.body.alive()?green:brick,2,96,2);
  }else{
   auto code=hexId(spec.em,2);
   c.label(L"EM "+wstring(code.begin(),code.end()),410,y+8,17,active?gold:grey,2,94,2);
  }
  c.label(line,98,y,17,active?ivory:bright,0,317);
  c.label(spec.name+L"   /   Resident Evil "+to_wstring(spec.game),98,y+20,14,grey,0,408);
 }
 if(b.preview>=0){
  auto&bank=lab::catalogue.banks.at(b.preview);
  auto motion=bank.movements.at(b.motion);
  previewActor(c,b.preview,motion,b.clock);c.rect(543,173,322,292,steel);
  bool dog=lab::catalogue.get(b.preview).ai==0x20;
  if(dog&&g.dogLab.panel){
   auto&s=g.dogLab;
   c.block(544,174,320,290,0xf40c1519);
   auto line=[&](int i,wstring text,U ink){c.label(text,555,184+30.f*i,17,ink,0,300,0);};
   line(0,L"ОПЫТ F2     Shift  •  назад",gold);
   line(1,wstring(L"V    ")+g.dogCases[s.variant],ivory);
   line(2,wstring(L"H    ")+g.dogAvatars[s.hero],ivory);
   line(3,wstring(L"N    ")+g.dogPartners[s.buddy],ivory);
   line(4,L"B    Попадание   "+g.dogHitLabel(b.preview>=3000000,s.weapon),ivory);
   line(5,wstring(L"K    ")+(b.preview>=3000000?g.dogBanks[s.bank]:L"Банк RE2"),ivory);
   line(6,L"После добавления и выхода",green);
   line(7,L"G   Сигнал      X   Попадание",grey);
   line(8,L"N   Вторая цель вкл. / выкл.",grey);
  }
  if(dog)c.label(g.dogLab.panel?L"L   Вернуть модель":L"F / R   Движение     L   Условия",536,475,18,grey,0,332,1);
  else c.label(L"F / R   Движение   "+to_wstring(b.motion+1)+L" / "+to_wstring(bank.movements.size()),536,475,18,grey,0,332,1);
 }
 c.line(82,514,879,514,0xff324341);
 c.label(n?to_wstring(b.row()+1)+L" / "+to_wstring(n):L"—",92,526,17,grey,2,115);
 c.label(b.message.empty()?L"Стрелки   Выбор     PgUp / PgDn   Страница":b.message,183,523,19,gold,0,694,2);
 c.label(L"Enter   Добавить       Del   Удалить из комнаты       F2 / Esc   Продолжить",82,570,19,ivory);
 c.line(82,612,879,612,0xff324341);
 c.label(L"Backspace   Вернуть комнату",82,630,18,green);
 c.label(L"C   Цербер",395,630,18,ivory);
 if(b.preview>=0&&lab::catalogue.get(b.preview).ai==0x20)
  c.label(wstring(L"T   Старт • ")+g.dogStarts[g.dogStart].title,516,630,18,gold,0,363,2);
}
