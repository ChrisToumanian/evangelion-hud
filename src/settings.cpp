#include "hud.hpp"
#include <commdlg.h>
#include <commctrl.h>
#include <dwmapi.h>

namespace hud {
namespace {
constexpr COLORREF bg=RGB(22,23,27),panel=RGB(39,41,47),fg=RGB(237,238,241),muted=RGB(176,182,191);
enum Control {
    Appearance=100, Readings, Forecast, LaunchTab, Done, ColorPick, Bright, Level, Corner, Monitor, Scale, Margin,
    Shuffle, Animate, Pass, Meter, Graph, Imperial, City, Search, Matches, Selected, Status, DefaultColor,
    Warning, SwitchInterval, TrackLaunches, SpaceXOnly, HideEmpty, Radius, LaunchStatus, LanguagePick, Decorative, Startup, MetricStart=400
};
constexpr UINT refreshLanguage=WM_APP+22;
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
        if(LOWORD(wp)!=WA_INACTIVE && s->tab==0){
            s->runAtStartup=s->startup.enabled();
            if(auto control=GetDlgItem(hwnd,Startup))InvalidateRect(control,nullptr,FALSE);
        }
        break;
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
        if(HWND(lp)==GetDlgItem(hwnd,Bright)){
            s->cfg->brightness=int(SendMessageW(HWND(lp),TBM_GETPOS,0,0));
            s->sync();SendMessageW(s->owner,changedMsg,0,0);
        }
        return 0;
    case WM_COMMAND:
        if(LOWORD(wp)==IDCANCEL||LOWORD(wp)==Done){DestroyWindow(hwnd);return 0;}
        if(LOWORD(wp)==IDOK){
            if(s->tab>=2&&GetFocus()==GetDlgItem(hwnd,City))s->action(Search,BN_CLICKED);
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
}
void Settings::open(HWND parent,Config& settings,bool show){
    if(window){
        ShowWindow(window,SW_RESTORE);SetForegroundWindow(window);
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
    if(window&&show){ShowWindow(window,SW_SHOWNORMAL);SetForegroundWindow(window);SetFocus(GetDlgItem(window,Appearance));}
}
void Settings::build(){
    SendMessageW(window,WM_SETREDRAW,FALSE,0);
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
        auto& lookup=searches[tab==3];
        auto input=child(L"EDIT",City,lookup.query,20,y,301,34,ES_AUTOHSCROLL|WS_BORDER|WS_TABSTOP);
        SendMessageW(input,EM_SETLIMITTEXT,100,0);
        button(Search,tr(L"Search"),331,y-1,109,36);
        auto cities=combo(Matches,20,y+45,420);
        populate(cities,tr(lookup.results.empty()?L"Search to choose a new location":L"Choose a location"));
        for(const auto& p:lookup.results)populate(cities,p.name+p.region);
        choose(cities,0);
    };
    button(Appearance,tr(L"Appearance"),20,16,120);
    button(Readings,tr(L"Readings"),140,16,100);
    button(Forecast,tr(L"Weather"),240,16,96);
    button(LaunchTab,tr(L"Launches"),336,16,104);
    if(tab==0){
        text(tr(L"Primary color"),20,68,155);
        button(ColorPick,tr(L"Choose color"),20,91,134,36);
        button(DefaultColor,tr(L"Reset"),160,91,72,36);
        text(tr(L"Brightness"),245,68,130);
        text(L"",398,68,48,22,Level);
        auto track=child(TRACKBAR_CLASSW,Bright,L"",240,94,204,32,WS_TABSTOP|TBS_HORZ|TBS_NOTICKS);
        SendMessageW(track,TBM_SETRANGE,TRUE,MAKELPARAM(20,100));
        SendMessageW(track,TBM_SETPOS,TRUE,cfg->brightness);
        text(tr(L"Monitor"),20,140,180);text(tr(L"Anchor corner"),245,140,182);
        displays=screens();
        auto mon=combo(Monitor,20,163,204);populate(mon,tr(L"Primary display"));
        int selected=0;
        for(size_t i=0;i<displays.size();i++){
            auto& s=displays[i];
            populate(mon,format(tr(L"Display %u   ·   %ld × %ld"),unsigned(i+1),s.work.right-s.work.left,s.work.bottom-s.work.top));
            if(s.id==cfg->monitor)selected=int(i)+1;
        }
        choose(mon,selected);
        auto corner=combo(Corner,245,163,195);
        for(auto label:corners)populate(corner,tr(label));
        choose(corner,cfg->corner);
        text(tr(L"HUD size"),20,201,180);text(tr(L"Edge margin"),245,201,182);
        auto size=combo(Scale,20,224,204);
        int pos=0;
        for(auto scale:scales){
            populate(size,format(L"%d%%    ·    %d px",scale,320*scale/100));
            if(scale==cfg->scale)choose(size,pos);
            pos++;
        }
        auto margin=combo(Margin,245,224,195);
        for(int v=0;v<=120;v+=5)populate(margin,format(L"%d px",v));
        choose(margin,cfg->margin/5);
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
        text(tr(L"Choose which readings can appear in the grid."),20,73,420);
        for(int i=0;i<Weather;i++)button(MetricStart+i,tr(names[i]),20+215*(i%2),104+44*(i/2),205);
        button(MetricStart+Weather,tr(L"Weather"),20,368,205);
        button(TrackLaunches,tr(L"Rocket launches"),235,368,205);
        button(Meter,tr(L"Segment meter"),20,420,205);
        button(Graph,tr(L"History graph"),235,420,205);
        text(L"",20,464,426,22,Warning);
    }else if(tab==2){
        button(MetricStart+Weather,tr(L"Show local weather"),20,71,420);
        text(tr(L"Current location"),20,126,155);
        text(L"",178,126,262,22,Selected);
        text(tr(L"Find a city or postal code"),20,168,414);
        locationSearch(193);
        button(Imperial,tr(L"Use Fahrenheit (°F)"),20,288,420);
        text(L"",20,343,420,46,Status);
        text(tr(L"Weather data by Open-Meteo. Search sends your query, and forecasts use the selected city's coordinates."),20,388,420,53);
    }else{
        button(TrackLaunches,tr(L"Show nearby launches"),20,65,420);
        text(tr(L"City or ZIP code"),20,113,155);
        text(L"",178,113,262,22,Selected);
        locationSearch(139);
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
    text(tr(L"Language"),20,502,99);
    auto language=combo(LanguagePick,120,497,190);
    for(auto& item:locales)populate(language,item.name);
    choose(language,int(cfg->language));
    button(Done,tr(L"Done"),334,492,106,34);
    sync();
    SendMessageW(window,WM_SETREDRAW,TRUE,0);
    RedrawWindow(window,nullptr,nullptr,RDW_INVALIDATE|RDW_ERASE|RDW_ALLCHILDREN);
}
bool Settings::checked(int id)const{
    switch(id){
    case Startup:return runAtStartup;
    case Decorative:return cfg->decorativeJapanese;
    case Shuffle:return cfg->shuffle;
    case Animate:return cfg->animate;
    case Pass:return cfg->passthrough;
    case Meter:return cfg->meter;
    case Graph:return cfg->graph;
    case Imperial:return cfg->fahrenheit;
    case TrackLaunches:return cfg->launches;
    case SpaceXOnly:return cfg->spaceXOnly;
    case HideEmpty:return cfg->hideEmptyLaunches;
    default:return id>=MetricStart&&id<MetricStart+Count&&cfg->on(Metric(id-MetricStart));
    }
}
void Settings::sync(){
    if(!window)return;
    title(window,Level,format(L"%d%%",cfg->brightness));
    auto& lookup=searches[tab==3];
    title(window,Selected,tab==3?cfg->launchPlace.name+cfg->launchPlace.region:cfg->place.name);
    if(tab<2)return;
    wstring message;
    if(lookup.searching)message=cfg->tr(L"Looking up cities…");
    else if(!lookup.notice.empty())message=cfg->tr(lookup.notice);
    else if(tab==3)message=cfg->launches?launchStatus:cfg->tr(L"Tracker off. Search for a city or ZIP code to enable it.");
    else if(!cfg->on(Weather))message=cfg->tr(L"Weather is off.");
    else if(!status.empty())message=cfg->tr(status);
    else if(forecastTime.wYear)message=format(cfg->tr(L"Forecast updated at %02d:%02d. Rain shows today's highest hourly chance."),forecastTime.wHour,forecastTime.wMinute);
    title(window,tab==3?LaunchStatus:Status,message);
    if(auto button=GetDlgItem(window,Search))EnableWindow(button,!lookup.searching);
}
void Settings::updateStatus(wstring text){status=std::move(text);sync();}
void Settings::found(Report reply,bool forLaunches){
    auto& lookup=searches[forLaunches];
    auto& results=lookup.results;
    lookup.searching=false;results=std::move(reply.matches);
    lookup.notice=results.empty()?reply.error:L"Choose a matching city from the list.";
    if(window&&tab==(forLaunches?3:2)){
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
    auto& lookup=searches[tab==3];
    if(id==City&&code==EN_CHANGE){
        lookup.query=caption(GetDlgItem(window,City));return;
    }
    if(id>=Appearance&&id<=LaunchTab&&code==BN_CLICKED){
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
            if(tab==3){
                cfg->launchPlace=lookup.results[selected-1];cfg->launches=true;
            }else{
                cfg->place=lookup.results[selected-1];cfg->mask|=bit(Weather);
                status=L"Updating forecast…";
            }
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
        case Imperial:cfg->fahrenheit=!cfg->fahrenheit;break;
        case TrackLaunches:searches[1].notice.clear();cfg->launches=!cfg->launches;break;
        case SpaceXOnly:cfg->spaceXOnly=!cfg->spaceXOnly;break;
        case HideEmpty:cfg->hideEmptyLaunches=!cfg->hideEmptyLaunches;break;
        case Search:
            if(lookup.searching)return;
            lookup.query=caption(GetDlgItem(window,City));
            if(lookup.query.size()<2){lookup.notice=L"Enter at least two characters.";sync();return;}
            lookup.searching=true;sync();PostMessageW(owner,searchMsg,tab==3,0);return;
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
    bool tabButton=id>=Appearance&&id<=LaunchTab,active=tabButton&&id==Appearance+tab;
    bool toggle=id==Startup||id==Decorative||(id>=Shuffle&&id<=Imperial)||(id>=TrackLaunches&&id<=HideEmpty)||id>=MetricStart;
    bool solid=id==Done||id==Search;
    COLORREF accent=orange;
    fill(dc,r,bg);
    auto color=solid?accent:tabButton&&!active?bg:panel;
    if(item.itemState&ODS_SELECTED)color=RGB(88,75,63);
    roundBox(dc,r,px(7),color);
    auto old=SelectObject(dc,solid||active?heading:ui);
    SetBkMode(dc,TRANSPARENT);
    SetTextColor(dc,solid?bg:active?accent:tabButton?muted:fg);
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
    DrawTextW(dc,label.c_str(),-1,&r,flags);
    if(active)fill(dc,{0,r.bottom-px(2),r.right,r.bottom},accent);
    if(item.itemState&ODS_FOCUS){
        RECT focus=item.rcItem;InflateRect(&focus,-2,-2);DrawFocusRect(dc,&focus);
    }
    SelectObject(dc,old);
}
}
