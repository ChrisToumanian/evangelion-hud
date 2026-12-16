#include "hud.hpp"
#include <commdlg.h>
#include <shellapi.h>
#include <commctrl.h>
#include <dwmapi.h>

namespace hud {
namespace {
constexpr COLORREF bg=RGB(22,23,27),panel=RGB(39,41,47),fg=RGB(237,238,241),muted=RGB(176,182,191);
enum Control {
    Appearance=100, Readings, LocationTab, LaunchTab, AircraftTab, SatelliteTab, MarineTab, Done, ColorPick, Bright, Level, Corner, Monitor, Scale, Margin,
    Shuffle, Animate, Pass, Meter, Graph, UnitC, UnitF, City, Search, Matches, Selected, Status, DefaultColor,
    Warning, SwitchInterval, TrackLaunches, SpaceXOnly, HideEmpty, Radius, LaunchStatus, LanguagePick, Decorative, Startup, NowPlaying,
    GridWidth, GridHeight, WidthValue, HeightValue, ChangeLocation, HideStarlink, HideNorad, PublicIp, AirMap, SatelliteMap, MarineMap, HideStationary, MarineCredit, MetricStart=400
};
constexpr UINT refreshLanguage=WM_APP+22,refreshStartup=WM_APP+23;
constexpr wchar_t settingsClass[]=L"EvangelionHUD.Settings";
void fill(HDC dc,RECT r,COLORREF color){
    SetDCBrushColor(dc,color);
    FillRect(dc,&r,HBRUSH(GetStockObject(DC_BRUSH)));
}
void roundBox(HDC dc,RECT r,int diameter,COLORREF color){
    auto brush=SelectObject(dc,GetStockObject(DC_BRUSH)),pen=SelectObject(dc,GetStockObject(NULL_PEN));
    SetDCBrushColor(dc,color);
    RoundRect(dc,r.left,r.top,r.right,r.bottom,diameter,diameter);
    SelectObject(dc,brush);SelectObject(dc,pen);
}
wstring caption(HWND w){
    wchar_t s[256]{};
    GetWindowTextW(w,s,256);return s;
}
void populate(HWND combo,const wstring& text){
    SendMessageW(combo,CB_ADDSTRING,0,LPARAM(text.c_str()));
}
void choose(HWND combo,int i){SendMessageW(combo,CB_SETCURSEL,i,0);}
void title(HWND parent,int id,const wstring& text){
    auto w=GetDlgItem(parent,id);
    if(w&&caption(w)!=text)SetWindowTextW(w,text.c_str());
}
LRESULT CALLBACK procedure(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp){
    auto* s=reinterpret_cast<Settings*>(GetWindowLongPtrW(hwnd,GWLP_USERDATA));
    if(msg==WM_NCCREATE){
        s=static_cast<Settings*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
        s->window=hwnd;SetWindowLongPtrW(hwnd,GWLP_USERDATA,LONG_PTR(s));
    }
    if(!s)return DefWindowProcW(hwnd,msg,wp,lp);
    switch(msg){
    case WM_CREATE:{
        BOOL dark=TRUE;DwmSetWindowAttribute(hwnd,20,&dark,sizeof(dark));
        s->background=CreateSolidBrush(bg);s->input=CreateSolidBrush(panel);
        s->build();return 0;
    }
    case WM_ACTIVATE:
        // Let the first paint finish before checking the shell shortcut again.
        if(LOWORD(wp)!=WA_INACTIVE && s->tab==0)
            PostMessageW(hwnd,refreshStartup,0,0);
        break;
    case refreshStartup:
        if(s->tab==0){
            s->runAtStartup=s->startup.enabled();
            if(auto control=GetDlgItem(hwnd,Startup))InvalidateRect(control,nullptr,FALSE);
        }
        return 0;
    case refreshLanguage:
        s->build();SetFocus(GetDlgItem(hwnd,LanguagePick));return 0;
    case WM_DPICHANGED:{
        auto r=reinterpret_cast<RECT*>(lp);
        SetWindowPos(hwnd,nullptr,r->left,r->top,r->right-r->left,r->bottom-r->top,SWP_NOZORDER|SWP_NOACTIVATE);
        s->build();return 0;
    }
    case WM_ERASEBKGND:{
        RECT area{};GetClientRect(hwnd,&area);
        FillRect(HDC(wp),&area,s->background);return 1;
    }
    case WM_CTLCOLORSTATIC:case WM_CTLCOLORBTN:case WM_CTLCOLOREDIT:case WM_CTLCOLORLISTBOX:{
        auto dc=HDC(wp);
        bool field=msg==WM_CTLCOLOREDIT||msg==WM_CTLCOLORLISTBOX;
        SetBkColor(dc,field?panel:bg);SetTextColor(dc,field?fg:muted);
        return LRESULT(field?s->input:s->background);
    }
    case WM_DRAWITEM:
        s->paintItem(*reinterpret_cast<DRAWITEMSTRUCT*>(lp));return TRUE;
    case WM_HSCROLL:
        if(lp){
            int id=GetDlgCtrlID(HWND(lp));
            int* value=id==Bright?&s->cfg->brightness:id==GridWidth?&s->cfg->columns:id==GridHeight?&s->cfg->rows:nullptr;
            if(!value)return 0;
            int pos=int(SendMessageW(HWND(lp),TBM_GETPOS,0,0));
            if(pos==*value)return 0;
            *value=pos;
            s->sync();SendMessageW(s->owner,changedMsg,0,0);
        }
        return 0;
    case WM_COMMAND:
        if(LOWORD(wp)==IDCANCEL||LOWORD(wp)==Done){DestroyWindow(hwnd);return 0;}
        if(LOWORD(wp)==IDOK){
            if(s->tab==2&&GetFocus()==GetDlgItem(hwnd,City))s->action(Search,BN_CLICKED);
            else if(GetFocus()&&GetParent(GetFocus())==hwnd)SendMessageW(GetFocus(),BM_CLICK,0,0);
            return 0;
        }
        s->action(LOWORD(wp),HIWORD(wp));return 0;
    case WM_CLOSE:DestroyWindow(hwnd);return 0;
    case WM_DESTROY:
        DeleteObject(s->ui);DeleteObject(s->heading);DeleteObject(s->background);DeleteObject(s->input);
        s->ui=s->heading=nullptr;s->window=nullptr;return 0;
    }
    return DefWindowProcW(hwnd,msg,wp,lp);
}
void presentSettings(HWND window){
    if(IsIconic(window))ShowWindow(window,SW_RESTORE);
    // A tray app can be launched with SW_HIDE. An explicit user request to
    // open Settings must not inherit that first-ShowWindow startup hint.
    if(!IsWindowVisible(window))
        SetWindowPos(window,HWND_TOP,0,0,0,0,SWP_SHOWWINDOW|SWP_NOMOVE|SWP_NOSIZE);
    SetForegroundWindow(window);
    RedrawWindow(window,nullptr,nullptr,RDW_INVALIDATE|RDW_FRAME|RDW_ERASE|RDW_ALLCHILDREN|RDW_UPDATENOW);
}
}
void Settings::open(HWND parent,Config& settings,bool show){
    if(window){
        if(show)presentSettings(window);
        return;
    }
    owner=parent;cfg=&settings;tab=0;
    auto instance=GetModuleHandleW(nullptr);
    WNDCLASSW wc{};
    wc.hInstance=instance;wc.lpszClassName=settingsClass;wc.lpfnWndProc=procedure;
    wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);wc.hIcon=LoadIconW(instance,MAKEINTRESOURCEW(1));
    RegisterClassW(&wc);
    auto list=screens();
    auto screen=list.front();
    if(!cfg->monitor.empty())for(auto& item:list)if(item.id==cfg->monitor)screen=item;
    dpi=int(screen.dpi);
    DWORD style=WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX|WS_CLIPCHILDREN;
    RECT r{0,0,px(460),px(540)};
    AdjustWindowRectExForDpi(&r,style,FALSE,0,dpi);
    int w=r.right-r.left,h=r.bottom-r.top;
    auto a=screen.work;
    int x=a.left+std::max(0L,(a.right-a.left-w)/2);
    int y=a.top+std::max(0L,(a.bottom-a.top-h)/2);
    CreateWindowExW(0,settingsClass,L"Evangelion HUD",style,x,y,w,h,nullptr,nullptr,instance,this);
    if(window&&show){
        presentSettings(window);
        SetFocus(GetDlgItem(window,Appearance));
    }
}
void Settings::build(){
    // WM_SETREDRAW(TRUE) sets WS_VISIBLE even during WM_CREATE. Only
    // suspend and restore painting for an already visible settings window.
    const bool visible=IsWindowVisible(window);
    if(visible)SendMessageW(window,WM_SETREDRAW,FALSE,0);
    SetWindowTextW(window,(wstring(L"Evangelion HUD   /   ")+cfg->tr(L"Settings")).c_str());
    while(HWND child=GetWindow(window,GW_CHILD))DestroyWindow(child);
    DeleteObject(ui);DeleteObject(heading);
    dpi=GetDpiForWindow(window);
    ui=CreateFontW(-px(14),0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,cfg->locale().font);
    heading=CreateFontW(-px(14),0,0,0,FW_SEMIBOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,cfg->locale().font);
    auto child=[&](const wchar_t* cls,int id,const wstring& label,int x,int y,int w,int h,DWORD style){
        auto handle=CreateWindowExW(0,cls,label.c_str(),WS_CHILD|WS_VISIBLE|style,
            px(x),px(y),px(w),px(h),window,HMENU(INT_PTR(id)),GetModuleHandleW(nullptr),nullptr);
        SendMessageW(handle,WM_SETFONT,WPARAM(ui),0);return handle;
    };
    auto button=[&](int id,const wstring& text,int x,int y,int w,int h=37){
        return child(L"BUTTON",id,text,x,y,w,h,WS_TABSTOP|BS_OWNERDRAW);
    };
    auto text=[&](const wstring& str,int x,int y,int w,int h=22,int id=-1){
        child(L"STATIC",id,str,x,y,w,h,SS_NOPREFIX);
    };
    auto combo=[&](int id,int x,int y,int width){
        return child(L"COMBOBOX",id,L"",x,y,width,210,WS_TABSTOP|WS_VSCROLL|CBS_DROPDOWNLIST|CBS_HASSTRINGS);
    };
    auto tr=[&](const wchar_t* key){return cfg->tr(key);};
    auto locationSearch=[&](int y){
        auto input=child(L"EDIT",City,lookup.query,20,y,301,34,ES_AUTOHSCROLL|WS_BORDER|WS_TABSTOP);
        SendMessageW(input,EM_SETLIMITTEXT,100,0);
        button(Search,tr(L"Search"),331,y-1,109,36);
        auto cities=combo(Matches,20,y+45,420);
        populate(cities,tr(lookup.results.empty()?L"Search to choose a new location":L"Choose a location"));
        for(const auto& p:lookup.results)populate(cities,p.name+p.region);
        choose(cities,0);
    };
    button(Appearance,tr(L"Appearance"),6,16,78);
    button(Readings,tr(L"Readings"),84,16,64);
    button(LocationTab,tr(L"Location"),148,16,62);
    button(LaunchTab,tr(L"Launches"),210,16,65);
    button(AircraftTab,tr(L"Aircraft"),275,16,54);
    button(SatelliteTab,tr(L"Satellites"),329,16,67);
    button(MarineTab,tr(L"Marine"),396,16,58);
    if(tab==0){
        text(tr(L"Primary color"),20,58,155);
        button(ColorPick,tr(L"Choose color"),20,78,134,36);
        button(DefaultColor,tr(L"Reset"),160,78,72,36);
        text(tr(L"Brightness"),245,58,130);
        text(L"",398,58,48,22,Level);
        auto track=child(TRACKBAR_CLASSW,Bright,L"",240,81,204,32,WS_TABSTOP|TBS_HORZ|TBS_NOTICKS);
        SendMessageW(track,TBM_SETRANGE,TRUE,MAKELPARAM(20,100));
        SendMessageW(track,TBM_SETPOS,TRUE,cfg->brightness);
        text(tr(L"Monitor"),20,118,180);text(tr(L"Anchor corner"),245,118,182);
        displays=screens();
        auto mon=combo(Monitor,20,138,204);populate(mon,tr(L"Primary display"));
        int selected=0;
        for(size_t i=0;i<displays.size();i++){
            auto& s=displays[i];
            populate(mon,format(tr(L"Display %u   ·   %ld × %ld"),unsigned(i+1),s.work.right-s.work.left,s.work.bottom-s.work.top));
            if(s.id==cfg->monitor)selected=int(i)+1;
        }
        choose(mon,selected);
        auto corner=combo(Corner,245,138,195);
        for(auto label:corners)populate(corner,tr(label));
        choose(corner,cfg->corner);
        text(tr(L"HUD size"),20,169,180);text(tr(L"Edge margin"),245,169,182);
        auto size=combo(Scale,20,189,204);
        int pos=0;
        for(auto scale:scales){
            populate(size,format(L"%d%%    ·    %d px",scale,320*scale/100));
            if(scale==cfg->scale)choose(size,pos);
            pos++;
        }
        auto margin=combo(Margin,245,189,195);
        for(int v=0;v<=120;v+=5)populate(margin,format(L"%d px",v));
        choose(margin,cfg->margin/5);
        auto dimension=[&](int id,int readout,const wchar_t* label,int x,int w,int value){
            text(label,x,220,54,20);
            child(L"STATIC",readout,L"",x+54,220,w-54,20,SS_RIGHT|SS_NOPREFIX|SS_CENTERIMAGE);
            auto slider=child(TRACKBAR_CLASSW,id,label,x-4,240,w+8,25,WS_TABSTOP|TBS_HORZ|TBS_AUTOTICKS);
            SendMessageW(slider,TBM_SETRANGE,TRUE,MAKELPARAM(1,maxGrid));
            SendMessageW(slider,TBM_SETPAGESIZE,0,1);
            SendMessageW(slider,TBM_SETPOS,TRUE,value);
        };
        dimension(GridWidth,WidthValue,tr(L"Width"),20,204,cfg->columns);
        dimension(GridHeight,HeightValue,tr(L"Height"),245,195,cfg->rows);
        text(tr(L"Switching pace"),20,271,204);
        auto interval=combo(SwitchInterval,245,266,195);
        for(int i=0;i<int(std::size(switchIntervals));++i){
            int seconds=switchIntervals[i];
            populate(interval,seconds==originalSwitchSeconds?tr(L"~4 s per shuffle (original)"):
                     seconds<60?format(tr(L"~%d s per shuffle"),seconds):format(tr(L"~%d min per shuffle"),seconds/60));
            if(seconds==cfg->switchSeconds)choose(interval,i);
        }
        button(Shuffle,tr(L"Shuffle sections"),20,300,420,32);
        button(Animate,tr(L"Fade between readings"),20,338,420,32);
        button(Pass,tr(L"Let clicks pass through the HUD"),20,376,420,32);
        button(Decorative,tr(L"Decorative Japanese text"),20,414,420,32);
        runAtStartup=startup.enabled();
        button(Startup,tr(L"Run at startup"),20,452,420,32);
    }else if(tab==1){
        auto option=[&](int id,const wchar_t* key,int col,int row){
            button(id,tr(key),20+215*col,59+29*row,205,27);
        };
        auto reading=[&](Metric id,int col,int row){
            option(MetricStart+id,names[id],col,row);
        };
        reading(Aircraft,0,0);reading(Satellites,1,0);
        reading(SystemInfo,0,1);reading(Weekly,1,1);
        for(int i=0;i<Weather;i++)reading(Metric(i),i%2,2+i/2);
        reading(LocalDate,0,8);
        option(NowPlaying,L"Now playing",1,8);
        reading(Weather,0,9);
        option(TrackLaunches,L"Rocket launches",1,9);
        reading(Temperatures,0,10);reading(Fans,1,10);
        reading(Adapter,0,11);option(PublicIp,L"Public IP",1,11);
        option(Meter,L"Segment meter",0,12);
        option(Graph,L"History graph",1,12);
        reading(Marine,0,13);option(HideStationary,L"Hide stationary vessels",1,13);
        text(L"",20,464,426,22,Warning);
    }else if(tab==2){
        text(tr(L"Current location"),20,65,155);
        text(L"",178,65,262,22,Selected);
        text(tr(L"Weather, launches, aircraft, satellites and vessels share this location."),20,90,420,40);
        text(tr(L"Find a city or postal code"),20,132,420);
        locationSearch(156);
        text(L"",20,233,420,46,Status);
        button(MetricStart+Weather,tr(L"Show local weather"),20,282,420,34);
        button(MetricStart+Weekly,tr(names[Weekly]),20,323,420,34);
        text(tr(L"Open-Meteo receives searches and weather coordinates, adsb.lol receives flight coordinates and Open Waters receives the marine search area. Launch and satellite distances stay local."),20,378,420,110);
    }else if(tab==4 || tab==5 || tab==6){
        Metric id=tab==4?Aircraft:tab==5?Satellites:Marine;
        button(MetricStart+id,tr(names[id]),20,65,420,34);
        text(tr(L"Current location"),20,118,155);
        text(L"",178,118,262,22,Selected);
        button(ChangeLocation,tr(L"Change location"),20,148,420,34);
        text(L"",20,tab==5?306:tab==6?270:246,420,38,Status);
        if(tab==6){
            button(HideStationary,tr(L"Hide stationary vessels"),20,190,420,34);
            button(MarineMap,tr(L"City and coastline map"),20,230,420,34);
            text(tr(L"Up to 10 vessels within 50 miles. Refreshes every five minutes while visible."),20,310,420,54);
            text(tr(L"Open Waters AIS receives the search area. For personal, noncommercial display only."),20,368,420,63);
            button(MarineCredit,L"Data: AISHub contributors   ·   www.aishub.net ↗",20,438,420,34);
        }else if(tab==5){
            button(HideStarlink,tr(L"Hide Starlink"),20,190,420,34);
            button(HideNorad,tr(L"Hide NORAD-only satellites"),20,230,420,34);
            button(SatelliteMap,tr(L"Ground map with cities"),20,270,420,34);
            text(tr(L"The 10 nearest satellites above the horizon. Positions are estimated locally every five seconds while visible."),20,343,420,62);
            text(tr(L"CelesTrak supplies orbit data every six hours. Your coordinates stay on this PC for orbit calculations."),20,405,420,78);
        }else{
            button(AirMap,tr(L"City and coastline map"),20,190,420,34);
            text(tr(L"Up to 10 aircraft within 25 miles. Positions refresh every five minutes while the grid is visible."),20,304,420,66);
            text(tr(L"adsb.lol receives the selected coordinates. The time shown is local to your PC. For display only."),20,378,420,96);
        }
    }else{
        button(TrackLaunches,tr(L"Show nearby launches"),20,65,420);
        text(tr(L"Current location"),20,113,155);
        text(L"",178,113,262,22,Selected);
        button(ChangeLocation,tr(L"Change location"),20,145,420,34);
        text(tr(L"Search radius"),20,227,155);
        auto radius=combo(Radius,178,222,262);
        for(int i=0;i<int(std::size(launchRadii));++i){
            populate(radius,format(tr(L"%d miles"),launchRadii[i]));
            if(cfg->launchRadius==launchRadii[i])choose(radius,i);
        }
        button(SpaceXOnly,tr(L"SpaceX only"),20,261,420);
        button(HideEmpty,tr(L"Hide strip when no launches match"),20,306,420);
        text(L"",20,353,420,39,LaunchStatus);
        text(tr(L"Hourly updates from The Space Devs. Times follow your PC clock. Red marks the final 10 minutes of a confirmed countdown."),20,394,420,50);
    }
    text(tr(L"Language"),20,502,76);
    auto language=combo(LanguagePick,98,497,116);
    for(auto& item:locales)populate(language,item.name);
    choose(language,int(cfg->language));
    button(UnitC,L"°C",230,492,42,34);
    button(UnitF,L"°F",274,492,42,34);
    button(Done,tr(L"Done"),334,492,106,34);
    sync();
    if(visible){
        SendMessageW(window,WM_SETREDRAW,TRUE,0);
        RedrawWindow(window,nullptr,nullptr,RDW_INVALIDATE|RDW_ERASE|RDW_ALLCHILDREN);
    }
}
bool Settings::checked(int id)const{
    switch(id){
    case Startup:return runAtStartup;
    case NowPlaying:return cfg->nowPlaying;
    case PublicIp:return cfg->publicIp && cfg->on(Adapter);
    case Decorative:return cfg->decorativeJapanese;
    case Shuffle:return cfg->shuffle;
    case Animate:return cfg->animate;
    case Pass:return cfg->passthrough;
    case Meter:return cfg->meter;
    case Graph:return cfg->graph;
    case UnitC:return !cfg->fahrenheit;
    case UnitF:return cfg->fahrenheit;
    case HideStarlink:return cfg->hideStarlink;
    case HideNorad:return cfg->hideNorad;
    case AirMap:return cfg->aircraftMap;
    case SatelliteMap:return cfg->satelliteMap;
    case MarineMap:return cfg->marineMap;
    case HideStationary:return cfg->hideStationary;
    case TrackLaunches:return cfg->launches;
    case SpaceXOnly:return cfg->spaceXOnly;
    case HideEmpty:return cfg->hideEmptyLaunches;
    default:return id>=MetricStart&&id<MetricStart+Count&&cfg->on(Metric(id-MetricStart));
    }
}
void Settings::sync(){
    if(!window)return;
    title(window,Level,format(L"%d%%",cfg->brightness));
    if(tab==0 && !displays.empty()){
        auto target=displays.front();
        for(const auto& display:displays)if(display.id==cfg->monitor)target=display;
        auto grid=fitGrid(target,*cfg);
        auto value=[](int requested,int actual,int pixels){
            return requested==actual?format(L"%d×  ·  %d px",actual,pixels):
                                     format(L"%d× → %d× · %d px",requested,actual,pixels);
        };
        title(window,WidthValue,value(cfg->columns,grid.columns,grid.width()));
        title(window,HeightValue,value(cfg->rows,grid.rows,grid.height()));
    }
    const auto& place=cfg->place;
    title(window,Selected,place.name+place.region);
    if(tab==1)EnableWindow(GetDlgItem(window,PublicIp),cfg->on(Adapter));
    if(tab<2)return;
    wstring message;
    if(tab==2 && lookup.searching)message=cfg->tr(L"Looking up cities…");
    else if(tab==2 && !lookup.notice.empty())message=cfg->tr(lookup.notice);
    else if(tab==6)message=cfg->on(Marine)?marineStatus:cfg->tr(L"Tracker off.");
    else if(tab==5)message=cfg->on(Satellites)?satelliteStatus:cfg->tr(L"Tracker off.");
    else if(tab==4)message=cfg->on(Aircraft)?aircraftStatus:cfg->tr(L"Tracker off.");
    else if(tab==3)message=cfg->launches?launchStatus:cfg->tr(L"Tracker off.");
    else if(!cfg->wantsWeather())message=cfg->tr(L"Weather is off.");
    else if(!status.empty())message=cfg->tr(status);
    else if(forecastTime.wYear)message=format(cfg->tr(L"Forecast updated at %02d:%02d. Hourly updates. Rain shows each day's highest hourly chance."),forecastTime.wHour,forecastTime.wMinute);
    title(window,tab==3?LaunchStatus:Status,message);
    if(auto button=GetDlgItem(window,Search))EnableWindow(button,!lookup.searching);
}
void Settings::updateStatus(wstring text){status=std::move(text);sync();}
void Settings::found(Report reply){
    auto& results=lookup.results;
    lookup.searching=false;results=std::move(reply.matches);
    lookup.notice=results.empty()?reply.error:L"Choose a matching city from the list.";
    if(window&&tab==2){
        auto list=GetDlgItem(window,Matches);
        SendMessageW(list,CB_RESETCONTENT,0,0);
        populate(list,cfg->tr(results.empty()?L"No results":L"Choose a location"));
        for(const auto& p:results)populate(list,p.name+p.region);
        choose(list,0);sync();
        if(!results.empty()&&GetForegroundWindow()==window){
            SetFocus(list);SendMessageW(list,CB_SHOWDROPDOWN,TRUE,0);
        }
    }
}
void Settings::action(int id,int code){
    if(id==City&&code==EN_CHANGE){
        lookup.query=caption(GetDlgItem(window,City));return;
    }
    if(id==ChangeLocation && code==BN_CLICKED){
        tab=2;build();SetFocus(GetDlgItem(window,City));return;
    }
    if(id>=Appearance&&id<=MarineTab&&code==BN_CLICKED){
        tab=id-Appearance;build();SetFocus(GetDlgItem(window,id));return;
    }
    if(code==CBN_SELCHANGE){
        int selected=int(SendDlgItemMessageW(window,id,CB_GETCURSEL,0,0));
        if(selected<0)return;
        switch(id){
        case LanguagePick:
            if(selected>=int(std::size(locales))||selected==int(cfg->language))return;
            cfg->language=Language(selected);
            // Let the combo finish handling the selection before destroying it.
            PostMessageW(window,refreshLanguage,0,0);
            break;
        case Corner:cfg->corner=selected;break;
        case Scale:cfg->scale=scales[selected];break;
        case SwitchInterval:cfg->switchSeconds=switchIntervals[selected];break;
        case Radius:cfg->launchRadius=launchRadii[selected];break;
        case Margin:cfg->margin=selected*5;break;
        case Monitor:cfg->monitor=selected?displays.at(selected-1).id:L"";break;
        case Matches:
            if(!selected||selected>int(lookup.results.size()))return;
            lookup.notice.clear();
            cfg->place=lookup.results[selected-1];
            if(cfg->wantsWeather())status=L"Updating forecast…";
            break;
        default:return;
        }
    }else if(code==BN_CLICKED){
        switch(id){
        case ColorPick:{
            static COLORREF colors[16]{orange,RGB(255,174,42),RGB(129,228,242),RGB(114,252,160),RGB(242,76,52)};
            CHOOSECOLORW c{};c.lStructSize=sizeof(c);c.hwndOwner=window;c.rgbResult=cfg->color;
            c.lpCustColors=colors;c.Flags=CC_RGBINIT|CC_FULLOPEN;
            if(!ChooseColorW(&c))return;
            cfg->color=c.rgbResult;break;
        }
        case DefaultColor:cfg->color=orange;break;
        case Startup:{
            const bool requested=!runAtStartup;
            const bool changed=startup.setEnabled(requested);
            runAtStartup=startup.enabled();
            InvalidateRect(GetDlgItem(window,Startup),nullptr,FALSE);
            if(!changed || runAtStartup!=requested)
                MessageBoxW(window,cfg->tr(L"Could not update the startup shortcut. Check Evangelion HUD.lnk in shell:startup."),
                            L"Evangelion HUD",MB_OK|MB_ICONWARNING);
            return;
        }
        case Decorative:cfg->decorativeJapanese=!cfg->decorativeJapanese;break;
        case Shuffle:cfg->shuffle=!cfg->shuffle;break;
        case Animate:cfg->animate=!cfg->animate;break;
        case Pass:cfg->passthrough=!cfg->passthrough;break;
        case Meter:cfg->meter=!cfg->meter;break;
        case Graph:cfg->graph=!cfg->graph;break;
        case NowPlaying:cfg->nowPlaying=!cfg->nowPlaying;break;
        case PublicIp:cfg->publicIp=!cfg->publicIp;break;
        case UnitC:case UnitF:
            if(checked(id))return;
            cfg->fahrenheit=id==UnitF;
            break;
        case HideStarlink:cfg->hideStarlink=!cfg->hideStarlink;break;
        case HideNorad:cfg->hideNorad=!cfg->hideNorad;break;
        case AirMap:cfg->aircraftMap=!cfg->aircraftMap;break;
        case SatelliteMap:cfg->satelliteMap=!cfg->satelliteMap;break;
        case MarineMap:cfg->marineMap=!cfg->marineMap;break;
        case HideStationary:cfg->hideStationary=!cfg->hideStationary;break;
        case MarineCredit:ShellExecuteW(window,L"open",L"https://www.aishub.net/",nullptr,nullptr,SW_SHOWNORMAL);return;
        case TrackLaunches:cfg->launches=!cfg->launches;break;
        case SpaceXOnly:cfg->spaceXOnly=!cfg->spaceXOnly;break;
        case HideEmpty:cfg->hideEmptyLaunches=!cfg->hideEmptyLaunches;break;
        case Search:
            if(lookup.searching)return;
            lookup.query=caption(GetDlgItem(window,City));
            if(lookup.query.size()<2){lookup.notice=L"Enter at least two characters.";sync();return;}
            lookup.searching=true;sync();PostMessageW(owner,searchMsg,0,0);return;
        default:
            if(id<MetricStart||id>=MetricStart+Count)return;
            if(cfg->mask==bit(Metric(id-MetricStart))){
                wstring msg=cfg->tr(L"Keep at least one reading on.");
                title(window,Warning,msg);title(window,Status,msg);return;
            }
            title(window,Warning,L"");
            cfg->mask^=bit(Metric(id-MetricStart));break;
        }
    }else return;
    sync();SendMessageW(owner,changedMsg,0,0);
    RedrawWindow(window,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN);
}
void Settings::paintItem(const DRAWITEMSTRUCT& item){
    auto dc=item.hDC;auto r=item.rcItem;
    int id=item.CtlID;
    bool tabButton=id>=Appearance&&id<=MarineTab,active=tabButton&&id==Appearance+tab;
    if(id==UnitC||id==UnitF)active=checked(id);
    bool toggle=(id>=HideStarlink&&id<=HideStationary)||id==NowPlaying||id==Startup||id==Decorative||(id>=Shuffle&&id<=Graph)||(id>=TrackLaunches&&id<=HideEmpty)||id>=MetricStart;
    bool solid=id==Done||id==Search;
    COLORREF accent=orange;
    fill(dc,r,bg);
    auto color=solid?accent:tabButton&&!active?bg:panel;
    if(item.itemState&ODS_SELECTED)color=RGB(88,75,63);
    roundBox(dc,r,px(7),color);
    auto old=SelectObject(dc,solid||active?heading:ui);
    SetBkMode(dc,TRANSPARENT);
    SetTextColor(dc,(item.itemState&ODS_DISABLED)?muted:solid?bg:active?accent:tabButton?muted:fg);
    auto label=caption(item.hwndItem);
    UINT flags=DT_VCENTER|DT_SINGLELINE|DT_NOPREFIX|DT_CENTER;
    if(toggle){
        int mid=r.bottom/2,x=r.right-px(48);
        bool on=checked(id);
        roundBox(dc,{x,mid-px(10),x+px(36),mid+px(10)},px(20),on?accent:RGB(91,96,107));
        int knob=x+(on?px(19):px(3));
        roundBox(dc,{knob,mid-px(7),knob+px(14),mid+px(7)},px(14),on?bg:fg);
        flags&=~DT_CENTER;r.left+=px(12);r.right=x-px(4);
    }else if(id==ColorPick){
        auto c=cfg->color;
        roundBox(dc,{px(10),px(7),px(38),r.bottom-px(7)},px(5),c);
        r.left=px(35);label=format(L"#%02X%02X%02X",GetRValue(c),GetGValue(c),GetBValue(c));
    }
    HFONT fitted=nullptr;
    if(tabButton || toggle){
        SIZE bounds{};
        GetTextExtentPoint32W(dc,label.c_str(),int(label.size()),&bounds);
        int available=r.right-r.left-px(6);
        LOGFONTW font{};
        if(bounds.cx>available && GetObjectW(solid||active?heading:ui,sizeof(font),&font)){
            font.lfHeight=MulDiv(font.lfHeight,available,bounds.cx);
            fitted=CreateFontIndirectW(&font);
            if(fitted)SelectObject(dc,fitted);
        }
    }
    DrawTextW(dc,label.c_str(),-1,&r,flags);
    if(active)fill(dc,{0,r.bottom-px(2),r.right,r.bottom},accent);
    if(item.itemState&ODS_FOCUS){
        RECT focus=item.rcItem;InflateRect(&focus,-2,-2);DrawFocusRect(dc,&focus);
    }
    SelectObject(dc,old);
    if(fitted)DeleteObject(fitted);
}
}
