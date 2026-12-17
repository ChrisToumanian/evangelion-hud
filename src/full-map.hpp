#pragma once
#include "hud.hpp"
#include <future>

namespace hud {
// Owned entirely by the screensaver worker. Geographic offsets in miles,
// clockwise from true north, share the atlas' azimuthal projection.
struct FullMapView {
    struct Fix {double east=0,north=0; Tick stamp=0;double heading=-1;};
    struct Target {
        Metric type;
        Contact item;
        double east,north,heading;
        unsigned queued=0; // One-based visit order, zero when not scheduled.
        vector<Fix> trail{};
        Fix plotted{},lead{};
        size_t segment=0;
        Tick moveStart=0;
        double buffered=0;
        double remaining(Tick now) const;
        void start(Tick now,Tick utc);
        void record(Tick now,Tick utc,bool active);
        bool interpolate(Tick now);
    };
    Config config;
    vector<Target> targets;
    vector<vector<POINT>> cables;
    vector<uint32_t> radar;
    double radarRange=0;
    std::shared_ptr<const AirField> pollution,clouds;
    std::shared_ptr<const RegionalLayers::Boundaries> boundaries;
    Tick pollutionAt=0;
    std::array<Metric,3> upcoming{Count,Count,Count},priorQueue{Count,Count,Count};
    MapLayer base;
    std::future<MapLayer> preparing;
    int nextRange=0;
    std::shared_ptr<const AirField> nextAir;
    void prepareTerrain();
    vector<uint32_t> header;
    int width=0,height=0,top=0,left=0,mapWidth=0,mapHeight=0,bars=0;
    bool widget=false;
    float unit=1,sideWidth=180,sideGap=16,stripHeight=0;
    Tick utc=0,phaseStart=0,focusAt=0,duration=0;
    double radius=0,from=0,to=0,home=0;
    bool moving=false,returning=false;
    size_t focus=0,visible=0;
    unsigned position=0;
    Metric featured=Count,previousType=Count,incoming=Count;
    Tick fadeStart=0;
    float fade=1;
    bool tracking=false;
    bool animating() const {return moving || fade<1 || tracking;}
    float opacity(Metric type) const;
    std::minstd_rand rng{static_cast<unsigned>(GetTickCount64())};
    ReadingSet completed;
    bool singleCategory() const;
    bool inFrame(const Target& t)const;
    Metric nextType(double& goal,const ReadingSet& done,double atRadius)const;
    Metric nextType(double& goal)const {return nextType(goal,completed,radius);}
    void previewQueue();
    bool selectContact(Tick now);
    bool beginLayer(Metric id,Tick now);
    void zoomTo(double goal,Tick now,bool inward);
    void collect(const Model& model,const Config& c,Tick utc,Tick now);
    void resize(int w,int h,int stripCount,int cell=0,bool multipleRows=false);
    void advance(Tick now);
    double extent(const Target& t) const;
    void paint(vector<uint32_t>& pixels,Tick now);
};
}
