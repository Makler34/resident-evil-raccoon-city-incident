// Diagnostic reconstruction of the R108 trigger context, never linked to City.exe.
// Feed one local PS1 state to two fresh controls via Game::tick. No room edits on disk.
#include "main.cpp"
int wmain(int argc,wchar_t**argv){
 try{
  if(argc!=3)return 5;
  install=fs::absolute(argv[1]);outputDir=fs::absolute(argv[2]);
  if(!fs::create_directories(outputDir))return 6;
  saveDir=outputDir/"empty";dataDir=install/"data";
  CoInitializeEx(nullptr,COINIT_MULTITHREADED);GdiContext graphics;
  hd.init(outputDir/"views.log");assets.load();dataSet.load();
  ifstream f("rooms.txt");
  ofstream o(outputDir/"matched.tsv"),m(outputDir/"enemies.tsv");
  o<<"setup\torder\tpath\tx\ty\tz\tyaw\tcut\thp\tinventory\tF67\tF66\tread\tlit\tfirst6\tfirstReturn\tcontrol\titem_left\tentered\n";
  m<<"setup\tslot\ttype\tx\ty\tz\tyaw\thp\tstate\n";
  string tag;
  View screen;
  while(f>>tag){
   int x,y,z,yaw,cut,hp,a,b,n,item=0,index=-1;
   Game base;base.init(0,false,4171);
   f>>x>>y>>z>>yaw>>cut>>hp;
   for(int i=0;i<heroSlots;i++){
    f>>a>>b;base.w.bag[i]={a,b};if(a==66||a==67){item=a;index=i;}
   }
   for(auto&row:base.w.flags)for(auto&c:row)c=0;
   for(auto&c:base.w.omFlags)c=0;
   f>>n;
   for(int i=0;i<n;i++){f>>a>>b;if(a==45)base.w.omFlags[b]=1;else base.w.flags[a][b]=1;}
   if(index<0||!f)throw runtime_error("R108 items");
   base.place(0x108,{float(x),float(z)},yaw,cut,float(y));base.h().hp=hp;base.blocked=false;
   f>>n;
   for(int j=0;j<n;j++){
    int slot,type,px,py,pz,dir,life;
    f>>slot>>type>>px>>py>>pz>>dir>>life;
    int which=-1;
    for(int i=0;i<base.w.enemyCount;i++){
     auto&e=base.w.enemies[i];if(e.room==0x108&&e.slot==slot&&e.type==type){which=i;break;}
    }
    if(which<0||!f)throw runtime_error("R108 enemy");
    auto&e=base.w.enemies[which];
    e.p={float(px),float(pz)};e.y=float(py);e.yaw=locomotion::rad(dir);e.hp=max(0,life);e.state=life<0?3:1;e.age=life<0?200:0;
    m<<tag<<'\t'<<e.slot<<'\t'<<e.type<<'\t'<<e.p.x<<'\t'<<e.y<<'\t'<<e.p.z<<'\t'<<locomotion::angle(e.yaw)<<'\t'<<e.hp<<'\t'<<e.state<<'\n';
   }
   base.resetActors();base.animateLive();
   for(int story:{0,1})for(int path:{0,1}){
    Game g=base;g.w.order=story;
    Controls k;auto step=[&](U key){g.tick(k.next(key));};
    auto frame=[&](int t){
     if(!story){screen.render(g);screen.screen.bmp(outputDir/(tag+"-"+to_string(path)+"-"+to_string(t)+".bmp"));}
    };
    auto&p=g.h();
    o<<tag<<'\t'<<story<<'\t'<<path<<'\t'<<p.p.x<<'\t'<<p.y<<'\t'<<p.p.z<<'\t'<<locomotion::angle(p.yaw)<<'\t'<<p.cut<<'\t'<<p.hp<<'\t';
    for(auto q:g.w.bag)o<<q.id<<':'<<q.n<<',';
    o<<'\t'<<hitAt(g.w,540)<<'\t'<<hitAt(g.w,560);
    frame(-1);
    if(path){
     step(Menu);for(int j=0;j<index/2;j++){step(0);step(Down);}if(index%2){step(0);step(Right);}
     step(0);if(g.cursor!=index||g.page!=Screen::Inventory)throw runtime_error("inventory selection");
     step(OK);for(int pause=0;pause<6;pause++)step(0);step(OK);
    }else step(Use);
    bool read=false,entered=false;int lit=-1,six=-1,ret=-1,control=-1;
    for(int t=0;t<=170;t++){
     if(t==0||t==3||t==8||t==14||t==35||t==90||t==109||t==111)frame(t);
     if(g.w.flags[9][3]&&lit<0)lit=t;
     if(p.cut==6&&six<0)six=t;
     if(six>=0&&p.cut!=6&&ret<0)ret=t;
     if(g.page==Screen::Inspection)read=true;
     if(six>=0&&!g.scene()&&g.page==Screen::Play&&control<0)control=t;
     if(t==170)break;
     step(g.page==Screen::Inspection&&(t==20||t==33||t==46)?OK:0);
    }
    int left=g.w.amount(item);
    if(lit>=0&&g.h().room==0x108&&!g.pending){
     step(Use);for(int j=0;j<190&&g.h().room==0x108;j++)step(0);
     entered=g.h().room==0x109;
    }
    o<<'\t'<<read<<'\t'<<lit<<'\t'<<six<<'\t'<<ret<<'\t'<<control<<'\t'<<left<<'\t'<<entered<<endl;
   }
  }
  return 0;
 }catch(const exception&e){cerr<<e.what()<<endl;return 3;}
}
