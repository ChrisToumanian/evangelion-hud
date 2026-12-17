#include "windows-saver.hpp"
#include "screensaver.hpp"
#include "instruments.hpp"
#include <cwctype>
#include <cerrno>

namespace hud {
SaverCommand SaverCommand::parse(const wchar_t* args){
    auto spaces=[&]{while(iswspace(*args))++args;};
    spaces();
    if(!*args)return {Configure};
    if(*args!=L'/' && *args!=L'-')return {Invalid};
    auto flag=towlower(*++args);
    if(flag!=L's' && flag!=L'c' && flag!=L'p')return {Invalid};
    ++args;
    if(*args && *args!=L':' && !iswspace(*args))return {Invalid};
    spaces();
    if(!*args)return {flag==L's'?Run:flag==L'c'?Configure:Invalid};
    if(flag==L's')return {Invalid};
    if(*args==L':'){++args;spaces();}
    if(!iswdigit(*args))return {Invalid};
    wchar_t* end=nullptr;
    errno=0;
    auto number=wcstoull(args,&end,10);
    if(errno==ERANGE || number>UINTPTR_MAX || (!number && flag==L'p'))return {Invalid};
    args=end;spaces();
    if(*args)return {Invalid};
    return {flag==L'p'?Preview:Configure,reinterpret_cast<HWND>(UINT_PTR(number))};
}

namespace {
struct Preview {
    HWND parent=nullptr;
    Config config;
    Model model;
    SaverFrame frame;
    Tick refreshed=0;
    void refresh(HWND window){
        RECT bounds{};
        if(!IsWindow(parent) || GetParent(window)!=parent || !GetClientRect(parent,&bounds)){
            DestroyWindow(window);
            return;
        }
        RECT current{};
        GetClientRect(window,&current);
        if(!EqualRect(&current,&bounds))
            SetWindowPos(window,nullptr,0,0,bounds.right,bounds.bottom,SWP_NOZORDER|SWP_NOACTIVATE);
        if(IsRectEmpty(&bounds))return;
        // A representative wall, with no network requests or personal telemetry.
        // Render above the tiny monitor's resolution so labels and arcs downsample cleanly.
        auto utc=utcSeconds();
        if(utc>=refreshed+60 || utc<refreshed){
            model.instruments.clear();
            ephemeris(model.instruments,config.place,utc);
            model.instruments[StarChart]=starChart(config.place,utc);
            refreshed=utc;
        }
        int h=std::clamp(int(640.*bounds.bottom/bounds.right),240,800);
        model.layout.grid=SaverFrame::gridFor(640,h);
        model.update(config,Sample{},GetTickCount64(),false,false);
        if(frame.render(model,config,640,h,utc))InvalidateRect(window,nullptr,FALSE);
    }
    static LRESULT CALLBACK proc(HWND w,UINT m,WPARAM wp,LPARAM lp){
        if(m==WM_NCCREATE)
            SetWindowLongPtrW(w,GWLP_USERDATA,LONG_PTR(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams));
        auto* p=reinterpret_cast<Preview*>(GetWindowLongPtrW(w,GWLP_USERDATA));
        if(!p)return DefWindowProcW(w,m,wp,lp);
        switch(m){
        case WM_TIMER:p->refresh(w);return 0;
        case WM_ERASEBKGND:return 1;
        case WM_PAINT:{
            PAINTSTRUCT ps{};
            auto dc=BeginPaint(w,&ps);
            RECT r{};GetClientRect(w,&r);
            if(!p->frame.pixels.empty())p->frame.present(dc,r,GetTickCount64());
            else FillRect(dc,&r,HBRUSH(GetStockObject(BLACK_BRUSH)));
            EndPaint(w,&ps);return 0;
        }
        case WM_DESTROY:KillTimer(w,1);PostQuitMessage(0);return 0;
        }
        return DefWindowProcW(w,m,wp,lp);
    }
};
}
int runPreview(HINSTANCE module,HWND parent){
    RECT r{};
    if(!parent || !IsWindow(parent) || !GetClientRect(parent,&r))return 1;
    WNDCLASSW wc{};
    wc.hInstance=module;wc.lpfnWndProc=Preview::proc;wc.lpszClassName=L"NORAD@home.Preview";
    if(!RegisterClassW(&wc))return 1;
    Preview preview;
    preview.parent=parent;
    auto& c=preview.config;
    if(!loadConfig(settingsPath(false),c))loadConfig(settingsPath(true),c);
    c.setAllReadings(false);
    for(auto id:{StarChart,Planets,Moon,Sun})c.setReading(id,true);
    auto child=CreateWindowExW(WS_EX_NOACTIVATE|WS_EX_NOPARENTNOTIFY,wc.lpszClassName,L"",
        WS_CHILD|WS_VISIBLE|WS_DISABLED,0,0,r.right,r.bottom,parent,nullptr,module,&preview);
    if(!child)return 1;
    if(!SetTimer(child,1,1000,nullptr)){DestroyWindow(child);return 1;}
    preview.refresh(child);
    MSG msg{};
    while(GetMessageW(&msg,nullptr,0,0)>0){
        TranslateMessage(&msg);DispatchMessageW(&msg);
    }
    return 0;
}
}
