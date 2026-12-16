#include "hud.hpp"
#include <objidl.h>
#include <gdiplus.h>
#include <set>
#include <iostream>

using namespace hud;
#define CHECK(test) do{if(!(test)){std::cerr<<"Failed at line "<<__LINE__<<": "<<#test<<std::endl;return 1;}}while(false)

int main(int argc,char** argv){
    Config c;
    CHECK(320*c.scale/100==400 && c.color==orange && c.place.name==L"Tokyo" && c.on(Weather));
    CHECK(c.switchSeconds==20 && c.passthrough && !c.useDesktopLayer());
    auto path=settingsPath(false)+format(L".test-%lu",GetCurrentProcessId());
    c.scale=150;c.mask|=bit(Audio);c.shuffle=false;c.place.name=L"東京";c.color=RGB(62,194,235);c.switchSeconds=120;
    c.behindIcons=true;
    CHECK(c.useDesktopLayer());
    CHECK(saveConfig(path,c));
    Config read;
    CHECK(loadConfig(path,read));
    CHECK(read.scale==150 && read.on(Audio) && !read.shuffle && read.place.name==L"東京" && read.color==c.color);
    CHECK(read.switchSeconds==120 && read.useDesktopLayer());
    read.passthrough=false;
    CHECK(!read.useDesktopLayer());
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
    CHECK(input[Weather].jp==L"Tokyo" && input[Weather].digits==L"-4" && input[Weather].note.find(L"63%")!=wstring::npos);
    c.fahrenheit=true;c.place.name=L"Osaka";
    applyWeather(input,w,c,w.fetched);
    CHECK(input[Weather].jp==L"Osaka"&&input[Weather].digits==L"24");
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
    if(argc>1 && std::string(argv[1])=="--weather"){
        auto cities=searchPlaces(L"Tokyo");
        CHECK(!cities.matches.empty()&&cities.matches.front().valid());
        auto live=forecast(c.place);
        CHECK(live.error.empty()&&live.weather.fetched>0);
        std::cout<<"Tokyo location lookup and current forecast passed."<<std::endl;
    }
    std::cout<<"Settings, independent timers, monitors, live sampling, staggered updates, shuffled layouts, weather and transparency passed."<<std::endl;
}
