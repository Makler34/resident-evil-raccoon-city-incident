// Both triangles of a GT4 have the same centre and rotation. Exploding
// the already triangulated mesh about its origin loses the silhouette.
struct Debris{
 struct Part{int vertices,x,y,z;};
 int distance[30];
 map<int,vector<Part>> pieces;
 Debris(){
  ifstream f(dataDir/"barrel_parts.tsv");
  for(int&d:distance)if(!(f>>d))throw runtime_error("SLUS Bomb_tbl");
  int room;Part p;
  while(f>>room>>p.vertices>>p.x>>p.y>>p.z)pieces[room].push_back(p);
  if(!f.eof()||pieces.size()!=2)throw runtime_error("Barrel polygon data");
 }
};
void scatter(const Drum&d,V pos,int age){
 // Om_explosion_set toggles the two parts at age 2. Parts_bomb advances
 // twice except on the first update, then Be_flg is cleared.
 if(age<2||age>=17)return;
 static const Debris data;
 auto&m=assets.objects.at(d.token()+100000);
 auto&b=m.bones.at(0);
 int travel=data.distance[max(1,(age-2)*2)];
 float angle=locomotion::rad((age-2)*128);
 auto spin=locomotion::rotation(1,{angle,angle,0});
 auto place=locomotion::bodyYaw(0,locomotion::rad(d.yaw));
 auto light=lighting::select(*screen.cam,pos);
 size_t index=0;
 for(auto&piece:data.pieces.at(d.room)){
  auto&initial=b.face.at(index);
  auto at=[&](int i){return b.vert.at(initial.t[i].idx).p;};
  bool quad=piece.vertices==4;
  auto center=quad?(at(0)+at(2))*.5f:(at(0)+at(1)+at(2))*(1.f/3);
  V push=V{float(piece.x>>10),float(piece.y>>10),float(piece.z>>10)}*float(travel);
  V normal=V{float(piece.x),float(piece.y),float(piece.z)}*(1.f/4096);
  V color=light.level(place*(spin*normal));
  for(int j=0;j<(quad?2:1);j++){
   auto&face=b.face.at(index++);
   auto vertex=[&](int corner){
    V local=b.vert.at(face.t[corner].idx).p;
    return screen.cam->project(pos+place*(center+push+spin*(local-center)));
   };
   screen.tri(vertex(0),vertex(1),vertex(2),m,face,color,color,color,{1,1,1});
  }
 }
}
