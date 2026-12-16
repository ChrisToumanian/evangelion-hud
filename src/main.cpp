#include "hud.hpp"
#include "desktop.hpp"
#include <objidl.h>
#include <gdiplus.h>
#include <shellapi.h>
#include <commctrl.h>
#include <future>
#include <mutex>
#include <condition_variable>
#include <thread>
#include <chrono>

namespace hud {
constexpr wchar_t hostName[]=L"EvangelionHUD.Tray.1";
enum : UINT { trayEvent=WM_APP+1, sampled, openSettings, menuEvent };
enum : UINT { OneSecond=1,SaveSoon,Fade,Reveal };
enum : UINT { SettingsItem=1,Hold,Next,Hide,ClickThrough,Quit,Notice,BehindIcons,CornerFirst=20 };
static UINT taskbarCreated;
class Worker {
    std::mutex lock;
    std::condition_variable ready;
    bool pending=false,stop=false;
    unsigned mask=0;
    Sample result;
    std::thread thread;
public:
    void start(HWND receiver){
        thread=std::thread([this,receiver]{
            Sampler sampler;
            for(;;){
                std::unique_lock<std::mutex> guard(lock);
                ready.wait(guard,[this]{return stop||pending;});
                if(stop)break;
                auto flags=mask;
                pending=false;
                guard.unlock();
                auto sample=sampler.poll(flags);
                guard.lock();
                result=std::move(sample);
                PostMessageW(receiver,sampled,0,0);
            }
        });
    }
    void request(unsigned flags){
        std::lock_guard<std::mutex> guard(lock);
        mask=flags;pending=true;ready.notify_one();
    }
    Sample latest(){
        std::lock_guard<std::mutex> guard(lock);
        return result;
    }
    ~Worker(){
        {std::lock_guard<std::mutex> guard(lock);stop=true;ready.notify_one();}
        if(thread.joinable())thread.join();
    }
};

struct App {
    Config config;
    Settings settings;
    HWND host=nullptr,hud=nullptr;
    NOTIFYICONDATAW tray{};
    bool icon=false,modernTray=false,hidden=false,dirty=false,saveFailed=false,anim=true,placing=false;
    unsigned activeMask=0;
    wstring path;
    DesktopLayer layer;
    POINT position{};
    bool layerFailed=false;
    Tick probeAt=0;
    Model model;
    Worker worker;
    Surface screen;
    WeatherData weather;
    Place requested;
    Tick refreshAt=0,lastSample=0;
    std::future<Report> forecastTask;
    std::array<std::future<Report>,2> cityTasks;
    LaunchTracker tracker;
    std::future<LaunchFeed> launchTask;
    bool scrolling=false;
    vector<uint32_t> oldFrame,newFrame;
    vector<Surface::Part> pendingParts;
    Tick stagedAt=0;
    size_t nextPart=0;
    Tick transition=0;
    int retries=0;

