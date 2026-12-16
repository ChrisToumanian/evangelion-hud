#pragma once
#include "hud.hpp"
#include <future>
#include <string_view>
namespace hud {
constexpr Tick unixBase=11644473600ULL;
constexpr double deg=3.14159265358979323846/180.;
using std::string;
using std::string_view;
using Load=string (*)(const wchar_t*,const wstring&);
string downloadFeed(const wchar_t* host,const wstring& path);
wstring fromBytes(string_view s);
wstring utcLabel(Tick t,bool date=false);
wstring remaining(Tick t,Tick utc);
double bearingTo(const Place& p,double lat,double lon);
vector<string> columns(string_view s,char sep=',');
string tile(char tag,const Place& p={});
const vector<vector<POINT>>& continents();
struct PassData {Series series;};
void clocks(Series& cards,const Place& p,Tick utc);
void ephemeris(Series& cards,const Place& p,Tick utc);
Series stationViews(Metric feed,const Config& c,Tick utc);
Series getViews(Metric feed,const Config& c,Tick utc,Load get=downloadFeed);
Series parseTelemetry(const wstring& path,Metric feed,const Config& c,Tick utc);
wstring telemetryPath();
Instrument aprsPositions(string_view packets,const Config& c,Tick utc);
Instrument readAprs(const Config& c,Tick utc);
void readUps(Instrument& v);
void sound(int kind);
struct LocalReader {
    struct Impl;
    std::unique_ptr<Impl> impl;
    LocalReader();
    ~LocalReader();
    Series read(const Config& c,Tick utc,Metric selected);
};
struct Instruments {
    struct Task {
        std::future<Series> work;
        Metric feed=Count;
        unsigned revision=0;
    };
    std::array<Task,2> tasks;
    std::array<Tick,EndMetric> due{},expires{};
    std::array<wstring,EndMetric> notices{};
    std::array<wstring,EndMetric> seen{};
    Place place;
    unsigned revision=0,filters=0;
    Metric requested=Count,last=Count;
    Tick requestedUntil=0,now=0,priorityAt=0,soundAt=0,clockAt=0;
    bool music=false,heat=false;
    wstring launch,flight;
    vector<Contact> events;
    LocalReader reader;
    std::future<Series> pcTask;
    void note(wstring title,wstring text,Tick utc);
    void show(Model& model,Metric id,Tick tick);
    void update(Model& model,const Config& config,Settings& settings,Tick tick,const wstring& orbitPath);
    void transitions(Model& model,const Config& config,Tick tick);
};
} // namespace hud
