#pragma once
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define _WIN32_WINNT 0x0A00
#include <winsock2.h>
#include <windows.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <deque>
#include <memory>
#include <random>
#include <string>
#include <vector>

namespace hud {
using std::wstring;
using std::vector;
using Tick = ULONGLONG;

template<typename... Args> wstring format(const wchar_t* pattern, Args... args) {
    wchar_t buf[256]{};
    swprintf(buf, 256, pattern, args...);
    return buf;
}

enum Metric { Cpu, Ram, Disk, Rx, Tx, Gpu, Battery, Processes, Audio, Idle, Clock, Uptime, Weather, Count };
constexpr unsigned bit(Metric m) { return 1u << m; }
constexpr unsigned defaults = bit(Cpu)|bit(Ram)|bit(Disk)|bit(Rx)|bit(Tx)|bit(Clock)|bit(Uptime);
constexpr COLORREF orange = RGB(255,135,28);
constexpr int scales[]{75,90,100,110,125,130,150,175,200};
constexpr int defaultScale=125; // 400 logical pixels at the default size.
constexpr int originalSwitchSeconds=4; // Average of the original 3–5 second grid timer.
constexpr int switchIntervals[]{originalSwitchSeconds,5,10,15,20,30,45,60,120,300};
constexpr int defaultSwitchSeconds=20;
constexpr const wchar_t* names[Count]{
    L"CPU load", L"Memory", L"System drive", L"Download", L"Upload", L"GPU load",
    L"Battery", L"Processes", L"Volume", L"Idle time", L"Local clock", L"Uptime", L"Weather"
};
constexpr const wchar_t* corners[]{L"Top left",L"Top right",L"Bottom left",L"Bottom right"};

struct Place {
    wstring name;
    double lat=0, lon=0;
    wstring region{};
    bool valid() const {
        return !name.empty() && std::abs(lat)<=90 && std::abs(lon)<=180;
    }
};
struct Config {
    unsigned mask=defaults|bit(Weather);
    COLORREF color=orange;
    int brightness=100, corner=0, scale=defaultScale, margin=20;
    int switchSeconds=defaultSwitchSeconds;
    bool shuffle=true, animate=true, passthrough=true, graph=true, meter=true, fahrenheit=false;
    bool behindIcons=false;
    bool useDesktopLayer() const { return passthrough && behindIcons; }
    wstring monitor;
    Place place{L"Tokyo",35.6895,139.6917};
    bool on(Metric m) const { return (mask & bit(m))!=0; }
};
wstring settingsPath(bool fallback);
bool loadConfig(const wstring& path, Config& c);
bool saveConfig(const wstring& path, const Config& c);

struct WeatherData {
    double temp=0, low=0, high=0;
    int rain=-1;
    wstring sky;
    Tick fetched=0;
};
struct Report {
    vector<Place> matches;
    WeatherData weather;
    wstring error;
};
Report searchPlaces(wstring city);
Report forecast(Place place);
Report parsePlaces(const std::string& body);
Report parseWeather(const std::string& body);

struct Reading {
    wstring title, jp, shortName;
    double value=0; // History keeps native units even when display units change.
    wstring digits, unit, detail, note;
    wstring sideTitle, sideValue, sideUnit;
    bool percent=false;
};
using Sample=std::array<Reading,Count>;
struct Sampler {
    struct Impl;
    std::unique_ptr<Impl> impl;
    Sampler();
    ~Sampler();
    Sample poll(unsigned mask);
};
void applyWeather(Sample& out,const WeatherData& data,const Config& c,Tick now);

struct Layout {
    Metric focus=Count, meter=Count, graph=Count;
    vector<Metric> side, queue;
    bool flip=false, bands=false, held=false;
    Tick moveAt=0, focusAt=0, graphAt=0, meterAt=0;
    int intervalSeconds=0;
    Tick delay(int seconds) const {return Tick(seconds)*1000*intervalSeconds/originalSwitchSeconds;}
    int lastMove=-1;
    std::mt19937 rng{static_cast<unsigned>(GetTickCount64())};
    int random(int n) {return std::uniform_int_distribution<int>(0,n-1)(rng);}
    Metric choose(const vector<Metric>& pool,Metric old);
    void settle(Tick now);
    bool update(const Config& c,const Sample& sample,Tick now,bool next=false);
};
struct Model {
    Sample sample;
    std::array<std::deque<double>,Count> history;
    Layout layout;
    bool update(const Config& c,Sample input,Tick now,bool record=true,bool next=false);
};
struct Surface {
    struct Part { unsigned delayMs; RECT area; };
    int size=0;
    HDC dc=nullptr;
    HBITMAP bitmap=nullptr;
    HGDIOBJ old=nullptr;
    uint32_t* pixels=nullptr;
    vector<unsigned> blur;
    Surface()=default;
    Surface(const Surface&)=delete;
    Surface& operator=(const Surface&)=delete;
    ~Surface();
    bool resize(int width);
    void render(const Model& m,const Config& c,uint32_t* output=nullptr);
    vector<Part> changes(const Layout& layout,const vector<uint32_t>& frame) const;
    void reveal(const Part& part,const vector<uint32_t>& frame);
};
RECT anchor(RECT work,int size,int corner,int margin);
struct Screen {wstring id; RECT work; UINT dpi; bool primary;};
vector<Screen> screens();

constexpr UINT changedMsg=WM_APP+20, searchMsg=WM_APP+21;
struct Settings {
    HWND owner=nullptr, window=nullptr;
    Config* cfg=nullptr;
    wstring status;
    vector<Place> results;
    wstring query;
    bool searching=false;
    int tab=0, dpi=96;
    HFONT ui=nullptr, heading=nullptr;
    HBRUSH background=nullptr, input=nullptr;
    vector<Screen> displays;
    void build();
    void action(int id,int code);
    void paintItem(const DRAWITEMSTRUCT& item);
    bool checked(int id) const;
    void sync();
    int px(int x) const {return MulDiv(x,dpi,96);}
    void open(HWND parent,Config& settings,bool show=true);
    void updateStatus(wstring text);
    void found(Report result);
};
} // namespace hud
