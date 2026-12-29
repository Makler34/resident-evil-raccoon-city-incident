#include "input.h"
#include "audio.h"
#include "view.h"
#include "../launcher/video.h"
#include <thread>

struct Application {
 Game game;Controls controls;View view;
 bool active=true,show=true,quit=false,capture=false;
 HWND hwnd{};
 void paint(HDC dc){
  if(!dc)return;
  RECT r{};GetClientRect(hwnd,&r);int w=r.right,h=r.bottom;
  if(w<=0||h<=0)return;
  int sw=min(w,h*4/3),sh=min(h,w*3/4);
  int x=(w-sw)/2,y=(h-sh)/2;
  // Clear only the margins. The playable image remains visible until replaced.
  if(x)PatBlt(dc,0,0,x,h,BLACKNESS);
  if(y)PatBlt(dc,x,0,sw,y,BLACKNESS);
  if(x+sw<w)PatBlt(dc,x+sw,0,w-x-sw,h,BLACKNESS);
  if(y+sh<h)PatBlt(dc,x,y+sh,sw,h-y-sh,BLACKNESS);
  BITMAPINFO b{};auto&bi=b.bmiHeader;
  bi.biSize=sizeof(bi);bi.biWidth=W;bi.biHeight=-H;bi.biPlanes=1;bi.biBitCount=32;bi.biCompression=BI_RGB;
  SetStretchBltMode(dc,COLORONCOLOR);
  StretchDIBits(dc,(w-sw)/2,(h-sh)/2,sw,sh,0,0,W,H,view.screen.pixels.data(),&b,DIB_RGB_COLORS,SRCCOPY);
 }
 static LRESULT CALLBACK wnd(HWND win,UINT msg,WPARAM wp,LPARAM lp){
  auto*a=(Application*)GetWindowLongPtrW(win,GWLP_USERDATA);
  if(msg==WM_NCCREATE){a=(Application*)((CREATESTRUCTW*)lp)->lpCreateParams;SetWindowLongPtrW(win,GWLP_USERDATA,LONG_PTR(a));a->hwnd=win;}
  if(!a)return DefWindowProcW(win,msg,wp,lp);
  if(rcFilm::paintCover(win,msg,wp,lp))return msg==WM_ERASEBKGND?1:0;
  switch(msg){
   case WM_ACTIVATEAPP:a->active=wp!=0;a->controls.reset();return 0;
   case WM_KILLFOCUS:a->controls.reset();return 0;
   case WM_KEYDOWN:
    if(wp==VK_F12&&!(lp&(1L<<30)))a->capture=true;
    if(!(lp&(1L<<30)))a->controls.down(int(wp));return 0;
   case WM_KEYUP:a->controls.up(int(wp));return 0;
   case WM_ERASEBKGND:return 1;
   case WM_PRINT:case WM_PRINTCLIENT:a->paint((HDC)wp);return 0;
   case WM_PAINT:{PAINTSTRUCT ps;auto dc=BeginPaint(win,&ps);a->paint(dc);EndPaint(win,&ps);return 0;}
   case WM_CLOSE:a->quit=true;return 0;
   case WM_DESTROY:PostQuitMessage(0);return 0;
  }
  return DefWindowProcW(win,msg,wp,lp);
 }
 void window(bool smoke){
  WNDCLASSW cls{};cls.hInstance=GetModuleHandleW(nullptr);cls.lpfnWndProc=wnd;cls.hCursor=LoadCursorW(nullptr,IDC_ARROW);
  cls.hbrBackground=(HBRUSH)GetStockObject(BLACK_BRUSH);cls.lpszClassName=L"RaccoonCity.Jill";
  cls.hIcon=LoadIconW(cls.hInstance,MAKEINTRESOURCEW(101));
  if(!RegisterClassW(&cls))throw runtime_error("Window class");
  RECT work{};SystemParametersInfoW(SPI_GETWORKAREA,0,&work,0);
  int height=min(H,max(360,int(work.bottom-work.top-96)));RECT rc{0,0,height*4/3,height};
  AdjustWindowRect(&rc,WS_OVERLAPPEDWINDOW,FALSE);
  if(!CreateWindowExW(0,cls.lpszClassName,L"Raccoon City",WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,CW_USEDEFAULT,CW_USEDEFAULT,rc.right-rc.left,rc.bottom-rc.top,nullptr,nullptr,cls.hInstance,this))throw runtime_error("Window creation");
  play(smoke);
  DestroyWindow(hwnd);
 }
 void play(bool smoke,bool hosted=false){
  Effects sound;view.render(game);
  if(!smoke){
   if(!hosted)ShowWindow(hwnd,SW_SHOWNORMAL);
   if(game.movie)rcFilm::cover(hwnd);
   else if(!rcFilm::closing(hwnd))rcFilm::present(hwnd);
  }
  using Clock=chrono::steady_clock;
  auto next=Clock::now();int ticks=0;
  while(!quit&&!game.exit){
   MSG msg{};while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){
    if(msg.message==WM_QUIT){quit=true;break;}
    TranslateMessage(&msg);DispatchMessageW(&msg);
   }
   if(quit)break;
   if(!smoke&&(!active||IsIconic(hwnd))){sound.pause();Sleep(32);next=Clock::now();continue;}
   if(game.movie){
    game.movie=false;sound.pause();controls.reset();
    bool ok=playVideo(hwnd,(dataDir/"INS01.mp4").c_str());
    if(rcFilm::closing(hwnd)){quit=true;break;}
    if(!ok)game.say(L"Не удалось открыть видео.");
    next=Clock::now();
   }
   auto now=Clock::now();
   if(now>=next||smoke){
    game.tick(smoke?Input{}:controls.read());
    // Meet switches to Choice before INS01. Keep the rendered frame
    // private until the movie returns and a fresh game frame is ready.
    if(game.movie||game.exit)rcFilm::cover(hwnd);
    if(!smoke)sound.update(game,true);
    view.render(game);
    if(smoke&&++ticks==3){view.screen.bmp(outputDir/"window.bmp");break;}
    if(!game.movie&&!game.exit){
     if(rcFilm::covered(hwnd))rcFilm::present(hwnd);
     else{InvalidateRect(hwnd,nullptr,FALSE);UpdateWindow(hwnd);}
    }
    if(capture){
     capture=false;fs::path d=install/"screenshots";fs::create_directories(d);
     view.screen.bmp(d/(to_wstring(GetTickCount64())+L".bmp"));
    }
    next+=chrono::nanoseconds(33333333);
    if(now-next>chrono::milliseconds(200))next=now;
   }else{
    if(sound.device)sound.pump();
    MsgWaitForMultipleObjectsEx(0,nullptr,4,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
   }
  }
 }
};
static void loadGameData(const fs::path& log){
 dataDir=install/"data";saveDir=install/"saves";
 hd.init(log);assets.load();dataSet.load();hd.skin(0,"PL00/default/0","RE3");
}
// The launcher already owns the top-level HWND, message queue and GDI+.
// Only execution and input routing change. Every story has a fresh Game,
// Controls and mixer, while immutable disc resources live for the process.
bool playInMenu(HWND owner,int order,int slot,WNDPROC& route,const fs::path& folder){
 static bool ready=false;
 if(!ready){
  install=folder;loadGameData(install/"views.log");
  ready=true;
 }
 auto a=make_unique<Application>();
 a->hwnd=owner;a->game.saves.directory=saveDir;
 if(slot){if(!a->game.load(order,slot))throw runtime_error("Save damaged or missing");}
 else a->game.init(order,true,random_device{}());
 struct Routing {
  HWND window;WNDPROC& proc;LONG_PTR previous;
  ~Routing(){
   if(!rcFilm::covered(window))rcFilm::cover(window);
   proc=nullptr;SetWindowLongPtrW(window,GWLP_USERDATA,previous);
  }
 } host{owner,route,SetWindowLongPtrW(owner,GWLP_USERDATA,LONG_PTR(a.get()))};
 route=Application::wnd;
 a->play(false,true);
 if(a->view.previous)a->view.previous->release();
 return a->quit;
}

