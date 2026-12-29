// Diagnostic binary only. Same game, camera, sound mixer and renderer, no OS window or audio device.
// Buffered timing data, no per-frame I/O. Run only on a test install.
#include "main.cpp"
#include <iostream>
using Wall=std::chrono::steady_clock;
int wmain(int argc,wchar_t**argv){
 if(argc!=5)return 2;
 CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
 Gdiplus::GdiplusStartupInput init;ULONG_PTR token;
 if(Gdiplus::GdiplusStartup(&token,&init,nullptr)!=Gdiplus::Ok)return 4;
 install=fs::absolute(argv[1]);dataDir=install/"data";saveDir=install/"saves";
 outputDir=fs::absolute(argv[3]);fs::create_directories(outputDir);
 hd.init(outputDir/"views.log");assets.load();dataSet.load();hd.skin(0,"PL00/default/0","RE3");
 ifstream f{fs::path(argv[2])};if(!f)return 3;
 ofstream out(outputDir/"frames.tsv");out<<"case\ttick\troom\tphase\tdogs\tstate\tlogic\tmix\tdraw\ttotal\n";
 auto us=[](auto a,auto b){return chrono::duration_cast<chrono::microseconds>(b-a).count();};
 string line;int draw=_wtoi(argv[4]);
 while(getline(f,line)){
  istringstream row(line);string name;if(!(row>>name))continue;
  auto app=make_unique<Application>();Game&g=app->game;g.saves.directory=saveDir;g.init(0,false,4171);
  Mixer audio;array<short,2940> samples{};ostringstream timing;
  Controls controls;int tick=0,n;string keys,phase;
  while(row>>n>>keys>>phase){
   U held=Controls::decode(keys);
   for(int i=0;i<n&&!g.exit;++i){
    auto in=controls.next(held);
    auto a=Wall::now();g.tick(in);auto b=Wall::now();
    if(draw){audio.trigger(g);audio.render(samples.data(),1470);}
    auto c=Wall::now();if(draw)app->view.render(g);auto d=Wall::now();
    timing<<name<<'\t'<<++tick<<'\t'<<hex<<g.h().room<<dec<<'\t'<<phase<<'\t'<<g.dogs.size()<<'\t'
          <<(g.grabber>=0?"grab":g.practice.attached>=0?"pair":g.climb?"climb":g.page==Screen::Play?"play":"menu")
          <<'\t'<<us(a,b)<<'\t'<<us(b,c)<<'\t'<<us(c,d)<<'\t'<<us(a,d)<<'\n';
   }
  }
  out<<timing.str();out.flush();
  if(app->view.previous)app->view.previous->release();
 }
 return 0;
}