    void save(){
        KillTimer(host,SaveSoon);
        if(!dirty)return;
        if(saveConfig(path,config)){dirty=false;return;}
        path=settingsPath(true);
        if(saveConfig(path,config)){dirty=false;return;}
        if(!saveFailed){
            saveFailed=true;
            MessageBoxW(settings.window,config.tr(L"Could not save settings. Changes will last until Quit."),L"Evangelion HUD",MB_OK|MB_ICONWARNING);
        }
    }
    void tip(){
        auto text=config.tr(L"Evangelion HUD  ·  Right-click for Settings");
        if(!wcscmp(tray.szTip,text))return;
        wcscpy_s(tray.szTip,text);
        if(icon)Shell_NotifyIconW(NIM_MODIFY,&tray);
    }
    void addIcon(){
        tray.cbSize=sizeof(tray);tray.uID=1;tray.hWnd=host;
        tray.uFlags=NIF_MESSAGE|NIF_ICON|NIF_TIP|NIF_SHOWTIP;tray.uCallbackMessage=trayEvent;
        tray.hIcon=LoadIconW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(1));
        if(!tray.hIcon)tray.hIcon=LoadIconW(nullptr,IDI_APPLICATION);
        tip();
        icon=Shell_NotifyIconW(NIM_ADD,&tray)!=FALSE;
        if(icon){tray.uVersion=NOTIFYICON_VERSION_4;modernTray=Shell_NotifyIconW(NIM_SETVERSION,&tray)!=FALSE;}
    }
    void syncWindow(){
        DesktopLayer target;
        if(config.useDesktopLayer() && !layerFailed){
            if(layer.available())target=layer;
            else{
                auto now=GetTickCount64();
                target=desktopLayer(now>=probeAt);
                probeAt=now+30000;
            }
        }
        if(hud && GetParent(hud)==target.parent){
            layer=target;
            return;
        }
        // Explorer can reject direct child creation. Attach a hidden window
        // before its first frame, keeping the tray host independent of Explorer.
        auto create=[&](HWND parent){
            DWORD ex=WS_EX_LAYERED|WS_EX_NOACTIVATE|(parent?WS_EX_NOPARENTNOTIFY:WS_EX_TOOLWINDOW);
            if(config.passthrough)ex|=WS_EX_TRANSPARENT;
            HWND w=CreateWindowExW(ex,hudName,L"Evangelion HUD",WS_POPUP,
                                   0,0,0,0,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
            if(w && parent){
                SetWindowLongPtrW(w,GWL_STYLE,WS_CHILD|WS_CLIPSIBLINGS);
                SetParent(w,parent);
                if(GetParent(w)!=parent){DestroyWindow(w);w=nullptr;}
            }
            return w;
        };
        HWND replacement=create(target.parent);
        if(!replacement && target.parent){target={};replacement=create(nullptr);}
        if(!replacement)return;
        if(hud)DestroyWindow(hud);
        hud=replacement;
        layer=target;
        SetWindowLongPtrW(hud,GWLP_USERDATA,LONG_PTR(this));
    }
    void place(){
        if(placing)return;
        placing=true;
        cancelReveal();
        syncWindow();
        auto list=screens();
        if(!hud||list.empty()){placing=false;return;}
        Screen target=list.front();
        for(const auto& m:list)if(m.id==config.monitor)target=m;
        auto a=target.work;
        int size=std::min({MulDiv(320*config.scale,target.dpi,9600),int(a.right-a.left),int(a.bottom-a.top)});
        if(size>0&&screen.resize(size)){
            auto dest=anchor(a,size,config.corner,MulDiv(config.margin,target.dpi,96));
            position={dest.left,dest.top};
            POINT origin=position;
            if(layer.parent)MapWindowPoints(nullptr,layer.parent,&origin,1);
            auto style=GetWindowLongPtrW(hud,GWL_EXSTYLE);
            if(config.passthrough)style|=WS_EX_TRANSPARENT;else style&=~LONG_PTR(WS_EX_TRANSPARENT);
            SetWindowLongPtrW(hud,GWL_EXSTYLE,style);
            SetWindowPos(hud,layer.insertAfter(),origin.x,origin.y,size,size,SWP_NOACTIVATE|SWP_FRAMECHANGED);
        }
        BOOL enabled=TRUE;
        SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION,0,&enabled,0);
        anim=enabled&&config.animate;
        placing=false;
    }
    void present(){
        if(hidden||!hud||!screen.dc)return;
        POINT start{};
        SIZE size{screen.size,screen.size};
        BLENDFUNCTION alpha{AC_SRC_OVER,0,BYTE(config.brightness*255/100),AC_SRC_ALPHA};
        if(!UpdateLayeredWindow(hud,nullptr,layer.parent?nullptr:&position,&size,screen.dc,&start,0,&alpha,ULW_ALPHA)){
            RemovePropW(hud,frameProperty);
            if(layer.parent && !layerFailed){
                layerFailed=true;
                place();
                if(!layer.parent)present();
            }
            return;
        }
        // Only expose a window after Windows accepts its first frame.
        if(!IsWindowVisible(hud))ShowWindow(hud,SW_SHOWNOACTIVATE);
        SetPropW(hud,frameProperty,reinterpret_cast<HANDLE>(GetTickCount64()));
    }
    void frame(){
        if(!transition||hidden||newFrame.size()!=size_t(screen.size*screen.size)){
            KillTimer(host,Fade);transition=0;return;
        }
        Tick ms=GetTickCount64()-transition;
        unsigned duration=scrolling?360:170;
        if(ms>=duration){
            KillTimer(host,Fade);transition=0;
            std::copy(newFrame.begin(),newFrame.end(),screen.pixels);
        }else{
            unsigned a=unsigned(ms*256/duration),b=256-a;
            for(size_t i=0;i<newFrame.size();++i){
                uint32_t x=oldFrame[i],y=newFrame[i];
                if(x==y){screen.pixels[i]=y;continue;}
                constexpr uint32_t mask=0x00ff00ff;
                screen.pixels[i]=((((x&mask)*b+(y&mask)*a)>>8)&mask)|
                    ((((x>>8)&mask)*b+((y>>8)&mask)*a)&0xff00ff00);
            }
            // Roll only the history strip. All other sections stay in place.
            if(scrolling){
                int width=screen.size;
                int top=model.layout.bands?0:MulDiv(229,width,320);
                int bottom=MulDiv(model.layout.bands?53:275,width,320);
                double t=double(ms)/duration;
                int shift=int(std::round((bottom-top)*t*t*(3-2*t)));
                std::copy_n(oldFrame.data()+(top+shift)*width,(bottom-top-shift)*width,screen.pixels+top*width);
                std::copy_n(newFrame.data()+top*width,shift*width,screen.pixels+(bottom-shift)*width);
            }
        }
        present();
    }
    void cancelReveal(){
        KillTimer(host,Reveal);
        pendingParts.clear();
        nextPart=0;
    }
    void reveal(){
        if(hidden || newFrame.size()!=size_t(screen.size)*screen.size){
            cancelReveal();
            return;
        }
        // One timer for the next changed section. Combine overdue updates
        // into a single presentation if Windows delayed the timer.
        Tick elapsed=GetTickCount64()-stagedAt;
        bool changed=false;
        while(nextPart<pendingParts.size()){
            auto& part=pendingParts[nextPart];
            if(part.delayMs>elapsed && SetTimer(host,Reveal,UINT(part.delayMs-elapsed),nullptr))break;
            screen.reveal(part,newFrame);
            ++nextPart;
            changed=true;
        }
        if(nextPart==pendingParts.size())cancelReveal();
        if(changed)present();
    }
    void draw(bool crossfade=false,bool stagger=false,bool scroll=false){
        KillTimer(host,Fade);transition=0;
        scrolling=scroll;
        cancelReveal();
        if(hidden||!screen.pixels)return;
        const auto count=screen.size*screen.size;
        if(stagger && !crossfade){
            newFrame.resize(count);
            screen.render(model,config,newFrame.data());
            pendingParts=screen.changes(model.layout,newFrame);
            stagedAt=GetTickCount64();
            reveal();
            return;
        }
        if(crossfade&&anim)oldFrame.assign(screen.pixels,screen.pixels+count);
        screen.render(model,config);
        if(crossfade&&anim){
            newFrame.assign(screen.pixels,screen.pixels+count);
            transition=GetTickCount64();
            if(SetTimer(host,Fade,32,nullptr)) {frame();return;}
        }
        present();
    }
    void update(bool record=false,bool next=false){
        if(hidden&&!settings.window)return;
        auto now=GetTickCount64();
        auto current=worker.latest();
        bool stagger=record && lastSample && now-lastSample>=800 && now-lastSample<2000;
        if(record){
            if(now-lastSample>5000)for(auto& history:model.history)history.clear();
            lastSample=now;
        }
        applyWeather(current,weather,config,now);
        bool bands=model.layout.bands;
        bool move=model.update(config,std::move(current),now,record,next);
        auto strip=tracker.display(config,now,utcSeconds(),model.layout.graph!=Count,model.layout.held);
        bool changed=strip.key!=model.strip.key || strip.urgent!=model.strip.urgent;
        bool scroll=changed && bands==model.layout.bands && !strip.urgent && !model.strip.urgent;
        model.strip=std::move(strip);
        if(config.launches){
            wstring message;
            if(launchTask.valid())message=config.tr(L"Checking the launch schedule…");
            else if(!tracker.feed.ok||now-tracker.received>=2*LaunchTracker::hour)
                message=config.tr(L"Schedule unavailable. Retrying in an hour.");
            else message=format(config.tr(L"%u nearby  ·  %ls"),
                                unsigned(tracker.nearby),config.tr(tracker.stale(now)?L"Cached schedule":L"Schedule up to date"));
            if(settings.launchStatus!=message){settings.launchStatus=message;settings.sync();}
        }
        draw(move||changed,stagger,scroll);
    }
    template<typename T> static bool ready(std::future<T>& task){
        return task.valid()&&task.wait_for(std::chrono::seconds(0))==std::future_status::ready;
    }
    bool samePlace() const {
        return requested.lat==config.place.lat&&requested.lon==config.place.lon&&requested.name==config.place.name;
    }
    void web(){
        auto now=GetTickCount64();
        if(ready(launchTask))tracker.accept(launchTask.get(),now);
        if(config.launches && !launchTask.valid() && now>=tracker.refreshAt && (!hidden||settings.window)){
            tracker.refreshAt=now+LaunchTracker::hour;
            launchTask=std::async(std::launch::async,fetchLaunches,false);
        }
        for(size_t i=0;i<cityTasks.size();++i)
            if(ready(cityTasks[i]))settings.found(cityTasks[i].get(),i==1);
        if(ready(forecastTask)){
            auto report=forecastTask.get();
            if(samePlace()&&config.on(Weather)){
                if(report.error.empty()){
                    weather=report.weather;refreshAt=now+1200000;retries=0;
                    GetLocalTime(&settings.forecastTime);
                    settings.updateStatus({});
                }else{
                    refreshAt=now+60000u*(1u<<std::min(retries,4));retries++;
                    settings.updateStatus(L"Forecast unavailable. Retrying automatically.");
                }
                update();
            }
        }
        if(!config.on(Weather)){
            weather={};refreshAt=0;return;
        }
        if(!samePlace()){
            weather={};refreshAt=0;retries=0;
        }
        if(!forecastTask.valid() && now>=refreshAt && (!hidden||settings.window)){
            requested=config.place;
            settings.updateStatus(L"Updating forecast…");
            forecastTask=std::async(std::launch::async,forecast,requested);
        }
    }
    void change(){
        tip();
        dirty=true;SetTimer(host,SaveSoon,400,nullptr);
        if(!config.on(Weather))settings.updateStatus(L"Weather is off.");
        web();place();update();
        if(!hidden&&activeMask!=config.mask)worker.request(config.mask);
        activeMask=config.mask;
    }
    void showHud(){
        hidden=false;
        place();
        model.layout.settle(GetTickCount64());
        update();
        worker.request(config.mask);
    }
    void menu(){
        HMENU m=CreatePopupMenu(),corner=CreatePopupMenu();
        for(unsigned i=0;i<4;i++)AppendMenuW(corner,MF_STRING|(int(i)==config.corner?MF_CHECKED:0),CornerFirst+i,config.tr(corners[i]));
        AppendMenuW(m,MF_STRING,SettingsItem,config.tr(L"&Settings…"));
        SetMenuDefaultItem(m,SettingsItem,FALSE);
        AppendMenuW(m,MF_POPUP,UINT_PTR(corner),config.tr(L"&Corner"));
        AppendMenuW(m,MF_STRING|(config.passthrough?MF_CHECKED:0),ClickThrough,config.tr(L"Click t&hrough"));
        AppendMenuW(m,MF_STRING|(config.useDesktopLayer() && !layerFailed?MF_CHECKED:0),
                    BehindIcons,config.tr(L"Behind desktop &icons (experimental)"));
        AppendMenuW(m,MF_SEPARATOR,0,nullptr);
        AppendMenuW(m,MF_STRING,Hold,config.tr(model.layout.held?L"&Resume shuffle":L"&Hold layout"));
        AppendMenuW(m,MF_STRING,Next,config.tr(L"&Next reading"));
        AppendMenuW(m,MF_STRING,Hide,config.tr(hidden?L"S&how HUD":L"H&ide HUD"));
        AppendMenuW(m,MF_SEPARATOR,0,nullptr);
        AppendMenuW(m,MF_STRING,Notice,config.tr(L"&About && credits"));
        AppendMenuW(m,MF_STRING,Quit,config.tr(L"&Quit"));
        POINT pt{};GetCursorPos(&pt);SetForegroundWindow(host);
        UINT cmd=TrackPopupMenu(m,TPM_RETURNCMD|TPM_RIGHTBUTTON,pt.x,pt.y,0,host,nullptr);
        PostMessageW(host,WM_NULL,0,0);DestroyMenu(m);
        if(cmd==SettingsItem)settings.open(host,config);
        else if(cmd==Quit)DestroyWindow(host);
        else if(cmd==Notice){
            auto module=GetModuleHandleW(nullptr);
            auto res=FindResourceW(module,MAKEINTRESOURCEW(2),RT_RCDATA);
            wstring credits=L"Evangelion HUD   /   1.0\n";
            credits+=config.tr(L"Weather by Open-Meteo.com");
            credits+=L"  ·  CC BY 4.0\n";
            credits+=config.tr(L"City data by GeoNames");
            credits+=L"\nLaunch Library 2  ·  The Space Devs  ·  thespacedevs.com\n\n";
            if(res){
                auto p=static_cast<const char*>(LockResource(LoadResource(module,res)));
                if(p)for(DWORD i=0;i<SizeofResource(module,res);i++)credits.push_back(p[i]);
            }
            MessageBoxW(settings.window,credits.c_str(),config.tr(L"About Evangelion HUD"),MB_OK);
        }else if(cmd==Hide){
            if(hidden)showHud();
            else {hidden=true;cancelReveal();if(hud)ShowWindow(hud,SW_HIDE);}
        }else if(cmd==Hold){
            model.layout.held=!model.layout.held;
            model.layout.settle(GetTickCount64());draw();
        }else if(cmd==Next)update(false,true);
        else if(cmd){
            if(cmd==ClickThrough)config.passthrough=!config.passthrough;
            else if(cmd==BehindIcons){
                config.behindIcons=!config.useDesktopLayer()||layerFailed;
                if(config.behindIcons)config.passthrough=true;
                layerFailed=false;probeAt=0;
            }
            else if(cmd>=CornerFirst&&cmd<CornerFirst+4)config.corner=cmd-CornerFirst;
            change();if(settings.window)settings.build();
        }
    }
};
static LRESULT CALLBACK hudProc(HWND w,UINT m,WPARAM wp,LPARAM lp){
    auto app=reinterpret_cast<App*>(GetWindowLongPtrW(w,GWLP_USERDATA));
    if(!app)return DefWindowProcW(w,m,wp,lp);
    HWND host=app->host;
    switch(m){
    case WM_WINDOWPOSCHANGING:{
        auto pos=reinterpret_cast<WINDOWPOS*>(lp);
        pos->flags|=SWP_NOACTIVATE;
        if(!(pos->flags&SWP_NOZORDER))pos->hwndInsertAfter=app->layer.insertAfter();
        break;
    }
    case WM_MOUSEACTIVATE:return MA_NOACTIVATE;
    case WM_LBUTTONUP:PostMessageW(host,menuEvent,Next,0);return 0;
    case WM_RBUTTONUP:PostMessageW(host,menuEvent,0,0);return 0;
    case WM_CLOSE:
        if(!app->layer.parent){PostMessageW(host,WM_CLOSE,0,0);return 0;}
        break;
    case WM_NCDESTROY:
        RemovePropW(w,frameProperty);
        if(app->hud==w)app->hud=nullptr;
        break;
    }
    return DefWindowProcW(w,m,wp,lp);
}
static LRESULT CALLBACK hostProc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp){
    auto app=reinterpret_cast<App*>(GetWindowLongPtrW(hwnd,GWLP_USERDATA));
    if(msg==WM_NCCREATE){
        app=reinterpret_cast<App*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
        app->host=hwnd;
        SetWindowLongPtrW(hwnd,GWLP_USERDATA,LONG_PTR(app));
    }
    if(!app)return DefWindowProcW(hwnd,msg,wp,lp);
    auto& a=*app;
    if(msg==taskbarCreated){a.addIcon();a.probeAt=0;a.place();a.draw();return 0;}
    switch(msg){
    case WM_TIMER:
        if(wp==OneSecond){
            if(!a.icon)a.addIcon();
            if(!a.hud || (a.layer.parent && !a.layer.available()) ||
               (a.config.useDesktopLayer() && !a.layerFailed && !a.layer.parent && GetTickCount64()>=a.probeAt))
                a.place();
            a.web();
            if(!a.hidden)a.worker.request(a.config.mask);
        }else if(wp==SaveSoon)a.save();
        else if(wp==Fade)a.frame();
        else if(wp==Reveal)a.reveal();
        return 0;
    case WM_SETTINGCHANGE:case WM_DISPLAYCHANGE:case WM_DPICHANGED:
        if(a.hud&&!a.placing){a.place();a.draw();}
        return 0;
    case WM_POWERBROADCAST:
        if(wp==PBT_APMRESUMEAUTOMATIC){a.model.layout.settle(GetTickCount64());a.place();}
        return TRUE;
    case sampled:a.update(true);return 0;
    case trayEvent:
        if(LOWORD(lp)==(a.modernTray?WM_CONTEXTMENU:WM_RBUTTONUP))a.menu();
        else if(LOWORD(lp)==NIN_SELECT||LOWORD(lp)==NIN_KEYSELECT||(!a.modernTray&&LOWORD(lp)==WM_LBUTTONUP))a.settings.open(hwnd,a.config);
        return 0;
    case menuEvent:if(wp==Next)a.update(false,true);else a.menu();return 0;
    case openSettings:a.showHud();a.settings.open(hwnd,a.config);return 0;
    case changedMsg:a.change();return 0;
    case searchMsg:
        if(wp<a.cityTasks.size()&&!a.cityTasks[wp].valid())
            a.cityTasks[wp]=std::async(std::launch::async,searchPlaces,a.settings.searches[wp].query,a.config.language);
        return 0;
    case WM_ENDSESSION:if(wp)a.save();return 0;
    case WM_DESTROY:
        a.save();
        Shell_NotifyIconW(NIM_DELETE,&a.tray);
        if(a.settings.window)DestroyWindow(a.settings.window);
        if(a.hud)DestroyWindow(a.hud);
        PostQuitMessage(0);return 0;
    }
    return DefWindowProcW(hwnd,msg,wp,lp);
}

