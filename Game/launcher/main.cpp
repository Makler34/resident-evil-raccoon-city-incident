#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <objidl.h>
#include <algorithm>
using std::min;
using std::max;
#include <gdiplus.h>
#include <shellapi.h>
#include <xinput.h>
#include <filesystem>
#include <fstream>
#include <algorithm>
#include <vector>
#include <memory>
#include <string>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <array>
#include "video.h"
#include "../src/classic.h"
using namespace Gdiplus;
namespace fs=std::filesystem;
using std::wstring;
using U=uint32_t;
using std::vector;
static constexpr int W=1280,H=720;
static const Color bone(255,235,234,222),dim(255,157,166,165),accent(255,235,78,56);
static fs::path home;
static HWND window;
static bool busy=false,full=false;
static RECT restored{};
static std::unique_ptr<Bitmap> frame,base;
static wstring errorLine;
static int page=0,selected=0,oldChoice=0;
static const wchar_t* orders[]={L"AB",L"BA"};
struct Slot { int story,n; bool valid; U room,hp,ribbons,ticks,count; FILETIME time; };
static vector<Slot> slots;
bool playInMenu(HWND owner,int order,int slot,WNDPROC& route,const fs::path& folder);
int runDirect(int argc,wchar_t**argv,const fs::path& folder);
static WNDPROC session=nullptr;
static constexpr UINT startSession=WM_APP+1;
static wstring num2(int n){return (n<10?L"0":L"")+std::to_wstring(n);}
static wstring place(U k){
    switch(k){case 0x100:return L"Кабинет на складе";case 0x10c:return L"Кладовая Аптауна";
    case 0x200:return L"Главный холл R.P.D.";default:return L"Неизвестная локация";}
}
static wstring stamp(FILETIME ft){
    FILETIME local{};SYSTEMTIME t{};
    if(!FileTimeToLocalFileTime(&ft,&local)||!FileTimeToSystemTime(&local,&t))return L"";
    return num2(t.wDay)+L"."+num2(t.wMonth)+L"."+std::to_wstring(t.wYear)+L"    "+num2(t.wHour)+L":"+num2(t.wMinute);
}
static U hashPayload(const vector<unsigned char>& b){
    U a=2166136261u;for(auto v:b)a=(a^v)*16777619u;return a;
}
static void scan(){
    slots.clear();
    for(int a:{0,1})for(int i=1;i<=15;++i){
        auto path=home/L"saves"/orders[a]/(num2(i)+L".sav");
        WIN32_FILE_ATTRIBUTE_DATA attr{};
        if(!GetFileAttributesExW(path.c_str(),GetFileExInfoStandard,&attr))continue;
        if(attr.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)continue;
        std::ifstream in(path,std::ios::binary);
        U h[12]={};
        bool valid=in.read((char*)h,sizeof h)&&h[0]==0x31534352&&h[1]==1&&h[2]&&h[2]<=16*1024*1024
            &&!attr.nFileSizeHigh&&attr.nFileSizeLow==sizeof h+h[2]&&h[4]==(U)a&&h[5]==(U)i;
        if(valid){
            vector<unsigned char> data(h[2]);
            valid=in.read((char*)data.data(),data.size())&&hashPayload(data)==h[3];
        }
        slots.push_back({a,i,valid,h[6],h[8],h[9],h[10],h[11],attr.ftLastWriteTime});
    }
    std::stable_sort(slots.begin(),slots.end(),[](auto& a,auto& b){return CompareFileTime(&a.time,&b.time)>0;});
}
static void txt(Graphics& g,const wstring& s,float x,float y,float size,Color color,int style=FontStyleRegular,
                const wchar_t* font=L"Segoe UI",float width=0){
    Font f(font,size,style,UnitPixel);
    SolidBrush fill(color);
    StringFormat fmt(StringFormat::GenericTypographic());
    fmt.SetFormatFlags(StringFormatFlagsNoWrap|StringFormatFlagsNoClip);
    if(width>0)fmt.SetAlignment(StringAlignmentFar);
    g.DrawString(s.c_str(),-1,&f,RectF(x,y,width>0?width:1280.f,size*1.6f),&fmt,&fill);
}
static void rect(Graphics& g,int x,int y,int w,int h,Color c){SolidBrush b(c);g.FillRectangle(&b,x,y,w,h);}
#include "title.h"
static void change(int next,int row=0){
    errorLine.clear();page=next;selected=row;
    if(page==2){scan();if(slots.empty())selected=0;}
    if(!busy&&IsWindowVisible(window))rcFilm::present(window);
}
static void showMenu(){
    if(rcFilm::closing(window))return;
    busy=false;
    rcFilm::present(window);
}
static bool movie(const wchar_t* file,bool mute=false){
    return playVideo(window,(home/L"data"/file).c_str(),mute);
}
static void launch(int order,int slot=0){
    busy=true;
    rcFilm::cover(window);
    if(!slot && (!movie(L"PROLOGUE.mp4") || !movie(L"OPN.mp4"))){
        errorLine=L"Не удалось запустить вступление. Проверьте данные и Media Foundation.";
        showMenu();return;
    }
    if(rcFilm::closing(window))return;
    // Leave the menu callback before running the gameplay loop. Loading a
    // save and starting either story use exactly the same window and thread.
    if(!PostMessageW(window,startSession,order,slot)){
        errorLine=L"Не удалось начать игру.";showMenu();
    }
}
static void activate(){
    if(busy)return;
    if(page==0){
        if(selected==3)PostMessageW(window,WM_CLOSE,0,0);
        else{oldChoice=selected;change(selected+1);}
    }else if(selected==count()-1)change(0,oldChoice);
    else if(page==1)launch(selected);
    else if(page==2){
        auto s=slots.at(selected);
        if(!s.valid)errorLine=L"Не удалось прочитать запись. Файл сохранён без изменений.";
        else launch(s.story,s.n);
    }
}
static void toggle(){
    if(!full){
        GetWindowRect(window,&restored);
        MONITORINFO m{sizeof(m)};GetMonitorInfoW(MonitorFromWindow(window,MONITOR_DEFAULTTONEAREST),&m);
        auto r=m.rcMonitor;
        SetWindowLongPtrW(window,GWL_STYLE,WS_POPUP|WS_VISIBLE|WS_CLIPCHILDREN);
        SetWindowPos(window,HWND_TOP,r.left,r.top,r.right-r.left,r.bottom-r.top,SWP_FRAMECHANGED);
    }else{
        auto r=restored;
        SetWindowLongPtrW(window,GWL_STYLE,WS_OVERLAPPEDWINDOW|WS_VISIBLE|WS_CLIPCHILDREN);
        SetWindowPos(window,nullptr,r.left,r.top,r.right-r.left,r.bottom-r.top,SWP_FRAMECHANGED|SWP_NOZORDER);
    }
    full=!full;
}
static void input(WPARAM k){
    if(busy)return;
    errorLine.clear();
    if(k==VK_UP||k==VK_LEFT||k=='W'||k=='A')selected=(selected+count()-1)%count();
    else if(k==VK_DOWN||k==VK_RIGHT||k=='S'||k=='D')selected=(selected+1)%count();
    else if(k==VK_HOME)selected=0;
    else if(k==VK_END)selected=count()-1;
    else if(k==VK_RETURN||k==VK_SPACE||k=='E')activate();
    else if(k==VK_ESCAPE){if(page)change(0,oldChoice);else selected=3;}
    else if(k==VK_F11)toggle();
    InvalidateRect(window,nullptr,FALSE);
}
static Rect fit(HWND hwnd){
    RECT r{};GetClientRect(hwnd,&r);
    // Use the same 4:3 viewport as the game, including at narrow window sizes.
    int h=std::min(r.bottom,r.right*3/4),w=h*16/9;
    return Rect((r.right-w)/2,(r.bottom-h)/2,w,h);
}
// Do all clearing and scaling off screen and commit a single
// blit, including the letterbox. A visible Clear followed by DrawImage flashes
// black between frames on slower compositors, especially after selection changes.
struct Presentation {
    HDC memory{};
    HBITMAP buffer{};
    HGDIOBJ old{};
    int width=0,height=0;
    void release(){
        if(memory&&old)SelectObject(memory,old);
        if(buffer)DeleteObject(buffer);
        if(memory)DeleteDC(memory);
        buffer=nullptr;old=nullptr;memory=nullptr;width=height=0;
    }
    ~Presentation(){release();}
    void paint(HWND h,HDC dc){
        if(!dc||!frame||!base)return;
        RECT r{};GetClientRect(h,&r);
        if(!r.right||!r.bottom)return;
        if(!memory||r.right!=width||r.bottom!=height){
            release();
            memory=CreateCompatibleDC(dc);
            if(memory)buffer=CreateCompatibleBitmap(dc,r.right,r.bottom);
            if(buffer)old=SelectObject(memory,buffer);
            if(!old||old==HGDI_ERROR){release();return;}
            width=r.right;height=r.bottom;
        }
        draw();
        auto d=fit(h);
        {
            Graphics target(memory);
            target.Clear(Color(0,0,0));
            target.SetInterpolationMode(InterpolationModeHighQualityBilinear);
            ImageAttributes wrap;wrap.SetWrapMode(WrapModeTileFlipXY);
            target.DrawImage(frame.get(),d,0,0,W,H,UnitPixel,&wrap);
        }
        BitBlt(dc,0,0,width,height,memory,0,0,SRCCOPY);
    }
};
static Presentation display;
static LRESULT CALLBACK proc(HWND h,UINT m,WPARAM wp,LPARAM lp){
    if(rcFilm::paintCover(h,m,wp,lp))return m==WM_ERASEBKGND?1:0;
    if(session){
        if(m==WM_KEYDOWN&&wp==VK_F11&&!(lp&(1L<<30))){toggle();return 0;}
        if(m!=WM_GETMINMAXINFO)return session(h,m,wp,lp);
    }
    switch(m){
    case WM_TIMER:{
        if(busy)return 0;
        if(GetForegroundWindow()==h){
            static WORD last=0;XINPUT_STATE s{};
            if(XInputGetState(0,&s)==ERROR_SUCCESS){
                WORD b=s.Gamepad.wButtons,hit=b&~last;last=b;
                if(hit&(XINPUT_GAMEPAD_DPAD_UP|XINPUT_GAMEPAD_DPAD_LEFT))input(VK_UP);
                else if(hit&(XINPUT_GAMEPAD_DPAD_DOWN|XINPUT_GAMEPAD_DPAD_RIGHT))input(VK_DOWN);
                else if(hit&(XINPUT_GAMEPAD_A|XINPUT_GAMEPAD_START))input(VK_RETURN);
                else if(hit&XINPUT_GAMEPAD_B)input(VK_ESCAPE);
            }
        }
        if(!IsIconic(h))InvalidateRect(h,nullptr,FALSE);return 0;
    }
    case WM_MOUSEWHEEL:input(GET_WHEEL_DELTA_WPARAM(wp)>0?VK_UP:VK_DOWN);return 0;
    case WM_MOUSEMOVE:case WM_LBUTTONUP:{
        if(busy)return 0;
        Rect d=fit(h);if(!d.Width||!d.Height)return 0;
        int x=(short(LOWORD(lp))-d.X)*W/d.Width,y=(short(HIWORD(lp))-d.Y)*H/d.Height;
        for(int i=0;i<count();++i){
            if(page==2&&i<(int)slots.size()&&(i<first()||i>=first()+6))continue;
            if(cell(i).Contains(x,y)){
                if(m==WM_LBUTTONUP){selected=i;activate();}
                else if(page!=2||slots.size()<=6)selected=i;
                SetCursor(LoadCursorW(nullptr,IDC_HAND));break;
            }
        }
        return 0;
    }
    case WM_KEYDOWN:if(!(lp&(1L<<30))||wp==VK_UP||wp==VK_DOWN)input(wp);return 0;
    case WM_ERASEBKGND:return 1;
    case WM_PRINTCLIENT:if(!busy)display.paint(h,(HDC)wp);return 0;
    case WM_PAINT:{
        PAINTSTRUCT p{};HDC dc=BeginPaint(h,&p);
        if(busy)FillRect(dc,&p.rcPaint,(HBRUSH)GetStockObject(BLACK_BRUSH));
        else display.paint(h,dc);
        EndPaint(h,&p);return 0;
    }
    case WM_GETMINMAXINFO:((MINMAXINFO*)lp)->ptMinTrackSize={810,490};return 0;
    case WM_DESTROY:display.release();PostQuitMessage(0);return 0;
    }
    return DefWindowProcW(h,m,wp,lp);
}
static int runMenu(HINSTANCE inst,bool test,bool media){
    frame=std::make_unique<Bitmap>(W,H,PixelFormat32bppRGB);back();
    WNDCLASSEXW c{sizeof(c)};c.hInstance=inst;c.lpszClassName=L"RCity.Launcher";c.lpfnWndProc=proc;
    c.hIcon=LoadIconW(inst,MAKEINTRESOURCEW(101));c.hCursor=LoadCursorW(nullptr,IDC_ARROW);
    if(!RegisterClassExW(&c))return 2;
    DWORD style=WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN;
    RECT work{};SystemParametersInfoW(SPI_GETWORKAREA,0,&work,0);
    int w=std::min({W,(int)(work.right-work.left-32),(int)(work.bottom-work.top-80)*16/9});
    RECT r{0,0,w,w*9/16};AdjustWindowRect(&r,style,FALSE);
    window=CreateWindowExW(0,c.lpszClassName,L"Raccoon City",style,
        work.left+(work.right-work.left-r.right+r.left)/2,work.top+(work.bottom-work.top-r.bottom+r.top)/2,
        r.right-r.left,r.bottom-r.top,nullptr,nullptr,inst,nullptr);
    if(!window)return 3;
    if(test){
        CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0x00,0x00,0xf8,0x1e,0xf3,0x2e}};
        std::ofstream log("launcher.log");
        if(!errorLine.empty())return 6;
        for(int i=0;i<4;i++){
            change(i);draw();
            auto path=L"launcher-"+std::to_wstring(i)+L".png";
            if(frame->Save(path.c_str(),&png,nullptr)!=Ok)return 4;
            log<<"menu "<<i<<" items "<<count()<<"\n";
            if(i==2)for(auto s:slots)log<<s.story<<" "<<s.n<<" "<<s.valid<<" "<<s.room<<" "<<s.hp<<" "<<s.ribbons<<"\n";
        }
        DestroyWindow(window);return 0;
    }
    if(media){
        std::ofstream log("films.log");
        bool ok=true;
        for(auto f:{L"BOOT.mp4",L"ROOPNE.mp4",L"TITLE.mp4",L"PROLOGUE.mp4",L"OPN.mp4",L"INS01.mp4"}){
            auto start=GetTickCount64();auto result=movie(f,true);
            log<<fs::path(f).string()<<" "<<result<<" "<<GetTickCount64()-start<<std::endl;
            if(!result)ok=false;
        }
        DestroyWindow(window);return ok?0:5;
    }
    busy=true;rcFilm::cover(window);
    ShowWindow(window,SW_SHOWNORMAL);UpdateWindow(window);
    if(!movie(L"BOOT.mp4")||!movie(L"ROOPNE.mp4")||!movie(L"TITLE.mp4"))errorLine=L"Не удалось открыть начальную заставку";
    showMenu();
    SetTimer(window,1,40,nullptr);
    MSG msg{};
    while(GetMessageW(&msg,nullptr,0,0)>0){
        if(msg.hwnd==window&&msg.message==startSession&&busy){
            KillTimer(window,1);
            if(rcFilm::closing(window))continue;
            bool close=false,failed=false;
            try{close=playInMenu(window,int(msg.wParam),int(msg.lParam),session,home);}
            catch(const std::exception&){failed=true;}
            if(close){DestroyWindow(window);break;}
            change(0,oldChoice);
            if(failed)errorLine=L"Ошибка загрузки игры. Проверьте данные и запись.";
            showMenu();
            SetTimer(window,1,40,nullptr);
            continue;
        }
        TranslateMessage(&msg);DispatchMessageW(&msg);
    }
    return 0;
}
int WINAPI wWinMain(HINSTANCE inst,HINSTANCE,LPWSTR,int){
    SetProcessDPIAware();
    GdiplusStartupInput init;ULONG_PTR token;
    if(GdiplusStartup(&token,&init,nullptr)!=Ok)return 1;
    auto com=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    int argc=0,rc=1;
    auto argv=CommandLineToArgvW(GetCommandLineW(),&argc);
    if(argv&&argc>0){
        try{
            wchar_t file[32768]{};GetModuleFileNameW(nullptr,file,32768);
            home=fs::path(file).parent_path();
            bool test=argc==2&&!wcscmp(argv[1],L"--check");
            bool media=argc==2&&!wcscmp(argv[1],L"--check-video");
            if(argc==1||test||media)rc=runMenu(inst,test,media);
            else rc=runDirect(argc,argv,home);
        }catch(const std::exception&){
            if(argc==1)MessageBoxW(nullptr,L"Проверьте данные меню в папке data.",L"Raccoon City",MB_OK|MB_ICONERROR);
        }
    }
    LocalFree(argv);
    frame.reset();base.reset();GdiplusShutdown(token);
    if(SUCCEEDED(com))CoUninitialize();return rc;
}
