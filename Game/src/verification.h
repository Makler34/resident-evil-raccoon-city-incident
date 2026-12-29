#pragma once
void tests(Game& g,View&v){
 ofstream log(outputDir/"test.log");
 auto check=[&](bool ok,const char*name){log<<(ok?"PASS\t":"FAIL\t")<<name<<endl;if(!ok)throw runtime_error(name);};
 int frames=0;
 for(auto&[id,room]:assets.rooms)for(auto&p:room.pics){
  p.decode();if(p.image.size()!=size_t(W*H)||p.depth.size()!=size_t(320*240))throw runtime_error("Frame size");p.release();++frames;
 }
 log<<assets.rooms.size()<<" rooms, "<<frames<<" cameras, "<<assets.models.size()<<" models, "<<assets.actor().library.size()<<" motions\n";
 check(frames==309&&assets.rooms.size()==27,"AC-13 decode all RPD3 cameras");
 check(g.w.jill.room==0x10d&&g.w.jill.hp==200&&g.w.amount(3)==15&&g.w.amount(129)==0,"AC-02 Hard inventory");
 v.render(g);v.screen.bmp(outputDir/"first.bmp");
 Game t=g;Controls c;
 auto ticks=[&](U key,int n){for(int i=0;i<n;++i)t.tick(c.next(key));};
 // Exercise the playable opening, including the intervening zombie grip.
 bool caught=false,escaped=false;
 for(int k=0;k<300;++k){
  ticks(Up|Run,1);
  caught|=t.grabber>=0;
  escaped|=caught&&t.grabber<0&&t.event=="break-free";
  if(escaped&&t.climbable())break;
 }
 check(caught&&escaped&&t.h().hp>0,"AC-06 survive and escape first grip");
 check(t.climbable(),"AC-06 reach first obstacle with movement");
 ticks(Up|Use,1);
 check(t.climb&&!t.descent,"AC-06 start climb");
 for(int k=0;k<95&&t.climb;++k)ticks(Up|Run,1);
 check(!t.climb&&t.event=="on-container"&&t.h().y<t.climbGround,"AC-06 stand on obstacle");
 for(int k=0;k<80&&!t.climbable();++k)ticks(Up|Run,1);
 ticks(Up|Use,1);
 check(t.climb&&t.descent,"AC-06 start descent");
 for(int k=0;k<100&&!t.scene();++k)ticks(Up|Run,1);
 check(t.story==Story::Alley,"AC-06 descent reaches escape scene");
 // Skip the alley and the warehouse introductions on separate button edges.
 ticks(0,1);ticks(Cancel,1);ticks(0,1);
 for(int k=0;k<240&&t.h().room!=0x101;++k)ticks(0,1);
 if(t.story==Story::Dario){ticks(Cancel,1);ticks(0,1);}
 check(t.h().room==0x101&&!t.scene(),"AC-06 trigger R101 via climb");
 v.render(t);v.screen.bmp(outputDir/"warehouse.bmp");
}