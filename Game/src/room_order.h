#pragma once
// RE3 Ot_get_pos and Psp_trans use two levels of ordering. Main OT is
// drawn last. Each additional OT is behind the preceding one, regardless
// of projected distance. A background sprite has a 10-bit slot *and* a bank.
namespace room_order {
 constexpr float stride=131072.f;
 struct Region {
  int room,cut,bank;
  int p[8];
  bool contains(int x,int z)const{
   // Hit_ck_box is inclusive. Imported rectangles use the same clockwise
   // order as Hit_ck_point4, so the four edge tests include corners too.
   for(int i=0;i<8;i+=2){
    int j=(i+2)%8;
    if(int64_t(p[j]-p[i])*(z-p[i+1])>int64_t(p[j+1]-p[i+1])*(x-p[i]))return false;
   }
   return true;
  }
 };
 inline constexpr Region regions[]={
 #include "room_order.inc"
 };
 inline float bias(int room,int cut,V pos){
  for(const auto&r:regions)if(r.room==room&&r.cut==cut&&r.contains(int(pos.x),int(pos.z)))
   return float(r.bank)*stride;
  return 0;
 }
 inline float mask(int otz){return (otz>>10)*stride+float((otz&1023)*32);}
}
