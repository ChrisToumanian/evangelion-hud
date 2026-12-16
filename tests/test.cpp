#include "hud.hpp"
#include <objidl.h>
#include <gdiplus.h>
#include <set>
#include <iostream>

using namespace hud;
#define CHECK(test) do{if(!(test)){std::cerr<<"Failed at line "<<__LINE__<<": "<<#test<<std::endl;return 1;}}while(false)

static int testStartup(){
    // Isolate shortcut operations beside the tests, never in a Startup folder.
    wchar_t exe[MAX_PATH]{};
    CHECK(GetModuleFileNameW(nullptr,exe,MAX_PATH));
    StartupShortcut shortcut{settingsPath(false)+format(L".startup test %lu.lnk",GetCurrentProcessId()),exe};
    CHECK(GetFileAttributesW(shortcut.path.c_str())==INVALID_FILE_ATTRIBUTES);
    CHECK(!shortcut.enabled() && shortcut.setEnabled(true));
    CHECK(shortcut.enabled() && shortcut.setEnabled(true));
    auto moved=shortcut;
    moved.executable=wstring(exe).substr(0,wstring(exe).find_last_of(L"\\")+1)+L"EvangelionHUD.exe";
    CHECK(!moved.enabled() && !moved.setEnabled(false));
    CHECK(shortcut.enabled() && moved.setEnabled(true) && moved.enabled());
    CHECK(!shortcut.enabled() && moved.setEnabled(false) && !moved.enabled());
    CHECK(moved.setEnabled(false));
    auto foreign=CreateFileW(shortcut.path.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    CHECK(foreign!=INVALID_HANDLE_VALUE);
    CloseHandle(foreign);
    CHECK(!shortcut.setEnabled(true) && !shortcut.setEnabled(false));
    CHECK(DeleteFileW(shortcut.path.c_str()));
    return 0;
}

static int testLaunches(){
    const Tick t=parseLaunchTime(L"2030-05-05T14:00:00Z");
    CHECK(t!=0 && parseLaunchTime(L"2030-05-05T14:00:00.100+00:00")==t);
    CHECK(!parseLaunchTime(L"2030-02-31T00:00:00Z")&&!parseLaunchTime(L"no date"));
    CHECK(distanceMiles(0,0,0,7)<500 && distanceMiles(0,0,0,8)>500);
    CHECK(distanceMiles(0,-179,0,179)<140);
    CHECK(!parseLaunches("{}").ok && !parseLaunches("<html>").ok);
    auto feed=parseLaunches(R"({"results":[
        {"name":"Falcon 9 | Starlink","net":"2030-05-05T14:00:00Z","status":{"abbrev":"Go"},
         "launch_service_provider":{"name":"SpaceX"},"net_precision":{"abbrev":"MIN"},
         "pad":{"latitude":0,"longitude":7,"location":{"name":"Sample site, US"}}},
        {"name":"Demo | Flight 1","net":"2030-05-05T13:59:00Z","status":{"abbrev":"TBC"},
         "launch_service_provider":{"name":"Another"},"net_precision":{"abbrev":"MIN"},
         "pad":{"latitude":1,"longitude":0,"name":"Another site"}},
        {"net":"2030-05-05T13:59:00Z","status":{"abbrev":"Go"},"net_precision":{"abbrev":"MIN"},"pad":{}},
        {"net":"2030-05-05T13:59:00Z","status":{"abbrev":"Success"},"net_precision":{"abbrev":"MIN"},
         "pad":{"latitude":0,"longitude":0,"name":"Past"}}
    ]})");
    CHECK(feed.ok && feed.items.size()==2 && feed.items[0].provider==L"Another");
    LaunchTracker tr;
    tr.accept(feed,100);
    CHECK(tr.refreshAt==3600100);
    Config c;
    c.launchPlace={L"Example",0,0};
    c.launches=false;
    CHECK(!tr.display(c,100,t-601,true,false).visible());
    c.launches=true;
    auto first=tr.display(c,100,t-900,true,false);
    CHECK(tr.nearby==2 && !first.urgent && first.countdown==L"TENTATIVE");
    c.place={L"Other weather city",-45,120};
    CHECK(tr.display(c,200,t-899,true,false).key==first.key && tr.nearby==2);
    CHECK(tr.display(c,20100,t-880,true,false).provider==L"SpaceX");
    CHECK(!tr.display(c,40100,t-860,true,false).visible());
    auto warning=tr.display(c,50000,t-600,true,true);
    CHECK(warning.urgent && warning.countdown==L"T−00:10:00" && warning.site.find(L"Sample site")==0);
    for(auto& locale:locales){
        c.language=languageFromCode(locale.code);
        auto translated=tr.display(c,50001,t-599,true,true);
        CHECK(translated.urgent && translated.provider==L"SpaceX" && !translated.when.empty());
        CHECK(translated.description==warning.description && translated.site.find(L"Sample site")==0);
        CHECK(translated.status.find(c.tr(L"GO"))!=wstring::npos);
    }
    c.language=Language::English;
    CHECK(!tr.display(c,51000,t,true,false).visible());
    c.spaceXOnly=true;
    CHECK(tr.display(c,52000,t-601,false,false).provider==L"SpaceX" && tr.nearby==1);
    c.launchRadius=250;
    CHECK(!tr.display(c,53000,t-59,true,false).visible());
    c.launchRadius=500;
    tr.feed.items[1].status=L"Hold";
    CHECK(tr.display(c,54000,t-30,true,false).countdown==L"ON HOLD");
    tr.feed.items[1].status=L"Go";tr.feed.items[1].precision=L"DAY";
    auto day=tr.display(c,55000,t-30,true,false);
    CHECK(!day.urgent && day.countdown==L"TIME TBD" && day.when==L"MAY 05 UTC");
    tr.feed.items[1].precision=L"MIN";
    tr.accept({},LaunchTracker::hour+200);
    auto cached=tr.display(c,LaunchTracker::hour+201,t-30,false,false);
    CHECK(!cached.urgent && cached.countdown==L"CACHED");
    CHECK(!tr.display(c,2*LaunchTracker::hour+200,t-30,false,false).visible());
    c.hideEmptyLaunches=false;
    CHECK(tr.display(c,2*LaunchTracker::hour+205,t-30,false,false).description==L"SCHEDULE OFFLINE");
    return 0;
}

