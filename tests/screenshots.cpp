// Render only the HUD's own surfaces. No desktop pixels or user settings are read.
#include "hud.hpp"
#include <objidl.h>
#include <gdiplus.h>
#include <commctrl.h>
#include <iostream>

using namespace hud;
namespace {
CLSID png{0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0x00,0x00,0xf8,0x1e,0xf3,0x2e}};
bool capture(Settings& s,const wchar_t* file){
    RECT bounds{};
    GetClientRect(s.window,&bounds);
    HDC client=GetDC(s.window);
    HDC dc=CreateCompatibleDC(client);
    HBITMAP bitmap=CreateCompatibleBitmap(client,bounds.right,bounds.bottom);
    auto old=SelectObject(dc,bitmap);
    // WM_PRINT positions its child windows relative to the non-client origin.
    RECT frame{};
    POINT origin{};
    GetWindowRect(s.window,&frame);
    ClientToScreen(s.window,&origin);
    RECT background=bounds;
    FillRect(dc,&background,s.background);
    SetViewportOrgEx(dc,frame.left-origin.x,frame.top-origin.y,nullptr);
    SendMessageW(s.window,WM_PRINT,WPARAM(dc),PRF_ERASEBKGND|PRF_CLIENT|PRF_CHILDREN);
    SelectObject(dc,old);
    bool ok;
    {
        Gdiplus::Bitmap image(bitmap,nullptr);
        ok=image.Save(file,&png,nullptr)==Gdiplus::Ok;
    }
    DeleteObject(bitmap);DeleteDC(dc);ReleaseDC(s.window,client);
    return ok;
}
bool captureHud(const Model& model,const Config& c,const wchar_t* file){
    Surface hud;
    if(!hud.resize(320*c.scale/100))return false;
    hud.render(model,c);
    Gdiplus::Bitmap overlay(hud.size,hud.size,hud.size*4,PixelFormat32bppPARGB,reinterpret_cast<BYTE*>(hud.pixels));
    Gdiplus::Bitmap image(hud.size,hud.size,PixelFormat32bppRGB);
    {
        Gdiplus::Graphics g(&image);
        // A neutral backdrop makes the transparent pixels legible in light or dark README themes.
        g.Clear(Gdiplus::Color(16,23,33));
        g.DrawImage(&overlay,0,0,hud.size,hud.size);
    }
    return image.Save(file,&png,nullptr)==Gdiplus::Ok;
}
int render(){
    Config config;
    Settings s;
    s.open(nullptr,config,false);
    if(!s.window)return 1;
    bool ok=capture(s,L"docs/appearance.png");
    s.tab=1;s.build();
    ok&=capture(s,L"docs/readings.png");
    // The shortcut and the detailed tab must control the same switch.
    auto toggle=FindWindowExW(s.window,nullptr,L"BUTTON",L"Rocket launches");
    if(!toggle||!config.launches)return 4;
    SendMessageW(toggle,BM_CLICK,0,0);
    if(config.launches)return 4;
    s.tab=3;s.build();
    SendMessageW(FindWindowExW(s.window,nullptr,L"BUTTON",L"Show nearby launches"),BM_CLICK,0,0);
    if(!config.launches)return 4;
    auto report=forecast(config.place);
    if(!report.error.empty())return 2;
    GetLocalTime(&s.forecastTime);
    s.tab=2;s.build();
    ok&=capture(s,L"docs/weather.png");
    config.launchPlace={L"Los Angeles",34.05,-118.24,L", California, US"};
    s.launchStatus=L"Checking the launch schedule…";
    s.tab=3;s.build();
    ok&=capture(s,L"docs/launches.png");
    DestroyWindow(s.window);
    std::cout<<"Captured Settings. Collecting 30 live readings..."<<std::endl;
    Sampler sampler;
    Model m;
    m.layout.held=true;
    sampler.poll(config.mask);
    for(int i=0;i<30;i++){
        Sleep(1000);
        auto data=sampler.poll(config.mask);
        const auto now=GetTickCount64();
        applyWeather(data,report.weather,config,now);
        m.update(config,std::move(data),now);
    }
    m.layout.held=false;
    // Keep local volume labels out of published examples.
    auto& disk=m.sample[Disk];
    disk.volumeName=L"System";disk.sideTitle=disk.shortName+L" System";
    m.layout.focus=Cpu;
    ok&=captureHud(m,config,L"docs/windshield.png");
    // A simulated schedule keeps the two states reproducible without
    // waiting for an imminent real-world launch.
    m.strip={L"demo",L"SpaceX",L"Falcon 9  /  Starlink",L"Vandenberg  ·  126 MI",
             L"MAY 05  19:42",L"T−03:14:12",L"01/03   GO",false};
    ok&=captureHud(m,config,L"docs/launch-strip.png");
    m.strip.urgent=true;m.strip.countdown=L"T−00:08:24";
    m.layout.bands=true;
    ok&=captureHud(m,config,L"docs/launch-caution.png");
    m.strip={};
    m.layout.focus=Weather;m.layout.flip=true;m.layout.bands=true;
    m.layout.meter=Ram;
    ok&=captureHud(m,config,L"docs/tokyo.png");
    return ok?0:3;
}
}
int main(){
    INITCOMMONCONTROLSEX common{sizeof(common),ICC_BAR_CLASSES|ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&common);
    Gdiplus::GdiplusStartupInput options;
    ULONG_PTR token{};
    if(Gdiplus::GdiplusStartup(&token,&options,nullptr)!=Gdiplus::Ok)return 1;
    int result=render();
    Gdiplus::GdiplusShutdown(token);
    return result;
}
