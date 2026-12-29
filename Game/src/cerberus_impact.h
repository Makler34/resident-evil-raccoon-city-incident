// IDs within each donor are intentionally distinct. X submits an isolated
// impact to EM20. Normal fire still goes through the weapon cone and ammo.
struct DogImpact {int power[3],count[3],nearLimit,midLimit,wound,death;};
#include "cerberus_records.h"
static constexpr U dogTailMask=(1<<6)|(1<<12)|(1<<13)|(1<<14)|(1<<15)|(1<<16);
static wstring dogHitLabel(bool re3,int index){
 if(index<=0||index>=int(re3?size(dogImpact3):size(dogImpact2)))return L"выкл.";
 const auto&hit=re3?dogImpact3[index]:dogImpact2[index];
 constexpr const wchar_t*kind[]={L"Обычное",L"Дробь",L"Мощное",L"Огонь",L"Кислота",L"Разряд",L"Холод",L"Взрыв"};
 return to_wstring(index)+L" · "+(hit.wound==1?L"Обычное 2":kind[hit.death]);
}
void dogLabHit(Dog&d,int weapon){
 if(d.index<enemyMax||d.waitingSignal||d.entered||d.mode==Canine::Rush||d.mode==Canine::Charge)return;
 auto&e=combatant(d.index);auto&a=practice.actors.at(d.index);
 if(!e.alive()||a.hidden||a.invulnerable||weapon<1||weapon>=(d.re3?size(dogImpact3):size(dogImpact2)))return;
 auto&t=d.re3?dogImpact3[weapon]:dogImpact2[weapon];
 int nearLimit=t.nearLimit,midLimit=t.midLimit;
 if(!d.re3){
  auto&reference=weaponTable(weapon==7||weapon==8?4:3,a.spec().weaponClass());
  nearLimit=reference.nearLimit;midLimit=reference.midLimit;
 }
 int range=int(dist(h().p,e.p));
 // A radial impact is centered on the actor. A directed hit retains
 // the actor's current distance band. No item or ammunition is granted.
 int band=(d.re3&&midLimit==nearLimit)||weapon==1?0:range>midLimit?2:range>nearLimit?1:0;
 if(!t.power[band])return;
 a.invulnerable=t.count[band];
 V point=cast.at(d.index).pose.ready&&d.stamp>=0?d.neckPos:V{e.p.x,e.y-700,e.p.z};
 dogDamage(d.index,t.power[band],point,false,!band,weapon,band);
 note("dog-impact-"+to_string(weapon));
}
void dogBreak(Dog&d,bool tail){
 auto&e=combatant(d.index);
 d.detached=true;d.pieces=dogFragmentMask|(tail?dogTailMask:0u);
 d.fragments={e.p.x,e.y-d.air,e.p.z};d.fragmentYaw=e.yaw;
 d.fragmentPose=cast.at(d.index).pose;d.fragmentPose.show=dogFragmentMask;
 for(int i=0;i<17;i++)if(d.pieces&(1u<<i))d.fragmentPose.polyLevel[i]=0x101040;
 d.blood=18;
}
void dogEffects(Dog&d,Performer&sp){
 if(d.detached)sp.pose.show&=~d.pieces;
 if(d.element==3&&!combatant(d.index).alive())for(int i=0;i<17;++i)sp.pose.polyLevel[i]=0x202020;
 if(d.element==4){
  for(int i=0;i<17;++i)if(i==d.bloodMark||(!combatant(d.index).alive()&&!d.band))sp.pose.polyLevel[i]=0x003f2f;
 }
 if(d.element==5)for(int i=0;i<17;++i)sp.pose.polyLevel[i]=d.elementTime%2?0x3f203f:0xaf78a8;
 if(d.element==6)for(int i:{0,1,2,3,10,11,14}){
  if(combatant(d.index).alive()||i!=2&&i!=3)sp.pose.polyLevel[i]=0xffc880;
 }
 if(d.element)++d.elementTime;
}
void dogBlood(Dog&d,int part,int power=2){
 auto&e=combatant(d.index);auto&sp=cast.at(d.index);
 bloodAtJoint(assets.models.at(sp.token),sp.pose,{e.p.x,e.y-d.air,e.p.z},e.yaw,part,{},0x17d0,power);
 ++d.drops;
}