static int testDrivesAndRates(){
    Reading full;full.value=99.9;
    CHECK(!full.lowSpace());
    full.volumeName=L"Backup";
    CHECK(full.lowSpace());
    full.value=95;CHECK(!full.lowSpace());
    full.value=95.01;CHECK(full.lowSpace());
    for(bool receive:{false,true}){
        Reading r;
        for(auto bytes:{0.,1.,999.,999.5,1000.,1234.,9995.,99950.,999500.,1e9,1e12}){
            traffic(r,bytes,receive);
            CHECK(std::count_if(r.digits.begin(),r.digits.end(),[](auto x){return x>=L'0'&&x<=L'9';})==3);
            CHECK(r.sideValue==r.digits && r.sideUnit==r.unit);
            if(bytes==1.)CHECK(r.digits==L"001");
            if(bytes==1234.)CHECK(r.digits==L"1.23");
            if(bytes==999500.)CHECK(r.digits==L"1.00" && r.unit==L"MB/s");
        }
    }
    Config c;c.mask=bit(Disk);c.shuffle=false;
    Sample sample{};
    for(auto key:{L"C:",L"D:",L"Z:"}){
        Reading r;r.shortName=key;r.volumeName=r.shortName+L" volume";r.digits=L"50";r.percent=true;
        sample.drives.push_back(r);
    }
    Model model;
    for(int i=0;i<7;i++){
        model.update(c,sample,1000+i*5000);
        CHECK(model.sample[Disk].volumeName==sample.drives[i%3].volumeName);
        model.update(c,sample,5999+i*5000);
        CHECK(model.sample[Disk].volumeName==sample.drives[i%3].volumeName);
    }
    model.layout.held=true;
    model.update(c,sample,150000);
    CHECK(model.sample[Disk].shortName==L"C:");
    sample.drives.erase(sample.drives.begin());
    model.update(c,sample,151000);
    CHECK(model.sample[Disk].shortName==L"D:");
    return 0;
}

