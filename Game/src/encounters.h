#pragma once
// Verification only. A slot in memory is neither proof of visibility nor a kill.
// Emit identities on every visit and on each change of state, animation or HP.
struct EncounterLog {
 ofstream out;
 int room=-1,visit=-1;
 struct Stamp{
  int slot,type,variant,model,state,hp,story,source;
  action::Id motion;
  bool operator==(const Stamp&)const=default;
 };
 map<int,Stamp> seen;
 explicit EncounterLog(const fs::path&path):out(path){
  if(!out)throw runtime_error("Cannot record encounter evidence");
  out<<"order\tvisit\ttick\tid\tslot\ttype\tvariant\tmodel\tstate\thp\thero_hp\tstory\tsceneTick\tpose_source\tfamily\tkey\tmove\tframe\tevent\n";
 }
 void sample(Game&g){
  auto&w=g.w;
  if(g.h().room!=room){room=g.h().room;seen.clear();++visit;}
  for(int i=0;i<w.enemyCount;i++){
   const auto&e=w.enemies[i];if(e.room!=room)continue;
   const Performer*p=nullptr;
   if(g.scene()){
    if(g.scripted.contains(e.slot))p=&g.scripted.at(e.slot);
   }else if(g.cast.contains(i))p=&g.cast.at(i);
   Stamp s{e.slot,e.type,enemyData(e).index,enemyModel(e),e.state,e.hp,
    int(g.story),p?(g.scene()?2:1):0,p?p->id:action::Id{}};
   auto it=seen.find(e.pc);
   if(it!=seen.end()&&it->second==s)continue;
   seen[e.pc]=s;
   out<<(w.order?"BA":"AB")<<'\t'<<visit<<'\t'<<g.frame<<"\tR"<<hexId(room)<<'.'<<e.pc
      <<'\t'<<s.slot<<'\t'<<s.type<<'\t'<<s.variant<<'\t'<<s.model<<'\t'<<s.state<<'\t'<<s.hp
      <<'\t'<<g.h().hp<<'\t'<<s.story<<'\t'<<(g.scene()?g.sceneTick:-1)<<'\t'<<s.source
      <<'\t'<<s.motion.family<<'\t'<<s.motion.key<<'\t'<<s.motion.move<<'\t'<<(p?p->frame:-1)<<'\t'<<g.event<<'\n';
  }
  if(!out)throw runtime_error("Incomplete encounter evidence");
 }
};
