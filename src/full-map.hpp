#pragma once
#include "instruments.hpp"
#include <future>

namespace hud {
// Interpolate packed RGB without a per-channel loop. Weight runs from 0 to 256.
inline unsigned mixRgb(unsigned a,unsigned b,unsigned t){
    constexpr unsigned rb=0xff00ff;
    return ((((a&rb)*(256-t)+(b&rb)*t)>>8)&rb) |
           ((((a&0xff00)*(256-t)+(b&0xff00)*t)>>8)&0xff00);
}

// Owned entirely by the screensaver worker. Geographic offsets in miles,
// clockwise from true north, share the atlas' azimuthal projection.
struct FullMapView {
    struct Fix {double east=0,north=0; Tick stamp=0;double heading=-1;};
    struct Target {
        Metric type;
        Contact item;
        double east,north,heading;
        bool queued=false; // Still eligible for a highlight during this stop.
        vector<Fix> trail{};
        Fix plotted{},lead{};
        size_t segment=0;
        Tick moveStart=0;
        std::optional<Satellite::Offset> ahead{};
        Tick orbitEnd=0;
        bool orbital()const{return type==Satellites || type==CrewStations || type==Orbitals;}
        double buffered=0;
        double remaining(Tick now) const;
        void start(Tick now,Tick utc);
        void record(Tick now,Tick utc,bool active);
        bool interpolate(Tick now);
    };
    Config config;
    vector<Target> targets;
    // Non-geographic stops never participate in zoom bounds or map counts.
    vector<Target> orbitals,jupiter,planets;
    std::shared_ptr<const JovianView> jovian;
    static bool isScene(Metric id){return id==Orbitals || id==Juno || id==Planets;}
    const vector<Target>& subjects()const{return featured==Orbitals?orbitals:featured==Juno?jupiter:planets;}
    const Target* current()const;
    bool scenesAvailable()const{return !orbitals.empty() || !jupiter.empty() || !planets.empty();}
    vector<uint32_t> priorMap;
    bool restarted=false;
    vector<vector<POINT>> cables;
    struct CableSegment {float x,y,xx,yy;};
    vector<CableSegment> routes;
    void prepareRoutes();
    vector<uint32_t> radar;
    double radarRange=0;
    std::shared_ptr<const AirField> pollution,clouds;
    std::shared_ptr<const RegionalLayers::Boundaries> boundaries;
    Tick pollutionAt=0;
    std::array<Metric,3> upcoming{Count,Count,Count},priorQueue{Count,Count,Count};
    MapLayer base;
    // One camera for the entire station stop, independent of live marker updates.
    struct Globe {
        struct Vector {double x,y,z;};
        Place center;
        Vector east{},north{},front{};
        MapLayer atlas;
        static Vector direction(double east,double north);
        Vector project(double east,double north) const;
        void orient(const Place& home,const vector<StationPass>& passes);
    } globe;
    bool globeActive=false;
    void prepareGlobe();

    std::future<MapLayer> preparing;
    int nextRange=0;
    std::shared_ptr<const AirField> nextAir;
    void prepareTerrain(bool aheadOnly);
    vector<uint32_t> header;
    int width=0,height=0,top=0,left=0,mapWidth=0,mapHeight=0,bars=0;
    bool widget=false;
    float unit=1,sideWidth=180,sideGap=16,stripHeight=0;
    Tick utc=0,phaseStart=0,focusAt=0,duration=0;
    double radius=0,from=0,to=0,home=0;
    bool moving=false;
    size_t focus=0,visible=0;
    unsigned position=0;
    Metric featured=Count,previousType=Count,incoming=Count;
    Tick fadeStart=0;
    float fade=1;
    bool tracking=false;
    WorldSky skyChart;
    vector<StationPass> stations;
    Tick chartAt=0,passesAt=0;
    bool hasPaths=false;
    int orbitInterval=0;
    float worldFade() const;
    float cloudOpacity() const;
    void prepareSpace();
    bool animating() const {return moving || fade<1 || tracking || orbitInterval;}
    int frameInterval() const;
    float opacity(Metric type) const;
    ReadingSet completed;
    bool singleCategory() const;
    bool inFrame(const Target& t)const;
    Metric nextType(double& goal,const ReadingSet& done,double atRadius)const;
    Metric nextType(double& goal)const {return nextType(goal,completed,radius);}
    void previewQueue();
    bool selectContact(Tick now);
    bool beginLayer(Metric id,Tick now);
    void zoomTo(double goal,Tick now);
    void collect(const Model& model,const Config& c,Tick utc,Tick now);
    void resize(int w,int h,int stripCount,int cell=0,bool multipleRows=false);
    void advance(Tick now);
    double extent(const Target& t) const;
    void paint(vector<uint32_t>& pixels,Tick now);
};
}