void tests(Game&g,View&view);

// The menu's entry point has already initialized COM, GDI+ and DPI.
// Paths on the command line stay relative to the caller's working directory.
static int runGame(int argc,wchar_t**argv){
 int order=0,slot=0;bool test=false,smoke=false,intro=false,branch=false;fs::path tape;
 for(int i=1;i<argc;i++){
  wstring s=argv[i];
  auto arg=[&](){
   if(i+1>=argc||!*argv[i+1]||wcsncmp(argv[i+1],L"--",2)==0)throw runtime_error("Missing option value");
   return wstring(argv[++i]);
  };
  if(s==L"--test")test=true;
  else if(s==L"--smoke")smoke=true;
  else if(s==L"--new"||s==L"--load"){
   if(branch)throw runtime_error("Select one story");
   branch=true;
   auto a=arg();if(a!=L"AB"&&a!=L"BA")throw runtime_error("Unknown branch");order=a==L"BA";
   if(s==L"--load"){
    auto n=arg();
    if(n.find_first_not_of(L"0123456789")!=wstring::npos)throw runtime_error("Invalid slot");
    slot=stoi(n);if(slot<1||slot>15)throw runtime_error("Invalid slot");
   }
  }else if(s==L"--input")tape=arg();
  else if(s==L"--out")outputDir=arg();
  else if(s==L"--intro")intro=true;
  else throw runtime_error("Unknown game option");
 }
 bool batch=test||smoke||!tape.empty();
 if(batch)fs::create_directories(outputDir);
 loadGameData((batch?outputDir:install)/"views.log");
 auto app=make_unique<Application>();auto&a=*app;
 a.game.saves.directory=saveDir;
 if(slot){if(!a.game.load(order,slot))throw runtime_error("Save damaged or missing");}
 else a.game.init(order,!batch||intro,batch?4171:random_device{}());
 if(test){tests(a.game,a.view);return 0;}
 if(!tape.empty()){
  Audition sound(outputDir/"mix.wav");ofstream films(outputDir/"movies.tsv");
  readTape(a.game,tape,outputDir,[&](Game&g){
    if(g.movie){films<<g.frame<<"\tINS01.mp4\tinteractive playback only\n";g.movie=false;}
    sound.add(g);
   },[&](Game&g,fs::path path){a.view.render(g);a.view.screen.bmp(path);});
  return 0;
 }
 a.window(smoke);return 0;
}

int runDirect(int argc,wchar_t**argv,const fs::path& folder){
 install=folder;outputDir=install/"checks";
 // Even a bad option before --out must report to the requested directory.
 for(int i=1;i+1<argc;i++)
  if(!wcscmp(argv[i],L"--out")&&*argv[i+1]&&wcsncmp(argv[i+1],L"--",2))outputDir=argv[i+1];
 try{return runGame(argc,argv);}
 catch(const exception&e){
  error_code ec;fs::create_directories(outputDir,ec);
  if(!ec){ofstream out(outputDir/"error.log");out<<e.what()<<'\n';}
  return 1;
 }
}
#include "verification.h"
