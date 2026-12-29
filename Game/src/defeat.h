// The defeat screen is still terminal (Enter/Esc to leave). Its first ticks
// animate the final impact before the panel covers the scene. The script
// cannot resume play and there is no state write or automatic continue.
int defeatAge=-1,defeatFrames=0;
Pt impact{};
float impactYaw=0;
bool falling()const{return page==Screen::GameOver&&defeatAge<defeatFrames;}
void defeatFrame(){
 auto&j=h();
 if(defeatAge<0){
  impact=j.p;impactYaw=j.yaw;
  kick=0;fireAge=-1;aim=0;sound=Death;
  if(grabber>=0){
   auto&e=combatant(grabber);impactYaw=e.yaw;
   j.yaw=wrap(impactYaw+(gripSide?0:pi));
   // The observed front bite holds the first frame during impact and
   // advances two keys in three actor ticks until the fall settles.
   defeatFrames=action::find({2,e.type,gripMove(e.type,25)}).count()+30;
  }else defeatFrames=(action::find({0,-1,1}).count()+1)/2;
 }
 if(defeatAge>=defeatFrames)return;
 if(++defeatAge>=defeatFrames)return;
 action::Id id{0,-1,1};
 int k=2*defeatAge,fade=7;
 if(grabber>=0){
  // Em10_mv08 with Em10_pldie00. Attacker and victim share the
  // impact anchor. The victim's paired track depends on facing.
  auto&e=combatant(grabber);
  action::Id enemy{2,e.type,gripMove(e.type,25)};
  int t=max(0,defeatAge-10);
  int key=t<60?t*2/3:t-20;
  auto offset=locomotion::mulQ(locomotion::bodyYaw(0,impactYaw),action::find(enemy).at(key).travel);
  auto q=locomotion::resolve(0,e.room,e.p,{impact.x+offset.x,impact.z+offset.z},e.y,{},410);
  e.p=q.p;e.y=locomotion::ground(0,e.room,e.p,e.y);
  auto&sp=cast[grabber];sp.token=modelOf(e);
  sp.set(assets.models.at(sp.token),enemy,key,15,e.p,e.yaw,e.room);
  id={3,e.type,13+2*gripSide};k=key;fade=15;
  if(k>=action::find(id).count()){
   k-=action::find(id).count();++id.move;fade=10;
  }
 }
 // pl_die00 (PLD 1) advances 0x200, the paired EMD death 0x100.
 V delta=locomotion::mulQ(locomotion::bodyYaw(0,impactYaw),action::find(id).at(k).travel);
 j.p=locomotion::resolve(0,j.room,j.p,{impact.x+delta.x,impact.z+delta.z},j.y).p;
 j.y=height();
 playerPose.set(assets.actor(),id,k,fade,j.p,j.yaw,j.room,true);
}
