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
wstring remaining(Tick t,Tick utc);
double bearingTo(const Place& p,double lat,double lon);
vector<string> columns(string_view s,char sep=',');
string tile(char tag,const Place& p={});
const vector<vector<POINT>>& continents();
struct PassData {Series series;};
void clocks(Series& cards,const Config& c,Tick utc);
void ephemeris(Series& cards,const Place& p,Tick utc);
struct StationView {
    static constexpr int radius=500;
    Place center;
    // Offsets in miles from the sub-satellite point, east and north positive.
    struct Point {float east,north;};
    std::array<Point,33> track{};
    unsigned id=0;
    double altitudeKm=0,speedKmS=0;
};
Instrument followStation(const SatelliteSky& sky,Tick utc);
struct StarView {
    // Zenith at (0,0), radius 1 at the horizon. East is left looking up.
    struct Dot {float x,y,mag;};
    struct Figure {
        wstring name;
        vector<std::pair<Dot,Dot>> lines;
        double score=0;
    };
    vector<Dot> stars;
    vector<Figure> figures;
    double sunAltitude=0;
};
Instrument starChart(const Place& place,Tick utc);
Series stationViews(Metric feed,const Config& c,Tick utc);
void appendDsnHistory(Instrument& current,const Instrument& previous);
Instrument readDsn(const string& xml,Tick utc);
struct JovianView {
    struct Position {double x=0,y=0,z=0;};
    struct State {Tick utc;Position km,velocity;};
    struct Marker {float x=0,y=0;bool hidden=false;};
    vector<State> orbit;
    vector<std::pair<int,Tick>> perijoves;
    Marker craft;
    std::array<Marker,4> moons{};
    bool tracked=false,outside=false;
    float northAngle=0,radius=0;
    Tick nextObservation=0;
    double lat=0,lon=0;
};
Instrument junoView(Load get,const Place& place,Tick utc);
void projectJuno(Instrument& view,const Place& place,Tick utc);
Series getViews(Metric feed,const Config& c,Tick utc,Load get=downloadFeed);
RegionalLayers fetchLayers(RegionalLayers current,const Place& place,Tick utc,bool clouds,
                           const vector<wstring>& incidents,Load get=downloadFeed);
Series parseTelemetry(const wstring& path,Metric feed,const Config& c,Tick utc);
wstring telemetryPath();
struct AprsReport {
    enum Source {World,Stream,Csv} source;
    static constexpr size_t visibleLines=5;
    static constexpr Tick lineSeconds=2, edgeSeconds=4;
    wstring title,text,packet;
    vector<wstring> lines,wideLines;
    AprsReport(Source source,wstring text,wstring packet={},wstring title=L"COMMENT");
    size_t scrollSteps(bool fullMap=false) const {
        size_t count=fullMap?wideLines.size():lines.size();
        return count>visibleLines?count-visibleLines:0;
    }
    Tick duration(bool fullMap=false) const {
        size_t count=fullMap?wideLines.size():lines.size();
        if(!count)return 4;
        auto steps=scrollSteps(fullMap);
        return steps?2*edgeSeconds+(steps-1)*lineSeconds:count<=3?5:7;
    }
    int firstLine(Tick elapsed,bool fullMap=false) const {
        if(lines.empty())return -1;
        if(elapsed<edgeSeconds)return 0;
        return int(std::min<Tick>(scrollSteps(fullMap),1+(elapsed-edgeSeconds)/lineSeconds));
    }
};
wstring aprsText(string_view bytes);
wstring recentAprsPackets(const wstring& call,Load get=downloadFeed);
Instrument aprsPositions(string_view packets,const Config& c,Tick utc);
Instrument readAprs(const Config& c,Tick utc);
void readUps(Instrument& v);
void sound(int kind);
struct EnergyMeter {
    struct Totals {double session=0,day=0,month=0;};
    std::array<Totals,5> wh{};
    unsigned date=0,source=0;
    Tick previous=0,lastWrite=0;
    double watts=0;
    vector<double> history;
    wstring path,plug;
    bool dirty=false;
    void load(const wstring& file);
    void save();
    ~EnergyMeter(){save();}
    void update(Series& out,const Config& c,Tick utc,double cpu,double gpu,double wall);
};
double shellyWatts(const string& json);
Instrument powerPlants(const Place& place);
struct FlightArea {
    struct Window { Tick start,end; };
    struct Point { float east,north; }; // Miles from the configured location.
    vector<vector<Point>> outlines;
    vector<Window> windows;
    wstring id,altitude;
    const Window* next(Tick utc) const {
        for(const auto& slot:windows)if(slot.end>utc)return &slot;
        return nullptr;
    }
};
MarineFeed parseCruiseReports(const string& body,const Place& center,Tick utc,const vector<unsigned>& ids);
Instrument cruiseShips(const Place& place,Tick utc,Load get);
Instrument flightRestrictions(const Place& place,Tick utc,Load get);
void updateRestrictions(Instrument& v,Tick utc);
struct LocalReader {
    struct Impl;
    std::unique_ptr<Impl> impl;
    LocalReader();
    ~LocalReader();
    Series read(const Config& c,Tick utc,Metric selected,const ReadingSet* demand=nullptr);
};
bool mapSource(Metric id);
struct Instruments {
    struct Task {
        std::future<Series> work;
        Metric feed=Count;
        unsigned revision=0;
    };
    std::array<Task,2> tasks;
    std::future<RegionalLayers> layerTask;
    unsigned layerRevision=0;
    Tick nextClouds=0,nextBoundaries=0;
    std::array<Tick,EndMetric> due{},expires{};
    std::array<wstring,EndMetric> notices{};
    std::array<wstring,EndMetric> seen{};
    Place place;
    unsigned revision=0,filters=0;
    Metric requested=Count,last=Count;
    Tick requestedUntil=0,now=0,priorityAt=0,soundAt=0,clockAt=0;
    bool music=false,heat=false,useUtc=false;
    wstring launch,flight;
    vector<Contact> events;
    LocalReader reader;
    std::future<Series> pcTask;
    void note(wstring title,wstring text,Tick utc,Tick eventAt=0);
    void show(Model& model,Metric id,Tick tick);
    ReadingSet demand;
    void plan(Model& model,const Config& c,Tick tick,bool hidden,const ReadingSet* wall);
    void update(Model& model,const Config& config,Settings& settings,Tick tick,const wstring& orbitPath,
                bool hidden=false,const ReadingSet* wall=nullptr);
    void transitions(Model& model,const Config& config,Tick tick);
};
} // namespace hud
