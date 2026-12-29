#pragma once
#include <windows.h>
#include <Xinput.h>
#pragma comment(lib,"xinput9_1_0.lib")
#include <mfapi.h>
#include <mfplay.h>
#include <atomic>
#include <string>
#pragma comment(lib,"mfplay.lib")
#pragma comment(lib,"mfplat.lib")
#pragma comment(lib,"mfuuid.lib")
#pragma comment(lib,"ole32.lib")

namespace rcFilm {
// One top-level window, one UI thread. The same guard is visible to the
// title and gameplay window procedures, even while their routing changes.
// Only the owner of the NEXT frame may uncover the parent.
inline HWND coveredWindow=nullptr;
inline bool covered(HWND h){return h&&coveredWindow==h;}
inline bool closing(HWND h){
    MSG msg{};
    return !IsWindow(h)||PeekMessageW(&msg,h,WM_CLOSE,WM_CLOSE,PM_NOREMOVE);
}
inline void black(HWND h,HDC dc){
    RECT r{};
    if(dc&&GetClientRect(h,&r))FillRect(dc,&r,(HBRUSH)GetStockObject(BLACK_BRUSH));
}
inline bool paintCover(HWND h,UINT msg,WPARAM wp,LPARAM lp){
    if(!covered(h))return false;
    switch(msg){
    case WM_WINDOWPOSCHANGING:
        if(lp)reinterpret_cast<WINDOWPOS*>(lp)->flags|=SWP_NOCOPYBITS;
        break;
    case WM_ERASEBKGND:case WM_PRINT:case WM_PRINTCLIENT:
        black(h,(HDC)wp);return true;
    case WM_PAINT:{
        PAINTSTRUCT ps{};auto dc=BeginPaint(h,&ps);
        black(h,dc);EndPaint(h,&ps);return true;
    }
    }
    return false;
}
inline void cover(HWND h){
    if(!IsWindow(h))return;
    coveredWindow=h;
    // Invalidation alone can leave a retained menu under the video child.
    // Replace those pixels now, before media setup or a blocking load.
    HDC dc=GetDC(h);
    if(dc){black(h,dc);ReleaseDC(h,dc);}
    GdiFlush();
}
inline void present(HWND h){
    if(covered(h))coveredWindow=nullptr;
    RedrawWindow(h,nullptr,nullptr,RDW_INVALIDATE|RDW_UPDATENOW|RDW_NOERASE|RDW_NOCHILDREN);
    GdiFlush();
}

struct Sink final : IMFPMediaPlayerCallback {
    std::atomic<long> refs{1};
    std::atomic<int> state{0}; // waiting, playing, ended, error
    STDMETHODIMP QueryInterface(REFIID id, void** result) override {
        if(!result) return E_POINTER;
        *result=nullptr;
        if(id!=__uuidof(IUnknown) && id!=__uuidof(IMFPMediaPlayerCallback))return E_NOINTERFACE;
        *result=static_cast<IMFPMediaPlayerCallback*>(this);
        AddRef();
        return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override {return ++refs;}
    ULONG STDMETHODCALLTYPE Release() override {
        ULONG left=--refs;
        if(!left) delete this;
        return left;
    }
    void STDMETHODCALLTYPE OnMediaPlayerEvent(MFP_EVENT_HEADER* e) override {
        if(FAILED(e->hrEvent) || e->eEventType==MFP_EVENT_TYPE_ERROR){state=-1;return;}
        if(e->eEventType==MFP_EVENT_TYPE_PLAY)state=1;
        if(e->eEventType==MFP_EVENT_TYPE_PLAYBACK_ENDED)state=2;
    }
};
}
// Play into a dedicated child window. No process, external player or global key hooks.
// Esc or Start returns control to the game. A close request must reach the owner.
inline bool playVideo(HWND window, const wchar_t* fullPath, bool silentCheck=false) {
    if(rcFilm::closing(window))return false;
    rcFilm::cover(window);
    if(GetFileAttributesW(fullPath)==INVALID_FILE_ATTRIBUTES)return false;
    HRESULT c=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    if(FAILED(c)&&c!=RPC_E_CHANGED_MODE)return false;
    if(FAILED(MFStartup(MF_VERSION))){if(SUCCEEDED(c))CoUninitialize();return false;}
    RECT rect{};
    GetClientRect(window,&rect);
    HWND surface=CreateWindowExW(0,L"STATIC",L"",WS_CHILD|WS_VISIBLE|SS_BLACKRECT,0,0,
        rect.right,rect.bottom,window,nullptr,GetModuleHandleW(nullptr),nullptr);
    if(surface)UpdateWindow(surface); // Paint the black child before the decoder starts.
    auto* sink=new rcFilm::Sink;
    IMFPMediaPlayer* player=nullptr;
    auto hr=surface?MFPCreateMediaPlayer(fullPath,FALSE,MFP_OPTION_FREE_THREADED_CALLBACK,sink,surface,&player):E_FAIL;
    if(SUCCEEDED(hr)){
        if(silentCheck)player->SetMute(TRUE);
        hr=player->Play();
    }
    bool passed=false,close=false,quit=false,skip=false;
    const auto start=GetTickCount64();
    XINPUT_STATE pad{};bool lastStart=true;
    while(SUCCEEDED(hr)&&IsWindow(surface)&&!close&&!quit){
        auto age=GetTickCount64()-start;
        int state=sink->state.load();
        if(state<0 || (state==0 && age>12000) || age>145000)break;
        if(!silentCheck&&GetForegroundWindow()==window&&XInputGetState(0,&pad)==ERROR_SUCCESS){
            bool held=(pad.Gamepad.wButtons&(XINPUT_GAMEPAD_START|XINPUT_GAMEPAD_BACK))!=0;
            if(held&&!lastStart&&age>180)skip=true;
            lastStart=held;
        }
        if(state==2||skip){
            if(skip&&state==1){
                float volume=1;player->GetVolume(&volume);
                for(int k=7;k>=0;k--){player->SetVolume(volume*k*.125f);Sleep(6);}
            }
            passed=true;break;
        }
        MSG msg{};
        while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){
            if(msg.message==WM_QUIT){quit=true;break;}
            if(msg.message==WM_CLOSE && (msg.hwnd==window||msg.hwnd==surface)){close=true;break;}
            if(msg.message==WM_KEYDOWN && msg.wParam==VK_ESCAPE && !(msg.lParam&(1L<<30))){
                if(age>180&&!silentCheck)skip=true;
                continue;
            }
            if(msg.message==WM_KEYDOWN||msg.message==WM_KEYUP||msg.message==WM_CHAR||
               msg.message==WM_TIMER||msg.message==WM_LBUTTONDOWN||msg.message==WM_LBUTTONUP)continue;
            if(msg.message==WM_PAINT&&msg.hwnd==surface){
                ValidateRect(surface,nullptr);
                player->UpdateVideo();
                continue;
            }
            TranslateMessage(&msg);DispatchMessageW(&msg);
        }
        RECT r{};
        if(GetClientRect(window,&r)&&(rect.right!=r.right||rect.bottom!=r.bottom)){
            MoveWindow(surface,0,0,r.right,r.bottom,TRUE);
            rect=r;player->UpdateVideo();
        }
        MsgWaitForMultipleObjectsEx(0,nullptr,12,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
    }
    // WS_CLIPCHILDREN protects the surface. Hide it before clearing the
    // exposed area, and keep the parent covered through both shutdowns.
    if(IsWindow(surface))ShowWindow(surface,SW_HIDE);
    rcFilm::cover(window);
    if(player){player->Shutdown();player->Release();}
    sink->Release();
    if(IsWindow(surface))DestroyWindow(surface);
    rcFilm::cover(window);
    MFShutdown();
    if(SUCCEEDED(c))CoUninitialize();
    if(close)PostMessageW(window,WM_CLOSE,0,0);
    if(quit)PostQuitMessage(0);
    return passed;
}
