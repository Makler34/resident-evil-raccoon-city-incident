#pragma once
#include "motion.h"
#include "item_data.h"

struct Place{const char* id;const wchar_t* name;};
inline Place location(int room){
 switch(room){
  case 0x100:return {"F20",L"Кабинет на складе"};
  case 0x101:return {"F19",L"Склад"};
  case 0x102:case 0x11d:return {"F02",L"Переулок за складом"};
  case 0x103:case 0x11e:return {"F08",L"Торговая улица"};
  case 0x104:case 0x11f:return {"F07",L"Торговые задворки"};
  case 0x105:case 0x120:return {"F12",L"Частный двор"};
  case 0x106:case 0x121:return {"F13",L"Жилая улица"};
  case 0x107:return {"F04",L"Бар «Блэк Джек»"};
  case 0x108:case 0x122:return {"F03",L"Баррикада"};
  case 0x109:case 0x123:return {"F10",L"Развилка с пожаром"};
  case 0x10a:case 0x124:return {"F05",L"Книжная улица"};
  case 0x10b:return {"F15",L"Двор конторы"};
  case 0x10c:return {"F18",L"Кладовая Аптауна"};
  case 0x10d:return {"F01",L"Мусорный тупик"};
  case 0x10e:return {"F09",L"Тёмный переулок"};
  case 0x10f:return {"F06",L"Бутик"};
  case 0x110:case 0x125:return {"A07",L"Двор полицейского участка"};
  case Hall:return {"B10",L"Главный холл"};
  default:throw runtime_error("Unmapped room");
 }
}
inline string sceneId(int room,int cut){
 return string(location(room).id)+"/"+(room==Hall?"":"R")+hexId(room)+"/"+to_string(cut/10)+to_string(cut%10);
}
inline wstring itemName(int id){
 switch(id){
  case 0:return L"—";
  case 1:return L"Нож";
  case 3:case 18:return L"Пистолет";
  case 4:case 19:return L"Дробовик";
  case 21:return L"Патроны 9 мм";
  case 22:return L"Патроны магнума";
  case 23:return L"Патроны 12 калибра";
  case 24:return L"Гранаты";
  case 25:return L"Зажигательные гранаты";
  case 26:return L"Кислотные гранаты";
  case 27:return L"Замораживающие гранаты";
  case 30:return L"Усиленные патроны 9 мм";
  case 31:return L"Усиленные 12 калибра";
  case 32:return L"Спрей первой помощи";
  case 33:return L"Зелёная трава";
  case 34:return L"Синяя трава";
  case 35:return L"Красная трава";
  case 36:case 37:case 38:case 39:case 40:case 41:return L"Смесь трав";
  case 55:return L"Футляр для карточки";
  case 89:return L"Часть A пистолета EAGLE";
  case 56:return L"Карточка S.T.A.R.S.";
  case 65:return L"Бензин для зажигалки";
  case 66:return L"Пустая зажигалка";
  case 67:return L"Зажигалка";
  case 97:case 98:case 99:case 100:case 101:case 102:case 103:case 104:
  case 105:case 106:case 107:case 108:case 109:{
   constexpr const wchar_t* powder[]={L"A",L"B",L"C",L"AA",L"BB",L"AC",L"BC",L"CC",L"AAA",L"AAB",L"ABB",L"BBB",L"CCC"};
   return wstring(L"Порох ")+powder[id-97];
  }
  case 115:return L"Ключ от склада";
  case 129:return L"Чернильная лента";
  case 130:return L"Пороховой пресс";
  case 131:return L"Инструкция A";
  case 132:return L"Инструкция B";
  case 133:return L"Документ со склада";
  case 134:return L"Записка Дарио";
  case 155:return L"Фотография A";
  case 160:return L"Открытка с часовой башней";
  case 164:return L"Карта Аптауна";
  default:return L"Предмет "+to_wstring(id);
 }
}
struct Item {
 int id=0;
 // RCS1 uses the low word for count. Old saves always have a zero high word.
 int n:16=0;
 unsigned flags:16=0;
 bool infinite()const{return (flags&3)==3;}
 bool weapon()const{return id>0&&id<int(size(items))&&items[id].kind==1;}
 bool stack()const{return id>0&&id<int(size(items))&&(items[id].kind==2||items[id].kind==5||items[id].kind==6);}
 bool valid()const{return id>=0&&id<int(size(items))&&n>=0&&n<=250&&(flags==0||(flags==3&&weapon()))&&
     (!id?n==0:items[id].kind&&(weapon()||id==115||id==42||n>0));}
 wstring title()const{return itemName(id)+(id&&id!=1&&(weapon()||stack())?L"   × "+to_wstring(n):L"");}
};
static_assert(sizeof(Item)==8&&is_trivially_copyable_v<Item>);
struct Enemy {
 int room=0,slot=0,type=0,pc=0,key=0;
 int hp=0,startHP=0,state=0,age=0,delay=0,phase=0;
 Pt p{};float yaw=0,y=0;
 // Weapon_at_ck kills at negative life. RCS1 uses state 3 for death and
 // stores a non-negative HP field, so zero remains a valid last hit point.
 bool alive()const{return state!=9&&state!=3&&(hp>0||startHP>0);}
 bool zombie()const{return type>=16&&type<=31;}
 // The two scripted EM1C placements belong to one noncombatant.
 // F2 instances and other rooms retain their normal enemy rules.
 bool streetWoman()const{
  return type==28&&slot==0&&((room==0x103&&pc==2740)||(room==0x102&&pc==180));
 }
 bool hostile()const{return type>=16&&type<=52&&type!=45&&!streetWoman();}
};
constexpr int heroSlots=8,boxSlots=64,enemyMax=112;
struct World {
 Person jill{{13262,-12537},locomotion::rad(1824),0x10d,11,200};
 int order=0,slot=0,elapsed=0,saveCount=0,theme=0;
 U rng=1;
 Item bag[heroSlots]{{3,15},{130,250},{131,1},{132,1}};
 Item boxes[2][boxSlots]{{{1,1}},{}};
 int equipped=0,skill[4]{};
 Byte taken[256]{},opened[256]{},visited[513]{},known[513]{},readFile[256]{},seenDoor[256]{};
 // Reserve the unused last row for Om_flg (original bank 45), keeping
 // saved offsets and RCS1 world size compatible with pre-barrel slots.
 Byte flags[15][256]{},omFlags[256]{};
 int nemesis=0,reward=0;
 int enemyCount=0;
 Enemy enemies[enemyMax]{};
 // Keep cosmetic draws independent of combat and preserve the NEXT
 // choice on load. The old RCS1 payload ends immediately above.
 U themeStream=1;
 U random(){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return rng;}
 bool valid()const{
  auto&h=jill;
  if(!assets.rooms.contains(h.room)||h.cut<0||h.cut>=int(assets.rooms.at(h.room).pics.size())||!isfinite(h.y)||abs(h.y)>32768||!isfinite(h.p.x)||!isfinite(h.p.z)||abs(h.p.x)>32768||abs(h.p.z)>32768||!isfinite(h.yaw)||h.hp<0||h.hp>200)return false;
  if((order&~1)||(theme&~1)||slot<1||slot>15||equipped< -1||equipped>=heroSlots||enemyCount<0||enemyCount>enemyMax||!rng||elapsed<0)return false;
  for(auto a:bag)if(!a.valid())return false;
  for(auto&b:boxes)for(auto a:b)if(!a.valid())return false;
  for(int i=0;i<enemyCount;i++){auto&e=enemies[i];if(!assets.rooms.contains(e.room)||!isfinite(e.p.x)||!isfinite(e.p.z)||!isfinite(e.yaw)||!isfinite(e.y)||e.hp<0||e.hp>5000)return false;}
  return true;
 }
 int find(int id)const{for(int i=0;i<heroSlots;i++)if(bag[i].id==id)return i;return -1;}
 int amount(int id)const{int n=0;for(auto a:bag)if(a.id==id)n+=a.n;return n;}
 static bool insert(Item*slots,int count,Item a){
  if(!a.id||!a.valid())return false;
  if(a.stack())for(int i=0;i<count;i++)if(slots[i].id==a.id&&slots[i].n+a.n<=items[a.id].maxNum){slots[i].n+=a.n;return true;}
  for(int i=0;i<count;i++)if(!slots[i].id){slots[i]=a;return true;}return false;
 }
 bool put(Item a){return insert(bag,heroSlots,a);}
 void erase(int i){if(equipped==i)equipped=-1;bag[i]={};}
 bool remove(int id,int n=1){
  if(n<=0||amount(id)<n)return false;
  for(int j=0;j<heroSlots&&n;j++)if(bag[j].id==id){
   int v=min(n,bag[j].n);bag[j].n-=v;n-=v;if(!bag[j].n)erase(j);
  }
  return true;
 }
 bool transfer(bool take,int box,int i){
  if(box<0||box>1||i<0||i>=(take?boxSlots:heroSlots))return false;
  Item& a=take?boxes[box][i]:bag[i];
  if(box==1&&a.id&&items[a.id].kind==4&&(a.id<97||a.id>109))return false;
  if(!insert(take?bag:boxes[box],take?heroSlots:boxSlots,a))return false;
  if(!take&&i==equipped)equipped=-1;
  a={};return true;
 }
 int compact(int follow){
  int dst=0;
  for(int i=0;i<heroSlots;++i)if(bag[i].id){
   if(i!=dst){bag[dst]=bag[i];bag[i]={};}
   if(equipped==i)equipped=dst;
   if(follow==i)follow=dst;
   ++dst;
  }
  return follow;
 }
 int ammoFor(int id)const{
  for(const auto&r:recipes)if(!r.kind&&r.first==id&&items[id].kind==1)return r.second;
  return 0;
 }
 bool fill(int i,int j,int replacement=0){
  auto&a=bag[i];auto&b=bag[j];
  if(a.id==12&&a.n)return false;
  int loaded=a.infinite()?0:int(a.n);
  int n=min(items[a.id].maxNum-loaded,int(b.n));
  if(n<=0)return false;
  a.n=loaded+n;
  if(replacement)a.id=replacement;
  b.n-=n;if(!b.n)erase(j);
  return true;
 }
 bool loadGun(int gun,int ammo){
  if(gun<0||ammo<0||gun>=heroSlots||ammo>=heroSlots||!bag[ammo].id||
    ammoFor(bag[gun].id)!=bag[ammo].id)return false;
  return fill(gun,ammo);
 }
 bool reload(){return equipped>=0&&!bag[equipped].infinite()&&loadGun(equipped,find(ammoFor(bag[equipped].id)));}
 static int powderGroup(int id){
  for(const auto&v:ammoSkill)if(v.ammo==id)return v.skill;
  return -1;
 }
 bool enhancedChoice(int first,int second)const{
  if(first==second||first<0||second<0||first>=heroSlots||second>=heroSlots)return false;
  int a=bag[first].id,b=bag[second].id;
  for(auto row:recipes)if(row.kind==2&&((a==row.first&&b==row.second)||(a==row.second&&b==row.first))){
   int group=powderGroup(row.id);return group>=0&&group<2&&skill[group]>6;
  }
  return false;
 }
 // Only the two designated slots and the corresponding skill change here.
 // The UI performs the separate close-gap pass after the five-step slide.
 bool combine(int first,int second,bool advanced=false,bool doubleAmmo=false){
  if(first==second||first<0||second<0||first>=heroSlots||second>=heroSlots)return false;
  if(!bag[first].id||!bag[second].id)return false;
  for(auto row:recipes){
   int i=first,j=second;
   if(row.first==bag[j].id&&row.second==bag[i].id)swap(i,j);
   auto&a=bag[i];auto&b=bag[j];if(row.first!=a.id||row.second!=b.id)continue;
   if(row.kind==0)return fill(i,j);
   if(row.kind==1){
    bool infinite=a.infinite();
    a={row.id,row.count};if(infinite&&a.weapon())a.flags=3;
    erase(j);return true;
   }
   if(row.kind==2||row.kind==5){
    bool press=row.kind==2;
    int group=press?powderGroup(row.id):3;
    if(group<0||a.n<=0)return false;
    int xp=skill[group];
    bool special=group<2&&xp>6&&advanced;
    if(special!=(row.id==30||row.id==31))continue;
    int k=group*5;while(k%5<4&&ammoRates[k].limit<xp)++k;
    int rate=ammoRates[k].bonus;
    if(special)rate=max(1,rate-2);
    int made=row.count+(row.count*rate+(press?5:0))/10;
    if(doubleAmmo)made*=2;
    int consume=press?1:min(6,int(a.n));
    if(!press)made=made*consume/6;
    if(made<1||made>items[row.id].maxNum)return false;
    a.n-=consume;
    if(a.n)b={row.id,made};
    else{erase(first);bag[second]={row.id,made};}
    skill[group]=(xp+1)&255;return true;
   }
   if(row.kind==3||row.kind==4){
    if(!a.n)return fill(i,j,row.id);
    if(row.kind==3&&!a.infinite())return false;
    int old=row.kind==3?ammoFor(a.id):row.count;
    auto loaded=int(a.n);a.id=row.id;a.n=b.n;b={old,loaded};return true;
   }
   if(row.kind==6){
    a.flags=3;if(a.id==12)a.id=20;erase(j);return true;
   }
  }
  return false;
 }
};
static_assert(is_trivially_copyable_v<World>);
constexpr U legacyWorldSize=offsetof(World,themeStream);
static_assert(legacyWorldSize+sizeof(U)==sizeof(World));
struct SaveHeader {
 U magic,version,payloadSize,checksum,order,slot,room,cut,hp,ribbons,timeTicks,saveCount;
};
static_assert(sizeof(SaveHeader)==48);
U digest(Bytes b){U s=2166136261u;for(Byte v:b)s=(s^v)*16777619;return s;}
template<class T> U digestOf(const T&obj){return digest(Bytes((const Byte*)&obj,sizeof(T)));}
struct Saves {
 fs::path directory;
 fs::path path(int order,int slot)const{
  string n=(slot<10?"0":"")+to_string(slot)+".sav";return directory/(order?"BA":"AB")/n;
 }
 SaveHeader header(const World&w,U bytes=sizeof(World))const{
  return {0x31534352,1,bytes,digest(Bytes((const Byte*)&w,bytes)),U(w.order),U(w.slot),U(w.jill.room),U(w.jill.cut),U(w.jill.hp),U(w.amount(129)),U(w.elapsed),U(w.saveCount)};
 }
 bool read(int order,int number,World&target)const{
  if(number<1||number>15||unsigned(order)>1)return false;
  World temp;SaveHeader h{};
  ifstream f(path(order,number),ios::binary);
  if(!f.read((char*)&h,sizeof(h))||(h.payloadSize!=sizeof(temp)&&h.payloadSize!=legacyWorldSize))return false;
  if(!f.read((char*)&temp,h.payloadSize)||f.peek()!=EOF)return false;
  if(h.checksum!=digest(Bytes((const Byte*)&temp,h.payloadSize)))return false;
  if(!temp.valid()||temp.order!=order||temp.slot!=number)return false;
  auto check=header(temp,h.payloadSize);if(memcmp(&h,&check,sizeof(h)))return false;
  // Older saves contain the current track but no independent stream.
  // Seed the missing state only for legacy payloads. Loading never draws.
  if(h.payloadSize==legacyWorldSize)temp.themeStream=temp.rng;
  target=temp;return true;
 }
 bool used(int order,int slot)const{error_code ec;return fs::exists(path(order,slot),ec);}
 bool write(World&w,int slot,bool overwrite){
  if(slot<1||slot>15||w.amount(129)<1||directory.empty())return false;
  auto dest=path(w.order,slot);error_code ec;fs::create_directories(dest.parent_path(),ec);if(ec)return false;
  if(!overwrite&&used(w.order,slot))return false;
  World temp=w;if(!temp.remove(129))return false;
  temp.slot=slot;temp.saveCount++;
  if(!temp.valid())return false;
  auto h=header(temp);
  auto stage=dest;stage+=wstring(L".new.")+to_wstring(GetCurrentProcessId())+L"."+to_wstring(GetTickCount64());
  HANDLE out=CreateFileW(stage.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL|FILE_FLAG_WRITE_THROUGH,nullptr);
  if(out==INVALID_HANDLE_VALUE)return false;
  DWORD n=0;
  bool ok=WriteFile(out,&h,sizeof(h),&n,nullptr)&&n==sizeof(h)&&WriteFile(out,&temp,sizeof(temp),&n,nullptr)&&n==sizeof(temp)&&FlushFileBuffers(out);
  CloseHandle(out);
  if(!ok||!MoveFileExW(stage.c_str(),dest.c_str(),MOVEFILE_WRITE_THROUGH|(overwrite?MOVEFILE_REPLACE_EXISTING:0))){
   DeleteFileW(stage.c_str());return false;
  }
  w=temp;return true;
 }
};