static int run(HINSTANCE module,bool settings){
    App a;
    a.settings.startup=StartupShortcut::currentUser();
    a.path=settingsPath(false);
    if(!loadConfig(a.path,a.config)){
        Config user;
        if(loadConfig(settingsPath(true),user)){a.config=user;a.path=settingsPath(true);}
    }
    taskbarCreated=RegisterWindowMessageW(L"TaskbarCreated");
    WNDCLASSW wc{};wc.hInstance=module;wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);
    wc.lpszClassName=hostName;wc.lpfnWndProc=hostProc;
    if(!RegisterClassW(&wc))return 1;
    wc.lpszClassName=hudName;wc.lpfnWndProc=hudProc;
    if(!RegisterClassW(&wc))return 1;
    if(!CreateWindowExW(WS_EX_TOOLWINDOW,hostName,L"Evangelion HUD tray",WS_POPUP,0,0,0,0,nullptr,nullptr,module,&a))return 1;
    a.place();
    if(!a.hud)return 1;
    a.activeMask=a.config.mask;
    a.addIcon();a.worker.start(a.host);a.worker.request(a.config.mask);
    a.web();a.draw();
    SetTimer(a.host,OneSecond,1000,nullptr);
    if(settings||!a.icon)a.settings.open(a.host,a.config);
    MSG msg{};
    while(GetMessageW(&msg,nullptr,0,0)>0){
        if(a.settings.window&&IsDialogMessageW(a.settings.window,&msg))continue;
        TranslateMessage(&msg);DispatchMessageW(&msg);
    }
    return 0;
}
}
int WINAPI wWinMain(HINSTANCE module,HINSTANCE,LPWSTR args,int){
    HANDLE single=CreateMutexW(nullptr,FALSE,L"Local\\EvangelionHUD.Windshield.v1");
    if(single&&GetLastError()==ERROR_ALREADY_EXISTS){
        if(HWND other=FindWindowW(hud::hostName,nullptr);other && !wcsstr(args,L"--startup")){
            DWORD pid=0;GetWindowThreadProcessId(other,&pid);AllowSetForegroundWindow(pid);
            PostMessageW(other,hud::openSettings,0,0);
        }
        CloseHandle(single);return 0;
    }
    INITCOMMONCONTROLSEX controls{sizeof(controls),ICC_BAR_CLASSES|ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&controls);
    Gdiplus::GdiplusStartupInput in;
    ULONG_PTR token{};
    if(Gdiplus::GdiplusStartup(&token,&in,nullptr)!=Gdiplus::Ok)return 1;
    int code=hud::run(module,wcsstr(args,L"--settings")!=nullptr);
    Gdiplus::GdiplusShutdown(token);
    if(single)CloseHandle(single);
    return code;
}