int main(int argc,char** argv){
    CHECK(testStartup()==0);
    std::cout<<"Startup shortcut creation, relocation, removal and conflict checks passed."<<std::endl;
    CHECK(testLaunches()==0 && testDrivesAndRates()==0);
    std::cout<<"Launch filtering, countdowns, alerts, drive rotation and network digits passed."<<std::endl;
    Config c;
    CHECK(c.launches && !c.spaceXOnly && c.launchRadius==500 && c.hideEmptyLaunches);
    for(int i=0;i<Count;i++)CHECK(c.on(Metric(i))==(i!=Battery));
    c.launches=true;c.spaceXOnly=true;c.launchRadius=750;c.hideEmptyLaunches=false;
    c.launchPlace={L"Orlando",28.54,-81.38,L", Florida, US"};
    CHECK(320*c.scale/100==400 && c.color==orange && c.place.name==L"Tokyo" && c.on(Weather));
    CHECK(c.switchSeconds==20 && c.passthrough && !c.useDesktopLayer());
    auto path=settingsPath(false)+format(L".test-%lu",GetCurrentProcessId());
    {
        Config custom,restored;
        custom.launches=false;custom.mask=bit(Battery)|bit(Cpu);
        CHECK(saveConfig(path,custom) && loadConfig(path,restored));
        CHECK(!restored.launches && restored.mask==custom.mask);
    }
    CHECK(c.language==Language::English && c.decorativeJapanese);
    CHECK(languageFromCode(L"unsupported")==Language::English);
    for(auto& locale:locales){
        Config prefs;
        prefs.language=languageFromCode(locale.code);
        CHECK(wstring(prefs.locale().code)==locale.code);
        for(bool show:{false,true}){
            prefs.decorativeJapanese=show;
            Config saved;
            CHECK(saveConfig(path,prefs) && loadConfig(path,saved));
            CHECK(saved.language==prefs.language && saved.decorativeJapanese==show);
            Sample data{};
            traffic(data[Rx],1234,true);
            data[Weather].title=L"WEATHER";data[Weather].detail=L"CLOUDY";data[Weather].digits=L"10";
            Model display;
            display.update(saved,data,1000);
            CHECK(display.sample[Rx].decoration.empty()!=show);
            CHECK(display.sample[Rx].title==saved.tr(L"RECEIVE") && display.sample[Rx].digits==L"1.23");
            CHECK(display.sample[Weather].detail==saved.tr(L"CLOUDY"));
            if(saved.language!=Language::English){
                CHECK(display.sample[Rx].title!=L"RECEIVE" && wstring(saved.tr(L"Settings"))!=L"Settings");
                CHECK(wstring(saved.tr(L"CAUTION"))!=L"CAUTION");
            }
        }
    }
    std::cout<<"Seven languages, independent captions and persisted preferences passed."<<std::endl;
    c.scale=150;c.mask|=bit(Audio);c.shuffle=false;c.place.name=L"東京";c.color=RGB(62,194,235);c.switchSeconds=120;
    c.behindIcons=true;
    CHECK(c.useDesktopLayer());
    CHECK(saveConfig(path,c));
    Config read;
    CHECK(loadConfig(path,read));
    CHECK(read.launches && read.spaceXOnly && read.launchRadius==750 && !read.hideEmptyLaunches);
    CHECK(read.launchPlace.name==L"Orlando" && read.launchPlace.region==L", Florida, US" &&
          read.launchPlace.lat==28.54 && read.launchPlace.lon==-81.38);
    CHECK(read.scale==150 && read.on(Audio) && !read.shuffle && read.place.name==L"東京" && read.color==c.color);
    CHECK(read.switchSeconds==120 && read.useDesktopLayer());
    read.passthrough=false;
    CHECK(!read.useDesktopLayer());
    {
        auto f=_wfopen(path.c_str(),L"wb");
        CHECK(f);
        fputs(R"({"name":"Previous city","latitude":25.1,"longitude":-75.2})",f);
        fclose(f);
        CHECK(loadConfig(path,read) && read.launchPlace.name==L"Previous city");
        read.place.name=L"New weather city";
        CHECK(saveConfig(path,read) && loadConfig(path,read));
        CHECK(read.launchPlace.name==L"Previous city" && read.place.name==L"New weather city");
    }
    for(auto json:{"{}",R"({"scale":127})",R"({"scale":0})"}){
        auto f=_wfopen(path.c_str(),L"wb");
        CHECK(f);
        fputs(json,f);
        fclose(f);
        CHECK(loadConfig(path,read) && read.scale==125);
    }
    for(auto json:{R"({"scale":150})",R"({"scale":150,"switchSeconds":-1})",R"({"scale":150,"switchSeconds":4.5})"}){
        auto f=_wfopen(path.c_str(),L"wb");
        CHECK(f);
        fputs(json,f);
        fclose(f);
        read=Config{};
        CHECK(loadConfig(path,read) && read.scale==150 && read.switchSeconds==20 && !read.useDesktopLayer());
    }
    DeleteFileW(path.c_str());
    c=Config{};
    auto bad=parseWeather("{}");
    CHECK(!bad.error.empty());
    auto places=parsePlaces(R"({"results":[{"name":"Tokyo","latitude":35.6895,"longitude":139.6917,"country_code":"JP"}]})");
    CHECK(places.matches.size()==1 && places.matches.front().valid());
    auto good=parseWeather(R"({"current":{"temperature_2m":-4.2,"weather_code":3},"daily":{"temperature_2m_min":[-7],"temperature_2m_max":[12],"precipitation_probability_max":[63]}})");
    CHECK(good.error.empty()&&good.weather.sky==L"CLOUDY");
    auto w=good.weather;
    Sample input{};
    applyWeather(input,w,c,w.fetched);
    CHECK(input[Weather].decoration.empty() && input[Weather].digits==L"-4" && input[Weather].note.find(L"63%")!=wstring::npos);
    c.fahrenheit=true;c.place.name=L"Osaka";
    applyWeather(input,w,c,w.fetched);
    CHECK(input[Weather].digits==L"24");
    applyWeather(input,w,c,w.fetched+7200000);
    CHECK(input[Weather].digits.empty());
    c=Config{};
    for(int corner=0;corner<4;corner++){
        RECT work{-1920,-100,0,960};auto p=anchor(work,320*c.scale/100,corner,20);
        CHECK(p.left==((corner&1)?-420:-1900));CHECK(p.top==((corner&2)?540:-80));
    }
    {
        Sampler collector;
        auto mask=(1u<<Count)-1;
        auto first=collector.poll(mask);
        CHECK(first[Cpu].digits.empty() && first[Rx].digits.empty());
        Sleep(1050);
        input=collector.poll(mask);
        CHECK(input[Cpu].percent&&input[Ram].percent&&input[Disk].percent);
        for(auto& d:input.drives)CHECK(!d.volumeName.empty() && d.sideTitle.find(d.shortName)==0);
        std::cout<<"Detected "<<input.drives.size()<<" readable local volumes."<<std::endl;
        CHECK(!input[Processes].digits.empty()&&input[Idle].value>=0);
        std::cout<<"Live CPU "<<input[Cpu].value<<"%, memory "<<input[Ram].value<<"%, drive "<<input[Disk].value<<"%"<<std::endl;
        auto onlyRam=collector.poll(bit(Ram));
        for(int i=0;i<Count;i++)CHECK((i==Ram)==!onlyRam[i].digits.empty());
    }
    applyWeather(input,w,c,w.fetched);
    {
        Layout timed;
        timed.rng.seed(42);
        Tick now=1000;
        for(int seconds:switchIntervals){
            c.switchSeconds=seconds;
            CHECK(!timed.update(c,input,now));
            Tick unit=1000ULL*seconds/4;
            CHECK(timed.moveAt==now+3*unit && timed.focusAt==now+5*unit);
            CHECK(timed.meterAt==now+8*unit && timed.graphAt==now+10*unit);
            CHECK(!timed.update(c,input,now+3*unit-1));
            CHECK(timed.update(c,input,now+3*unit));
            CHECK(timed.moveAt>=now+6*unit && timed.moveAt<=now+8*unit);
            CHECK(timed.focusAt==now+5*unit);
            auto moveAt=timed.moveAt;
            CHECK(timed.update(c,input,now+5*unit));
            CHECK(timed.focusAt>=now+10*unit && timed.focusAt<=now+12*unit);
            CHECK(timed.moveAt==moveAt && timed.meterAt==now+8*unit && timed.graphAt==now+10*unit);
            timed.held=true;
            CHECK(!timed.update(c,input,now+11*unit));
            CHECK(timed.update(c,input,now+11*unit,true));
            CHECK(timed.moveAt==moveAt && timed.meterAt==now+8*unit && timed.graphAt==now+10*unit);
            timed.held=false;
            now+=12*unit;
        }
        c=Config{};
    }
    Model m;
    m.layout.rng.seed(123);
    bool flip=false,bands=false,weather=false;
    for(unsigned i=1;i<501;i++){
        m.update(c,input,i*1000);
        const auto& l=m.layout;
        CHECK(l.focus!=Count && c.on(l.focus));
        CHECK(l.side.size()<=4 && std::set<Metric>(l.side.begin(),l.side.end()).size()==l.side.size());
        for(auto id:l.side)CHECK(c.on(id));
        flip|=l.flip;bands|=l.bands;weather|=l.focus==Weather;
    }
    CHECK(flip&&bands&&weather&&m.history[Cpu].size()==30);
    m.layout.held=true;
    auto old=m.layout;
    m.update(c,input,700000);
    CHECK(m.layout.focus==old.focus && m.layout.side==old.side);
    c.mask=bit(Ram);m.update(c,input,701000);
    CHECK(m.layout.focus==Ram && m.layout.meter==Ram && m.layout.graph==Ram && m.history[Cpu].empty());
    c.mask=bit(Clock);m.update(c,input,702000);
    CHECK(m.layout.focus==Count && m.layout.graph==Count && m.layout.meter==Count && m.layout.side.empty());
    c=Config{};
    Gdiplus::GdiplusStartupInput in;ULONG_PTR token;
    CHECK(Gdiplus::GdiplusStartup(&token,&in,nullptr)==Gdiplus::Ok);
    {
        Surface frame;
        // A red frame must be local to a full volume or an imminent launch.
        CHECK(frame.resize(400));
        Model alert;
        alert.layout.focus=Disk;alert.layout.meter=Disk;alert.layout.side={Disk};
        auto& d=alert.sample[Disk];
        d=input[Disk];d.volumeName=L"Example";d.value=95;d.digits=L"95";
        auto redCount=[&](int first,int last){
            return std::count_if(frame.pixels+first*400,frame.pixels+last*400,[](uint32_t px){
                return (px&0xffffff)==0xff4127;
            });
        };
        frame.render(alert,c);
        CHECK(redCount(0,400)==0);
        d.value=96;d.digits=L"96";
        frame.render(alert,c);
        CHECK(redCount(0,65)>0 && redCount(70,280)>0 && redCount(345,400)==0);
        d.value=85;
        alert.strip.key=L"demo";alert.strip.urgent=true;
        frame.render(alert,c);
        CHECK(redCount(0,280)==0 && redCount(290,342)>0 && redCount(345,400)==0);
        for(int width:{240,320,400,416,640,832}){
            CHECK(frame.resize(width));
            // Each layout must partition the entire surface without holes
            // or overlaps, then become idle once all regions are current.
            vector<uint32_t> target(width*width,0xff112233);
            for(int n=0;n<=4;++n)for(int flags=0;flags<4;++flags){
                Layout layout;
                layout.side.resize(n);
                layout.flip=flags&1;layout.bands=flags&2;
                std::fill_n(frame.pixels,width*width,0);
                auto parts=frame.changes(layout,target);
                CHECK(parts.size()==size_t(4+n) && parts.front().delayMs==0);
                int area=0;
                for(size_t i=0;i<parts.size();++i){
                    const auto& p=parts[i];
                    CHECK(p.delayMs<800 && (i==0 || parts[i-1].delayMs<p.delayMs));
                    area+=(p.area.right-p.area.left)*(p.area.bottom-p.area.top);
                    frame.reveal(p,target);
                }
                CHECK(area==width*width && std::equal(target.begin(),target.end(),frame.pixels));
                CHECK(frame.changes(layout,target).empty());
                frame.pixels[width/2]=0;
                auto single=frame.changes(layout,target);
                CHECK(single.size()==1 && single.front().delayMs==(layout.bands?535u:305u));
            }
            for(int i=0;i<6;i++){
                m.update(c,input,710000+i*1000,true,true);
                frame.render(m,c);
                int transparent=0,lit=0;
                for(int k=0;k<width*width;k++){
                    auto px=frame.pixels[k];
                    if(!px)transparent++;
                    if((px&0xffffff)!=0)lit++;
                    CHECK((px>>24)>=(px&255) && (px>>24)>=((px>>8)&255) && (px>>24)>=((px>>16)&255));
                }
                CHECK(transparent>width*width/4 && lit>width*width/60);
            }
        }
    }
    Gdiplus::GdiplusShutdown(token);
    if(argc>1 && std::string(argv[1])=="--launches"){
        auto feed=fetchLaunches(true);
        CHECK(feed.ok && !feed.items.empty());
        std::cout<<"Development schedule parsed "<<feed.items.size()<<" dated launches."<<std::endl;
    }
    if(argc>1 && std::string(argv[1])=="--weather"){
        auto cities=searchPlaces(L"Tokyo");
        CHECK(!cities.matches.empty()&&cities.matches.front().valid());
        auto live=forecast(c.place);
        CHECK(live.error.empty()&&live.weather.fetched>0);
        std::cout<<"Tokyo location lookup and current forecast passed."<<std::endl;
    }
    std::cout<<"Settings, independent timers, monitors, live sampling, staggered updates, shuffled layouts, weather and transparency passed."<<std::endl;
}
