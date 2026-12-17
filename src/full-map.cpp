#include "full-map.hpp"
#include "instruments.hpp"
#include <objidl.h>
#include <gdiplus.h>
#include "map-symbols.hpp"
#include <set>
#include <atomic>

namespace hud {
namespace {
constexpr double earthRadius=3958.76;
constexpr double nearRadius=12;
constexpr Tick dwell=4000;
constexpr size_t stopLimit=mapHighlightLimit;
constexpr Tick minimumStop=10000;
constexpr Tick flightHistory=FlightGrid::interval/1000;
constexpr double flightPass=double(stopLimit*dwell)/1000;
wstring upper(wstring value){
    CharUpperBuffW(value.data(),DWORD(value.size()));
    return value;
}
wstring distance(double d){
    return format(d<10?L"%.2f":d<100?L"%.1f":L"%.0f",d);
}
void atLocation(Contact& item,const Place& origin,double lat,double lon){
    item.miles=distanceMiles(origin.lat,origin.lon,lat,lon);
    item.bearing=bearingTo(origin,lat,lon);
}
}

// Back time is measured in report seconds. At nominal cadence there is
// still a short buffer left when the next fix arrives. Coast to a stop over
// the last two seconds if no further observation follows.
double FullMapView::Target::remaining(Tick now)const{
    if(!buffered || now<moveStart)return 0;
    // Stretch a single fix across the visit while waiting for a second
    // position. Once the burst delivers fixes, follow their native cadence.
    double span=type==Aircraft?(trail.size()==1?flightPass:12.):64.;
    double left=span-double(now-moveStart)/1000.;
    if(left<=-1)return 0;
    if(left<1)left=.25*(left+1)*(left+1);
    return buffered*left/span;
}

// First turn: use recent real fixes if available. Otherwise back up along
// the reported course for a short lead-in, never beyond the observation.
// The estimated point is separate from the recorded wake.
void FullMapView::Target::start(Tick now,Tick utc){
    buffered=0;lead={};moveStart=now;
    if(trail.empty() || item.speedKt==0)return;
    auto& fix=trail.back();
    if(fix.stamp>utc || utc-fix.stamp>(type==Aircraft?flightHistory:120))return;
    const double span=type==Aircraft?(trail.size()==1?16.:12.):64.;
    if(trail.size()>=2){
        buffered=std::min(span,double(fix.stamp-trail[trail.size()-2].stamp));
    }else if(fix.stamp>Tick(span) && fix.heading>=0 && item.speedKt>0 && item.speedKt<=(type==Aircraft?950:100)){
        double d=item.speedKt*1.150779448*span/3600;
        lead={fix.east-d*std::sin(fix.heading*deg),fix.north-d*std::cos(fix.heading*deg),
              fix.stamp-Tick(span),fix.heading};
        buffered=span;
    }
}

void FullMapView::Target::record(Tick now,Tick utc,bool active){
    if(!item.trackId || !item.utc)return;
    // Keep a last observation through a normal five-minute polling gap.
    // Wake strength still decays after 50 seconds. Long gaps break the path.
    const Tick lifetime=type==Aircraft?flightHistory:300;
    while(!trail.empty() && trail.front().stamp+lifetime<utc)trail.erase(trail.begin());
    if(trail.empty()){buffered=0;segment=0;plotted={east,north,item.utc,heading};}
    if(item.utc+lifetime<utc || (!trail.empty() && item.utc<=trail.back().stamp))return;
    if(!trail.empty()){
        const auto& last=trail.back();
        double gap=std::hypot(east-last.east,north-last.north);
        if(gap<.001)return;
        Tick dt=item.utc-last.stamp;
        if(dt>(type==Aircraft?30:180) || gap>.05+dt*(type==Aircraft?.36:.04))trail.clear();
    }
    if(trail.size()>=8)trail.erase(trail.begin());
    // Add the unplayed fraction so an update never jumps to the end of
    // the previous segment. A late report cannot invent a path across a gap.
    double pending=remaining(now);
    trail.push_back({east,north,item.utc,heading});
    if(!active){buffered=0;segment=0;return;}
    if(trail.size()==1 || !pending || item.speedKt==0)start(now,utc);
    else{
        buffered=pending+double(item.utc-trail[trail.size()-2].stamp);
        moveStart=now;
    }
}

bool FullMapView::Target::interpolate(Tick now){
    if(trail.empty())return false;
    plotted=trail.back();segment=trail.size()-1;
    const double left=remaining(now);
    if(left<=0)return false;
    const double time=double(trail.back().stamp)-left;
    while(segment && time<trail[segment-1].stamp)--segment;
    auto& b=trail[segment];
    auto& a=segment?trail[segment-1]:lead;
    if(!segment && (!a.stamp || a.stamp>=b.stamp)){plotted=b;return false;}
    double t=std::clamp((time-a.stamp)/(b.stamp-a.stamp),0.,1.);
    plotted.east=a.east+(b.east-a.east)*t;
    plotted.north=a.north+(b.north-a.north)*t;
    plotted.heading=a.heading>=0 && b.heading>=0?
        std::fmod(360.+a.heading+t*std::remainder(b.heading-a.heading,360.),360.):b.heading;
    return true;
}

void FullMapView::collect(const Model& model,const Config& c,Tick stamp,Tick now){
    if(config.place.lat!=c.place.lat || config.place.lon!=c.place.lon){
        radius=0;
        targets.clear();featured=previousType=Count;fade=1;
    }
    utc=stamp;config=c;
    bool wasSolo=singleCategory();
    auto old=std::move(targets);
    targets.clear();
    size_t previous=focus;
    focus=SIZE_MAX;
    cables.clear();pollution.reset();radar.clear();radarRange=0;
    clouds.reset();boundaries.reset();pollutionAt=0;
    if(c.on(Radar) && model.layers.cloudsAt+7200>utc)clouds=model.layers.clouds;
    if(c.on(Wildfires) && model.layers.firesAt+3600>utc)boundaries=model.layers.fires;
    if(!config.place.valid())return;
    auto add=[&](Metric id,Contact point,double heading=-1.){
        if(!std::isfinite(point.miles) || !std::isfinite(point.bearing) ||
           point.miles<0 || point.miles>12438 || point.name.empty())return;
        double angle=point.bearing*deg;
        auto x=point.miles*std::sin(angle),y=point.miles*std::cos(angle);
        targets.push_back({id,std::move(point),x,y,heading});
        targets.back().plotted={x,y,targets.back().item.utc,heading};
    };
    const auto& planes=model.air.feed;
    if(c.on(Aircraft) && model.air.matches(c.place) && planes.ok){
        for(auto& flight:planes.mapPlanes.empty()?planes.planes:planes.mapPlanes){
            if(c.governmentAircraftOnly && !flight.government)continue;
            Contact p;p.name=flight.call;p.miles=flight.miles;p.bearing=flight.bearing;p.utc=model.air.stamp-std::min<Tick>(model.air.stamp,flight.age);
            if(flight.altitudeFt)p.fields.push_back({L"ALTITUDE",std::to_wstring(*flight.altitudeFt),L"FT"});
            if(flight.groundSpeedKt)p.fields.push_back({L"GRND SPEED",std::to_wstring(*flight.groundSpeedKt),L"KT"});
            if(flight.track>=0)p.fields.push_back({L"TRACK",format(L"%03u",unsigned(flight.track+.5)%360),L"°"});
            if(flight.verticalFpm)p.fields.push_back({L"VERT SPEED",format(L"%+d",*flight.verticalFpm),widget?L"FPM":L"FT/MIN"});
            p.subtitle=flight.description(c,widget && sideWidth<155);p.airPriority=flight.priority;
            p.trackId=flight.address;p.speedKt=flight.groundSpeedKt.value_or(-1);
            add(Aircraft,std::move(p),flight.track);
        }
    }
    const auto& sea=model.marine;
    if(c.on(Marine) && sea.feed.ok && sea.center.lat==c.place.lat && sea.center.lon==c.place.lon){
        auto& all=c.hideStationary?sea.feed.mapMoving:sea.feed.mapShips;
        for(auto& ship:all.empty()?sea.ships():all){
            if(c.hideStationary && (ship.stationary || ship.speed<1))continue;
            Contact p;p.name=ship.call;p.miles=ship.miles;p.bearing=ship.bearing;p.utc=ship.seen?ship.seen:sea.stamp;
            double course=ship.track>=0?ship.track:ship.heading;
            if(auto category=ship.category())p.subtitle=category;
            if(ship.speed>=0)p.fields.push_back({L"SPEED",format(L"%.1f",ship.speed),L"KT"});
            if(course>=0)p.fields.push_back({L"COURSE",format(L"%03u",unsigned(course+.5)%360),L"°"});
            if(ship.length)p.fields.push_back({L"LENGTH",std::to_wstring(ship.length),L"m"});
            p.fields.push_back({L"MMSI",format(L"%09u",ship.mmsi),L""});
            p.trackId=ship.mmsi;p.speedKt=ship.stationary?0:ship.speed;
            add(Marine,std::move(p),course);
        }
    }
    const auto& sky=model.satellites.sky;
    if(c.on(Satellites) && sky.center.lat==c.place.lat && sky.center.lon==c.place.lon &&
       sky.hideStarlink==c.hideStarlink && sky.hideNorad==c.hideNorad && sky.computed){
        for(const auto& sat:sky.mapObjects.empty()?sky.objects:sky.mapObjects){
            if(sat.elevation<=0)continue;
            Contact p;p.name=sat.name;p.miles=sat.groundMiles();p.bearing=sat.bearing;p.utc=sky.computed;
            if(auto purpose=sat.purpose())p.subtitle=purpose;
            p.fields.push_back({L"ELEVATION",format(L"%.1f",sat.elevation),L"°"});
            p.fields.push_back({L"RANGE",distance(sat.miles),L"MI"});
            p.fields.push_back({L"NORAD",std::to_wstring(sat.id),L""});
            add(Satellites,std::move(p));
        }
    }
    for(const auto& [id,data]:model.instruments){
        if(!extra(id) || !c.on(id) || data.offline)continue;
        if(id==PollutionMap){pollution=data.airField;pollutionAt=data.stamp;continue;}
        if(id==Radar && !data.frames.empty() && data.frames.back().size()==256*256){
            radar=data.frames.back();radarRange=data.range*2;continue;
        }
        if(id==Cables)cables=data.paths;
        if(id==CrewStations && data.station){
            Contact p;p.name=data.headline;p.fields=data.fields;p.utc=data.stamp;
            auto& here=data.station->center;
            atLocation(p,c.place,here.lat,here.lon);
            add(id,std::move(p));continue;
        }
        if(data.kind!=Instrument::Map && data.kind!=Instrument::World)continue;
        for(auto* list:{&data.points,&data.mapExtras})for(auto p:*list){
            if(id==Aprs && p.utc+900<=utc)continue;
            if(id==Fires && p.utc && p.utc+86400<=utc)continue;
            if(data.kind==Instrument::World)atLocation(p,c.place,p.lat,p.lon);
            double course=id==CruiseShips?p.strength:-1;
            if(p.restriction){
                auto slot=p.restriction->next(utc);
                if(!slot)continue;
                bool live=slot->start<=utc;
                p.fields={{live?L"ACTIVE":L"UPCOMING",remaining(live?slot->end:slot->start,utc),L""},
                          {L"ALTITUDE",p.restriction->altitude,L""},{L"ID",p.restriction->id,L""}};
            }
            if(p.fields.empty())p.fields=data.fields;
            add(id,std::move(p),course);
        }
    }
    if(c.launches){
        std::set<wstring> sites;
        for(auto& launch:model.mapLaunches){
            if(launch.utc<utc || !sites.insert(launch.site).second)continue;
            Contact p;p.name=launch.site;p.subtitle=launch.provider;
            atLocation(p,c.place,launch.lat,launch.lon);
            p.fields={{L"LAUNCH",L"",L"",launch.utc,true},{L"VEHICLE",launch.vehicle,L""},{L"MISSION",launch.mission,L""}};
            add(LaunchBar,std::move(p));
        }
    }
    // Preserve the selected object across new reports, even if its rank changed.
    if(old.empty() && !targets.empty())radius=0;
    std::stable_sort(targets.begin(),targets.end(),[](const auto& a,const auto& b){return a.item.miles<b.item.miles;});
    for(size_t i=0;i<targets.size();++i){
        auto& a=targets[i];
        auto before=AirPriority::Routine;
        for(size_t j=0;j<old.size();++j){
            auto& b=old[j];
            if(a.type!=b.type || a.item.trackId!=b.item.trackId)continue;
            if(!a.item.trackId && a.item.name!=b.item.name)continue;
            if(!a.item.trackId && (a.item.name==L"—" || a.type==Fires || a.type==Lightning || a.type==Quakes) &&
               std::hypot(a.east-b.east,a.north-b.north)>.1)continue;
            a.queued=b.queued;before=b.item.airPriority;
            if(a.item.trackId){
                a.trail=std::move(b.trail);
                a.moveStart=b.moveStart;a.buffered=b.buffered;
                a.plotted=b.plotted;a.lead=b.lead;a.segment=b.segment;
            }
            if(j==previous){
                focus=i;
                // A new beacon from the same station can carry different text.
                // Unchanged comments must keep scrolling across snapshots.
                if(a.type==Aprs && !moving && a.item.aprs &&
                   (!b.item.aprs || a.item.aprs->text!=b.item.aprs->text))
                    focusAt=now+1000*a.item.aprs->duration(true);
            }
            b.type=Count;break;
        }
        if(a.item.trackId)a.record(now,utc,a.type==featured);
        // A priority aircraft arriving during a refresh can take the next
        // slot. Never restart the stop or interrupt the selected report.
        if(featured==Aircraft && !moving && a.type==Aircraft && i!=focus &&
           a.item.airPriority>before && radius>0 && inFrame(a))a.queued=1;
    }
    if(featured==Aircraft && !moving){
        vector<Target*> queue;
        for(auto& t:targets)if(t.type==Aircraft && t.queued)queue.push_back(&t);
        std::stable_sort(queue.begin(),queue.end(),[](auto a,auto b){
            if(a->item.airPriority!=b->item.airPriority)return a->item.airPriority>b->item.airPriority;
            return a->item.airPriority==AirPriority::Routine && a->queued<b->queued;
        });
        for(unsigned i=0;i<queue.size();++i)queue[i]->queued=position+i<stopLimit?i+1:0;
    }
    if(wasSolo && !targets.empty() && !singleCategory())home=std::min(home,nearRadius);
}

void FullMapView::resize(int w,int h,int stripCount,int cell,bool multipleRows){
    width=w;height=h;
    if(widget){
        // Preserve the chosen grid footprint. Scale type independently of
        // map width so an ultrawide desktop still has one compact strip row.
        unit=std::clamp(std::min(h/328.f,w/400.f),.39f,1.65f);
        // Use the desktop cell, including display DPI. A partial row keeps
        // its first column instead of centering or stretching across the map.
        Grid lane{cell>0?cell:w,1,multipleRows?2:1};
        bars=std::min(stripCount,std::clamp(w/lane.cell,1,maxGrid));
        stripHeight=bars?float(lane.px(multipleRows?58:53)):0;
        sideWidth=std::clamp(w/unit*.317f,125.f,180.f);sideGap=9;
        left=std::max(2,int(unit*4));
        top=bars?int(stripHeight):left;
        mapWidth=std::max(8,int((width-2*left-(sideWidth+sideGap)*unit)/2)*2);
        mapHeight=std::max(8,(height-top-left)/2*2);
        header.resize(size_t(width)*top);
        return;
    }
    sideWidth=180;sideGap=16;
    unit=std::max(.28f,std::min(h/526.f,w/(w>=h*2?1920.f:1280.f)));
    if(w<h*1.35)unit=std::max(.28f,std::min(w/820.f,h/600.f));
    // Wide screens can fit more normal-size strips below the clocks.
    const float band=cell>0?std::min(unit,cell/320.f):unit;
    bars=std::min(stripCount,std::clamp(int(w*.95f/(320*band)),1,maxGrid));
    stripHeight=50*band;
    left=int(w*.027f);
    top=int(h*.114f+(bars?stripHeight+2*unit:0));
    mapWidth=std::max(8,int((w-2*left-198*unit)/2)*2);
    mapHeight=std::max(8,int((h*.904f-top)/2)*2);
    header.resize(size_t(w)*top);
}

// Distance to the smallest centered viewport containing the point, with
// enough space for the highlighted symbol. This includes ultrawide wings.
double FullMapView::extent(const Target& t)const{
    return std::max(std::abs(t.north),std::abs(t.east)*mapHeight/mapWidth)*1.1;
}

// Use the same frame as the symbols, including the wings of an ultrawide
// display. A refresh can change a contact's rank or move it out of view.
bool FullMapView::inFrame(const Target& t)const{
    double scale=mapHeight/(2*radius);
    return std::abs(t.plotted.east)*scale<=mapWidth*.5-5*unit &&
           std::abs(t.plotted.north)*scale<=mapHeight*.5-5*unit;
}

bool FullMapView::singleCategory()const{
    if(pollution)return targets.empty();
    return !targets.empty() && std::all_of(targets.begin(),targets.end(),
        [&](const auto& t){return t.type==targets.front().type;});
}

// The first stop favors density in a tight neighborhood. Then move to
// the next wider view. Frame the nearest group with some breathing
// room and show more markers when that won't pull the camera
// far away from the main cluster.
Metric FullMapView::nextType(double& goal,const ReadingSet& done,double atRadius)const{
    constexpr double airRadius=AirField::spacing*(AirField::rows/2);
    if(targets.empty() && pollution){goal=airRadius;return PollutionMap;}
    // A lone category gets one view wide enough for every available fix.
    if(singleCategory()){
        goal=2;
        for(auto& t:targets)goal=std::max(goal,extent(t)*1.06);
        return targets.front().type;
    }
    struct Group {unsigned count=0,nearby=0;double core=0,span=0;};
    std::array<Group,ReadingEnd> groups{};
    const bool local=done.none();
    double neighborhood=nearRadius;
    if(targets.size()>=stopLimit)neighborhood=std::clamp(targets[stopLimit-1].item.miles*1.1,2.,nearRadius);
    for(const auto& t:targets){
        if(done[t.type])continue;
        auto& group=groups[t.type];
        if(++group.count<=2*stopLimit){
            group.span=std::max(group.span,extent(t)*1.06);
            if(group.count<=stopLimit)group.core=group.span;
        }
        if(t.item.miles<=neighborhood)++group.nearby;
    }
    // The chosen aircraft must fit even if a priority report lies outside
    // the routine cluster. The array is already sorted by distance.
    auto& flights=groups[Aircraft];
    if(flights.count){
        size_t n=0;
        for(auto rank:{AirPriority::Fire,AirPriority::FireService,AirPriority::Government}){
            for(const auto& t:targets)if(t.item.airPriority==rank && n<stopLimit){
                flights.core=std::max(flights.core,extent(t)*1.06);
                ++n;
            }
        }
    }
    for(auto& group:groups)if(group.count){
        double core=std::max(2.,group.core);
        group.span=std::clamp(group.span,core*1.28,core*1.75);
        // Give distant objects some room without zooming past the globe.
        group.span=std::min(group.span,std::max(14600.,core));
        if(pollution && !done[PollutionMap] && core<airRadius)
            group.span=std::min(group.span,airRadius);
    }
    Metric best=Count;
    if(local){
        for(const auto& t:targets)
            if(best==Count || groups[t.type].nearby>groups[best].nearby)best=t.type;
        if(best!=Count && groups[best].nearby){
            // A lone distant outlier must not turn the local stop into
            // a global overview before the rest of the nearby groups.
            goal=std::min(groups[best].span,nearRadius*1.75);
            if(best==Aircraft || groups[Aircraft].count>=FlightGrid::limit)
                goal=std::max(goal,groups[Aircraft].span);
            return best;
        }
    }
    best=Count;
    double minimum=local?home:std::min(14600.,atRadius*1.16);
    goal=1e9;
    for(auto& g:groups)if(g.count)goal=std::min(goal,std::max(minimum,g.span));
    for(const auto& t:targets){
        auto& g=groups[t.type];
        if(!done[t.type] && g.span<=goal &&
           (best==Count || g.nearby>groups[best].nearby))best=t.type;
    }
    // The AQI grid has a true geographic footprint, not a set of contacts.
    // Visit it once before the tour moves beyond the regional scale.
    if(pollution && !done[PollutionMap] && goal>=airRadius){
        goal=airRadius;
        return PollutionMap;
    }
    return best;
}

// Simulate the same selection rules without consuming visits or random numbers.
// A zoom already in progress has a committed destination. Wrap the preview to
// the next tour only as far as there are distinct available categories.
void FullMapView::previewQueue(){
    upcoming.fill(Count);
    if(featured==Count || singleCategory())return;
    ReadingSet done=completed,listed;
    done.set(featured);listed.set(featured);
    double at=radius;
    bool wrapped=moving && returning;
    if(wrapped){done.reset();at=home;}
    size_t n=0;
    if(moving && incoming!=Count && incoming!=featured){
        upcoming[n++]=incoming;at=to;
        listed.set(incoming);done.set(incoming);
    }
    while(n<upcoming.size()){
        double goal=at;
        auto id=nextType(goal,done,at);
        if(id==Count){
            if(wrapped)break;
            wrapped=true;done.reset();at=home;continue;
        }
        if(listed[id])break;
        listed.set(id);done.set(id);
        upcoming[n++]=id;at=std::max(at,goal);
    }
}

// Keep each place in the shuffled order on the contact itself. A refresh
// can reorder the distance-sorted array without reshuffling the current stop.
bool FullMapView::selectContact(Tick now){
    size_t next=SIZE_MAX;
    unsigned total=position;
    for(size_t i=0;i<targets.size();++i){
        auto& t=targets[i];
        if(!t.queued)continue;
        if(t.type!=featured || !inFrame(t)){t.queued=0;continue;}
        ++total;
        if(next==SIZE_MAX || t.queued<targets[next].queued)next=i;
    }
    if(next==SIZE_MAX)return false;
    targets[next].queued=0;
    const auto& note=targets[next].item.aprs;
    // Count only settled viewing time. Split the minimum evenly over sparse
    // stops, preserving the usual cadence on solo tours and longer APRS notes.
    Tick hold=note?note->duration(true)*1000:dwell;
    if(total<3 && !singleCategory())hold=std::max(hold,minimumStop/total);
    focus=next;focusAt=now+hold;++position;
    return true;
}

bool FullMapView::beginLayer(Metric id,Tick now){
    if(id==Count || (id==PollutionMap && !pollution))return false;
    vector<size_t> candidates;
    for(size_t i=0;i<targets.size();++i){
        auto& t=targets[i];
        t.queued=0;
        if(t.type!=id)continue;
        const bool replay=id==Aircraft && !t.remaining(now) && t.item.utc+15<utc;
        if(t.item.trackId && (id!=featured || !position || replay)){
            t.start(now,utc);
            // Keep a fresh lead-in inside the view when its actual report
            // is on screen, including the first frame of a solo category.
            while(t.interpolate(now) && !inFrame(t) && t.buffered>.1)t.buffered*=.5;
            if(!inFrame(t)){t.buffered=0;t.interpolate(now);}
            if(t.remaining(now)>0 && inFrame(t))tracking=true;
        }
        if(inFrame(t))candidates.push_back(i);
    }
    if(candidates.empty() && id!=PollutionMap)return false;
    // collect() sorted reports by distance. Shuffle the highlighted set
    // after selecting it, leaving outer contacts on the map for context.
    auto priority=[&](size_t i){return targets[i].item.airPriority;};
    if(id==Aircraft)std::stable_sort(candidates.begin(),candidates.end(),
        [&](size_t a,size_t b){return priority(a)>priority(b);});
    if(candidates.size()>stopLimit)candidates.resize(stopLimit);
    auto regular=std::find_if(candidates.begin(),candidates.end(),
        [&](size_t i){return priority(i)==AirPriority::Routine;});
    std::shuffle(regular,candidates.end(),rng);
    // Do not show the last object again immediately on the next lap.
    if(regular==candidates.begin() && candidates.size()>1 && candidates.front()==focus)
        std::swap(candidates.front(),candidates.back());
    for(size_t n=0;n<candidates.size();++n)targets[candidates[n]].queued=unsigned(n+1);
    if(id!=featured){
        priorQueue=upcoming;previousType=featured;featured=id;fadeStart=now;
    }
    position=0;
    if(id==PollutionMap){focus=SIZE_MAX;focusAt=now+12000;return true;}
    return selectContact(now);
}

void FullMapView::zoomTo(double goal,Tick now,bool inward){
    from=radius;to=goal;phaseStart=now;
    moving=std::abs(std::log(to/from))>.001;
    returning=moving && inward;
    // Travel at a similar perceived speed for a harbor and a continent.
    duration=Tick(std::min(8900.,1450+1850*std::abs(std::log(to/from))));
    if(!moving)radius=to;
}

void FullMapView::advance(Tick now){
    if(!radius || now<phaseStart){
        completed.reset();featured=previousType=incoming=Count;
        focus=SIZE_MAX;focusAt=0;position=0;fade=1;
        home=nearRadius;
        double initial=home;
        if(nextType(initial)!=Count){
            bool local=!targets.empty() && targets.front().item.miles<=nearRadius;
            home=singleCategory() || local?initial:std::min(initial,nearRadius);
        }
        // The opening frame must already include the nearest aircraft.
        // A later arrival still waits for the next stop to change the zoom.
        size_t planes=0;double flightSpan=0;
        for(auto& t:targets)if(t.type==Aircraft){
            flightSpan=std::max(flightSpan,extent(t)*1.06);
            if(++planes==FlightGrid::limit){home=std::max(home,flightSpan);break;}
        }
        phaseStart=now;radius=from=to=home;moving=returning=false;
    }
    tracking=false;
    for(auto& t:targets){
        if(t.type==featured && t.interpolate(now) && inFrame(t))tracking=true;
    }
    bool landed=false;
    if(moving){
        double u=std::min(1.,double(now-phaseStart)/duration);
        // Blend two zero-slope curves for a gentler middle speed on long zooms.
        double ease=u*u*(.55*(3-2*u)+.45*u*(10+u*(6*u-15)));
        radius=from*std::pow(to/from,ease);
        if(u>=1){
            if(returning)completed.reset();
            radius=to;moving=returning=false;phaseStart=now;landed=true;
        }
    }
    if(targets.empty() && !pollution){
        focus=SIZE_MAX;position=0;
        featured=previousType=incoming=Count;completed.reset();fade=1;
        if(radar.empty() && cables.empty() && !clouds){
            radius=home;moving=returning=false;
        }
        if(!moving && radius>home)zoomTo(home,now,true);
    }else{
        if(featured!=Count && (!config.readingOn(featured) || (featured==PollutionMap && !pollution))){
            featured=previousType=Count;focus=SIZE_MAX;fade=1;
        }
        // Keep the outgoing report in the sidebar during travel. Only start
        // a new dwell after the camera has come to a complete stop.
        bool choose=false;
        if(landed){
            choose=!beginLayer(incoming,now);
            incoming=Count;
        }else if(!moving && (featured==Count || now>=focusAt ||
                (featured!=PollutionMap && (focus>=targets.size() || !inFrame(targets[focus]))))){
            choose=featured==Count || !selectContact(now);
            if(choose && featured!=Count)completed.set(featured);
        }
        if(choose){
            double goal=radius;
            Metric next=nextType(goal);
            if(singleCategory()){
                completed.reset();
                home=std::max(radius,goal);
            }else if(next==Count){
                // All categories have had a turn. This is the only inward leg.
                zoomTo(home,now,true);
                if(!moving){
                    completed.reset();
                    next=nextType(goal);
                }
            }
            if(next!=Count){
                zoomTo(std::max(radius,goal),now,false);
                if(moving){
                    incoming=next;
                    if(focus>=targets.size() && featured!=PollutionMap){
                        // A remote-only feed has no outgoing local selection.
                        for(size_t i=0;i<targets.size();++i)if(targets[i].type==next){
                            focus=i;featured=next;position=0;break;
                        }
                    }
                }else if(!beginLayer(next,now)){
                    completed.set(next);focus=SIZE_MAX;
                }
            }
        }
    }
    previewQueue();
    visible=std::count_if(targets.begin(),targets.end(),[&](const auto& t){return inFrame(t);});
    if(!config.animate || previousType==Count || featured==Count || now<fadeStart)fade=1;
    else{
        float t=std::min(1.f,float(now-fadeStart)/360.f);
        fade=t*t*(3-2*t);
    }
}

float FullMapView::opacity(Metric type)const{
    if(featured==Count)return 1;
    float weight=type==featured?fade:type==previousType?1-fade:0;
    if(type==Fires || type==Wildfires)return .82f+.18f*weight;
    return .36f+.64f*weight;
}


namespace {
using namespace Gdiplus;
const Color ice(144,216,246),signal(102,255,201),paper(239,249,250);
Color dim(Color value,BYTE alpha){return Color(alpha,value.GetR(),value.GetG(),value.GetB());}
Color tint(Metric id,Color hot){
    switch(id){
    case Aircraft:return ice;
    case Marine:case CruiseShips:case Ocean:case Water:return signal;
    case Satellites:case CrewStations:case LaunchBar:return Color(251,211,123);
    case Fires:case Wildfires:return Color(255,51,47);
    case Lightning:case Volcano:case Quakes:case FlightRestrictions:return Color(255,111,85);
    case Aprs:case Repeater:case Broadcast:case RadioWx:case Towers:return Color(172,160,255);
    default:return hot;
    }
}
struct Plot {
    Graphics& g;
    const FullMapView& view;
    const Config& c;
    float width,height,cx,cy,scale,u;
    Color hot;
    const Skin* theme=nullptr;
    Color ice{144,216,246},signal{102,255,201},paper{239,249,250};
    std::vector<RectF> reserved;
    // A dense map uses the same two label sizes dozens of times per frame.
    std::map<std::pair<bool,float>,Font> fonts;
    Plot(Graphics& graphics,const FullMapView& v):g(graphics),view(v),c(v.config),
        width(float(v.mapWidth)),height(float(v.mapHeight)),cx(width/2),cy(height/2),
        scale(float(cy/v.radius)),u(v.unit),hot(GetRValue(c.color),GetGValue(c.color),GetBValue(c.color)){
        if(auto skin=c.theme();skin && skin->tacticalMap){
            theme=skin;
            auto ink=[&](Skin::Ink i){
                auto rgb=skin->colors[i];return Color(GetRValue(rgb),GetGValue(rgb),GetBValue(rgb));
            };
            ice=ink(Skin::Signal);signal=ink(Skin::Guide);paper=ink(Skin::Paper);
            if(c.color==orange)hot=ink(Skin::Primary);
        }
    }
    Color layer(Metric type,Color ink,int alpha=255)const{
        return dim(ink,BYTE(alpha*view.opacity(type)+.5f));
    }
    void line(float x,float y,float xx,float yy,Color ink,float weight=1){
        Pen p(ink,weight);g.DrawLine(&p,x,y,xx,yy);
    }
    void box(float x,float y,float w,float h,Color ink){
        SolidBrush brush(ink);g.FillRectangle(&brush,x,y,w,h);
    }
    void circle(float x,float y,float r,Color ink,float stroke=1){
        Pen pen(ink,stroke);g.DrawEllipse(&pen,x-r,y-r,r*2,r*2);
    }
    void label(const wstring& value,float x,float y,float w,float size,Color ink,
               bool right=false,bool mono=false,bool wrap=false){
        if(value.empty() || w<=0)return;
        auto face=c.language==Language::Japanese || c.language==Language::Korean || c.language==Language::Chinese?
            c.locale().font:theme?theme->fonts[mono?Skin::Digits:Skin::Body].c_str():
            mono?L"Consolas":L"Bahnschrift";
        auto& font=fonts.try_emplace(std::make_pair(mono,size),face,size,FontStyleRegular,UnitPixel).first->second;
        StringFormat fmt;
        fmt.SetFormatFlags(wrap?StringFormatFlagsLineLimit:StringFormatFlagsNoWrap);
        fmt.SetLineAlignment(StringAlignmentCenter);
        fmt.SetAlignment(right?StringAlignmentFar:StringAlignmentNear);
        fmt.SetTrimming(StringTrimmingEllipsisCharacter);
        SolidBrush brush(ink);
        float h=size*(wrap?2.85f:1.66f);
        g.DrawString(value.c_str(),-1,&font,RectF(x,y-h*.5f,w,h),&fmt,&brush);
    }
    bool room(const RectF& r)const{
        if(r.X<3 || r.Y<3 || r.GetRight()>width-3 || r.GetBottom()>height-3)return false;
        for(auto& other:reserved)if(other.IntersectsWith(r))return false;
        return true;
    }
    void brackets(float x,float y,float w,float h,float len,float weight,Color ink){
        Pen pen(ink,weight);pen.SetLineJoin(LineJoinMiter);
        for(int i:{0,1})for(int j:{0,1}){
            float a=x+w*i,b=y+h*j;
            PointF points[]={{a+len*(1-2*i),b},{a,b},{a,b+len*(1-2*j)}};
            g.DrawLines(&pen,points,3);
        }
    }
    void background(){
        // Chart grid is screen-aligned. The calibrated rings move with the terrain.
        int nx=std::max(2,int(cx/(63*u))),ny=std::max(2,int(cy/(63*u)));
        g.SetSmoothingMode(SmoothingModeNone);
        for(int i=-nx;i<=nx;++i)line(cx+i*cx/nx,0,cx+i*cx/nx,height,dim(ice,i?40:92));
        for(int i=-ny;i<=ny;++i)line(0,cy+i*cy/ny,width,cy+i*cy/ny,dim(ice,i?40:92));
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        double step=std::pow(2.,std::floor(std::log2(view.radius/2.1)));
        for(int i=1;i<=10;i++){
            float r=float(step*i*scale);
            if(r>std::hypot(cx,cy))break;
            circle(cx,cy,r,dim(ice,i%2?43:79));
            if(i==2)for(int a=0;a<360;a+=5){
                float dx=float(std::sin(a*deg)),dy=float(std::cos(a*deg));
                float len=(a%30?2:5)*u;
                line(cx+r*dx,cy+r*dy,cx+(r+len)*dx,cy+(r+len)*dy,dim(ice,140));
            }
        }
        if(theme){
            // Six radar sectors, with a broken outer scale and a three-arc
            // reticle around home. No moving header marks.
            float r=std::min(cx,cy)*.78f;
            for(int k=0;k<6;k++){
                float a=float(k*60*deg);
                float x=std::cos(a),y=std::sin(a);
                line(cx+x*r*.43f,cy+y*r*.43f,cx+x*r,cy+y*r,dim(hot,79),u*.7f);
                Pen ring(dim(hot,130),u);
                g.DrawArc(&ring,cx-r,cy-r,2*r,2*r,k*60+2.f,9.f);
            }
        }
        for(auto& path:view.cables){
            PointF last;bool have=false;
            for(auto& p:path){
                double lat=p.y/10.,lon=p.x/10.;
                double d=distanceMiles(c.place.lat,c.place.lon,lat,lon);
                double angle=bearingTo(c.place,lat,lon)*deg;
                PointF pt(cx+float(scale*d*std::sin(angle)),cy-float(scale*d*std::cos(angle)));
                if(have && std::hypot(pt.X-last.X,pt.Y-last.Y)<scale*850 &&
                   (std::min(pt.X,last.X)<width && std::max(pt.X,last.X)>0 &&
                    std::min(pt.Y,last.Y)<height && std::max(pt.Y,last.Y)>0))
                    line(pt.X,pt.Y,last.X,last.Y,layer(Cables,signal,73));
                last=pt;have=true;
            }
        }
        // Perimeters are only drawn for matching, still active WFIGS reports.
        // Separate rings preserve islands. No size or radius is guessed.
        if(view.boundaries){
            Pen border(Color(235,255,55,51),std::max(1.3f,u*1.3f));
            border.SetLineJoin(LineJoinRound);
            for(const auto& t:view.targets)if(t.type==Wildfires && !t.item.incidentId.empty()){
                auto it=view.boundaries->find(t.item.incidentId);
                if(it==view.boundaries->end() || it->second.observed+14*86400<=view.utc)continue;
                vector<PointF> points;
                for(auto& ring:it->second.rings){
                    points.clear();
                    for(auto& pt:ring)points.emplace_back(cx+pt.east*scale,cy-pt.north*scale);
                    if(points.size()>=4)g.DrawLines(&border,points.data(),int(points.size()));
                }
            }
        }
        for(auto& t:view.targets)if(auto area=t.item.restriction){
            for(auto& outline:area->outlines){
                vector<PointF> poly;
                for(auto& pt:outline)poly.push_back({cx+pt.east*scale,cy-pt.north*scale});
                if(poly.size()<3)continue;
                bool active=std::any_of(area->windows.begin(),area->windows.end(),[&](auto& w){return w.start<=view.utc && view.utc<w.end;});
                Color color=active?Color(255,88,69):hot;
                Pen p(layer(t.type,color,185),u);SolidBrush b(layer(t.type,color,23));
                if(!active)p.SetDashStyle(DashStyleDash);
                g.FillPolygon(&b,poly.data(),int(poly.size()));
                g.DrawPolygon(&p,poly.data(),int(poly.size()));
            }
        }
    }
    void symbol(Metric id,float x,float y,float heading,Color color,float size){
        auto state=g.Save();
        g.TranslateTransform(x,y);
        g.ScaleTransform(size,size);
        if(heading>=0)g.RotateTransform(heading);
        Pen pen(color,1.25f);SolidBrush brush(color),dark(Color(4,14,23));
        switch(id){
        case Aircraft:{
            PointF shape[]={{0,-7},{1,-5},{1,-2},{6,1},{6,2},{1,1},{1,4},{2.5f,5.5f},{2.5f,6},{0,5.5f},{-2.5f,6},{-2.5f,5.5f},{-1,4},{-1,1},{-6,2},{-6,1},{-1,-2},{-1,-5}};
            g.FillPolygon(&brush,shape,int(std::size(shape)));
            break;
        }
        case Marine:case CruiseShips:{
            PointF hull[]={{0,-7},{3,-2},{3,5},{-3,5},{-3,-2}};
            g.FillPolygon(&brush,hull,5);
            if(id==CruiseShips)g.DrawEllipse(&pen,-8,-8,16,16);
            break;
        }
        case Satellites:case CrewStations:
            g.RotateTransform(-38.f);
            g.FillRectangle(&brush,-2,-3,4,6);g.DrawLine(&pen,-7,0,7,0);
            for(int a:{-8,4})g.FillRectangle(&brush,a,-2,4,4);
            break;
        case Fires:g.FillRectangle(&brush,-3,-3,6,6);break;
        case Wildfires:
            g.DrawEllipse(&pen,-6,-6,12,12);g.FillRectangle(&brush,-3,-3,6,6);break;
        case Quakes:case Volcano:
            g.DrawEllipse(&pen,-5,-5,10,10);g.FillEllipse(&brush,-2,-2,4,4);break;
        case Aprs:case Towers:case Repeater:case RadioWx:case Broadcast:
            g.DrawLine(&pen,0,-1,0,5);g.FillEllipse(&brush,-2,-3,4,4);
            g.DrawArc(&pen,-5,-6,10,10,130,100);g.DrawArc(&pen,-5,-6,10,10,-50,100);break;
        case LaunchBar:case Plants:{
            PointF tri[]={{0,-5},{5,4},{-5,4}};
            g.DrawPolygon(&pen,tri,3);break;
        }
        default:
            g.RotateTransform(45.f);g.FillRectangle(&dark,-3,-3,6,6);g.DrawRectangle(&pen,-3,-3,6,6);
        }
        g.Restore(state);
    }
    // Place tags on whichever side of the marker has free space. Reserve
    // the selected callout before placing ordinary symbols and city names.
    bool tag(float x,float y,wstring value,Color color,int tier){
        if(value.empty())return false;
        float size=(tier==2?12.f:tier==1?9.4f:9.1f)*u;
        if(value.size()>26)value=value.substr(0,25)+L"…";
        bool wide=std::any_of(value.begin(),value.end(),[](auto ch){return ch>0x2fff;});
        float w=std::min(width*.44f,size*(value.size()*(wide?1.05f:.58f)+1.1f));
        float h=size*1.68f,gap=(tier==2?22:tier==1?9:4)*u;
        for(float offset:{0.f,-1.f,1.f,-2.f,2.f})for(int side:{1,-1}){
            if(tier<2 && std::abs(offset)>1)continue;
            RectF r(x+(side>0?gap:-gap-w),y+h*(offset-.5f),w,h);
            if(!room(r))continue;
            reserved.push_back(r);
            if(tier==2){
                line(x+side*13*u,y,x+side*gap,r.Y+h*.5f,color,1.2f*u);
                box(r.X,r.Y,w,h,color);
                label(value,r.X+2*u,r.Y+h*.5f,w-4*u,size,Color(0,9,14),false,true);
            }else{
                box(r.X,r.Y,w,h,Color(tier==1?color.GetA()*188/225:188,3,12,18));
                label(value,r.X+u,r.Y+h*.5f,w-2*u,size,color,false,true);
            }
            return true;
        }
        return false;
    }

    void wakes(){
        // A short, tapered wake drawn in map coordinates stays attached
        // during a zoom. Older observations fade in time as well as distance.
        for(size_t i=0;i<view.targets.size();++i){
            const auto& t=view.targets[i];
            if(t.type!=view.featured || !t.segment || t.segment>=t.trail.size())continue;
            const bool selected=i==view.focus;
            float x=cx+float(t.plotted.east)*scale,y=cy-float(t.plotted.north)*scale;
            const float limit=(selected?80:53)*u;
            if(x<-limit || y<-limit || x>width+limit || y>height+limit)continue;
            float used=0;
            Color ink=selected?paper:tint(t.type,hot);
            for(size_t j=t.segment;j>0 && used<limit;--j){
                const auto& f=t.trail[j-1];
                float xx=cx+float(f.east)*scale,yy=cy-float(f.north)*scale;
                float len=std::hypot(xx-x,yy-y);
                if(len<.35f)continue;
                float span=std::min(limit-used,len);
                float age=float(view.utc-std::min(view.utc,t.trail[j].stamp));
                float strength=std::max(0.f,1-age/(t.type==Aircraft?50.f:300.f));
                // Leave a small fix dot at the previous report when it
                // clears the icon. Do not stretch short movements on screen.
                if(len<=span && used+len>7*u){
                    float r=u*(selected?1.35f:1.f);
                    box(xx-r,yy-r,2*r,2*r,layer(t.type,ink,int(165*strength*(1-(used+len)/limit))));
                }
                int steps=std::clamp(int(span/(4*u)),1,16);
                for(int k=0;k<steps;++k){
                    float a=span*k/steps,b=span*(k+1)/steps;
                    float fade=1-(used+(a+b)*.5f)/limit;
                    if(j==1)fade*=1-(a+b)*.5f/span;
                    fade=std::sqrt(std::max(0.f,fade));
                    auto color=layer(t.type,ink,int((selected?255:220)*strength*fade));
                    line(x+(xx-x)*a/len,y+(yy-y)*a/len,x+(xx-x)*b/len,y+(yy-y)*b/len,
                         color,u*(selected?1.9f:1.4f)*(.65f+.45f*fade));
                }
                used+=span;x=xx;y=yy;
            }
        }
    }
    // The chosen city stays attached to the fixed center, independently of
    // the atlas' zoom-dependent city list. Reserve the label before placing
    // moving callsigns, with a second position for a highlight at the origin.
    void locationLabel(const wstring& name){
        reserved.emplace_back(cx-7*u,cy-7*u,14*u,14*u);
        if(name.empty())return;
        Font font(c.locale().font,11.5f*u,FontStyleRegular,UnitPixel);
        StringFormat fmt;
        fmt.SetFormatFlags(StringFormatFlagsNoWrap);
        fmt.SetTrimming(StringTrimmingEllipsisCharacter);
        RectF bounds;
        g.MeasureString(name.c_str(),-1,&font,PointF(0,0),&fmt,&bounds);
        float w=std::min(width*.44f,bounds.Width+12*u),h=18*u;
        RectF rect(cx-w*.5f,cy+12*u,w,h);
        auto clear=[&](){
            if(!room(rect))return false;
            for(const auto& t:view.targets)if(t.type==Wildfires || t.type==Fires){
                float x=cx+float(t.east)*scale,y=cy-float(t.north)*scale;
                if(rect.IntersectsWith(RectF(x-4*u,y-4*u,8*u,8*u)))return false;
            }
            return true;
        };
        for(float gap:{12.f,-12.f,21.f,-21.f,36.f,-36.f}){
            rect.Y=cy+gap*u-(gap<0?h:0);
            if(clear())break;
        }
        reserved.push_back(rect);
        box(rect.X,rect.Y,w,h,Color(228,2,15,22));
        brackets(rect.X,rect.Y,w,h,3*u,u,dim(signal,175));
        fmt.SetAlignment(StringAlignmentCenter);
        fmt.SetLineAlignment(StringAlignmentCenter);
        SolidBrush text(signal);
        g.DrawString(name.c_str(),-1,&font,rect,&fmt,&text);
    }
    void contacts(){
        const auto& points=view.targets;
        auto selected=view.focus;
        int cap=std::clamp(int(width*height/(u*u*4400)),20,240);
        if(view.widget)reserved.emplace_back(0,0,90*u,20*u);
        int labels=0;
        reserved.emplace_back(width-160*u,0,160*u,28*u);
        reserved.emplace_back(0,height-32*u,160*u,32*u);
        reserved.emplace_back(width-212*u,height-27*u,212*u,27*u);
        reserved.emplace_back(159*u,height-22*u,std::max(0.f,width-370*u),22*u);
        bool onMap=false;
        if(selected<points.size()){
            const auto& p=points[selected].plotted;
            onMap=std::abs(p.east)*scale<cx-18*u && std::abs(p.north)*scale<cy-18*u;
        }
        if(onMap){
            auto& t=points[selected];
            float x=cx+float(t.plotted.east)*scale,y=cy-float(t.plotted.north)*scale;
            reserved.emplace_back(x-17*u,y-17*u,34*u,34*u);
        }
        auto location=upper(c.place.name);
        locationLabel(location);
        if(onMap){
            const auto& t=points[selected];
            tag(cx+float(t.plotted.east)*scale,cy-float(t.plotted.north)*scale,t.item.name,hot,2);
        }
        struct Mark {size_t i;float x,y;};
        vector<Mark> marks;
        // One pass per layer before filling the remaining space by distance.
        ReadingSet seen;
        for(int pass=0;pass<2;pass++)for(size_t i=0;i<points.size();++i){
            auto& t=points[i];
            if(i==selected)continue;
            float x=cx+float(t.plotted.east)*scale,y=cy-float(t.plotted.north)*scale;
            if(x<5*u || x>width-5*u || y<5*u || y>height-5*u)continue;
            if(pass==0 && seen[t.type])continue;
            RectF r(x-6*u,y-6*u,12*u,12*u);
            if(room(r) && int(marks.size())<cap){
                marks.push_back({i,x,y});reserved.push_back(r);
                seen.set(t.type);
            }else if(pass==1){
                bool overlap=false;
                for(auto& m:marks)if(m.i==i){overlap=true;break;}
                if(!overlap && room({x-u,y-u,2*u,2*u}))
                    box(x-u,y-u,2*u,2*u,layer(t.type,tint(t.type,hot),129));
            }
        }
        // Establish geographic context before secondary contact labels.
        float zoom=view.base.height?float(view.base.range/view.radius)*height/view.base.height:1;
        int cities=0;
        for(auto& city:view.base.cities){
            if(cities>=std::max(6,cap/5))break;
            float x=cx+city.x*zoom,y=cy+city.y*zoom;
            if(!room({x-2*u,y-2*u,4*u,4*u}))continue;
            auto caption=upper(city.name);
            if(caption==location)continue;
            if(view.base.airField){
                float east=(x-cx)/scale,north=(cy-y)/scale;
                if(std::abs(east)<=AirField::span/2 && std::abs(north)<=AirField::spacing*(AirField::rows/2))
                    caption+=format(L"  %.0f",view.pollution->sample(east,north));
            }
            if(tag(x,y,caption,view.base.airField?paper:Color(153,186,201),0)){
                ++cities;box(x-u,y-u,2*u,2*u,ice);
                reserved.emplace_back(x-2*u,y-2*u,4*u,4*u);
            }
        }
        for(auto& mark:marks){
            auto& t=points[mark.i];
            auto color=t.item.cautionUntil>view.utc?Color(255,73,53):tint(t.type,hot);
            symbol(t.type,mark.x,mark.y,float(t.plotted.heading),layer(t.type,color),u);
            if(labels<cap/3 && tag(mark.x,mark.y,t.item.name,layer(t.type,color,225),1))++labels;
        }
        geography::landmarks(g,view.base,cx,cy,zoom,u,true,std::clamp(cap/19,3,9),reserved,
            [&](const RectF& r){return room(r);},
            [&](float x,float y,const wstring& s,Color color){return tag(x,y,s,color,0);});
        brackets(cx-5*u,cy-5*u,10*u,10*u,4*u,1.3f*u,signal);
        box(cx-u,cy-u,2*u,2*u,paper);
        // Keep a red pixel even in a dense cluster that lost the label
        // collision test, or if a different category is currently featured.
        for(auto& t:points)if(t.type==Fires || t.type==Wildfires){
            float x=cx+float(t.east)*scale,y=cy-float(t.north)*scale;
            if(x<0 || x>width || y<0 || y>height)continue;
            float r=(t.type==Wildfires?3.2f:2.7f)*u;
            box(x-r,y-r,2*r,2*r,layer(t.type,tint(t.type,hot)));
        }
        if(onMap){
            const auto& t=points[selected];
            float x=cx+float(t.plotted.east)*scale,y=cy-float(t.plotted.north)*scale;
            circle(x,y,13*u,hot,1.4f*u);
            brackets(x-16*u,y-16*u,32*u,32*u,6*u,1.2f*u,signal);
            symbol(t.type,x,y,float(t.plotted.heading),t.type==Wildfires || t.type==Fires?tint(t.type,hot):paper,1.26f*u);
        }else if(selected<points.size()){
            // A distant subject can be beyond the frame during travel.
            // Point along its bearing without giving it a false map position.
            const auto& t=points[selected];
            double dist=std::max(.0001,std::hypot(t.plotted.east,t.plotted.north));
            float dx=float(t.plotted.east/dist),dy=float(-t.plotted.north/dist);
            float r=1/std::max(std::abs(dx)/std::max(1.f,cx-18*u),
                               std::abs(dy)/std::max(1.f,cy-36*u));
            for(int k:{0,1}){
                float x=cx+dx*(r-k*6*u),y=cy+dy*(r-k*6*u);
                for(int sign:{-1,1})line(x,y,x-(6*dx+sign*5*dy)*u,y-(6*dy-sign*5*dx)*u,
                                         k?dim(hot,144):hot,1.8f*u);
            }
        }
    }
    void surround(){
        auto state=g.Save();g.ScaleTransform(u,u);
        float w=width/u,h=height/u;
        if(theme){
            for(int i=0;i<4;i++){
                float x=7+i*6.f;
                PointF slash[]={{x,13},{x+4,5},{x+8,5},{x+4,13}};
                SolidBrush brush(i==3?signal:hot);g.FillPolygon(&brush,slash,4);
            }
            if(view.widget && w<550)label(format(L"%03u",unsigned(view.visible)),36,9,32,11,signal,false,true);
        }
        if(view.widget && w<550){
            auto radius=distance(view.radius)+L" "+c.tr(L"MI");
            box(w-76,1,75,17,Color(215,1,10,16));
            label(radius,w-75,9,70,10.3f,ice,true,true);
            if(!theme)label(format(L"%u ",unsigned(view.visible))+upper(c.tr(L"In view")),5,10,w-87,9.8f,ice,false,true);
        }else{
        box(w-151,0,151,22,Color(219,1,10,16));
        label(format(L"%u  /  ",unsigned(view.visible))+upper(c.tr(L"In view")),w-148,11,138,11,ice,true,true);
        double d=80*u/scale;
        double base=std::pow(10.,std::floor(std::log10(d)));
        d=base*(d/base<1.5?1:d/base<3.5?2:d/base<7.5?5:10);
        float end=12+float(d*scale/u);
        box(0,h-30,155,30,Color(198,1,10,16));
        line(12,h-8,end,h-8,ice,u);
        for(float x:{12.f,end,(end+12)/2})line(x,h-12,x,h-6,ice,u);
        label(distance(d)+L" "+c.tr(L"MI"),10,h-20,127,10,ice,false,true);
        }
        wstring attribution;
        auto addCredit=[&](const wchar_t* name){
            if(!attribution.empty())attribution+=L"   /   ";
            attribution+=name;
        };
        if(std::any_of(view.targets.begin(),view.targets.end(),[&](auto& t){
            return (t.type==Marine || t.type==CruiseShips) && view.extent(t)<=view.radius*1.1;
        }))addCredit(L"AISHub contributors · aishub.net");
        if(view.clouds)addCredit(L"Open-Meteo");
        if(!view.radar.empty() && view.radarRange>0)addCredit(L"RainViewer");
        if(!view.cables.empty())addCredit(L"TeleGeography");
        if(view.widget && w<550){
            if(!attribution.empty()){
                box(0,h-24,w,24,Color(195,1,10,16));
                label(attribution,4,h-12,w-8,8.8f,ice,false,false,true);
            }else{
                label(format(L"%+.3f°  %+.3f°  ↑ N",c.place.lat,c.place.lon),6,h-10,w-12,9.6f,ice,true,true);
            }
            g.Restore(state);return;
        }
        if(!attribution.empty()){
            float span=std::min(w-385,12+float(attribution.size())*5.5f);
            if(span>0){
                float x=(w-span)*.5f-24;
                box(x,h-20,span,20,Color(200,1,10,16));
                label(attribution,x+4,h-10,span-8,8.8f,ice,false,true);
            }
        }
        box(w-201,h-25,201,25,Color(198,1,10,16));
        label(format(L"%07.3f°%lc  %08.3f°%lc   ↑ N",std::abs(c.place.lat),c.place.lat<0?L'S':L'N',
              std::abs(c.place.lon),c.place.lon<0?L'W':L'E'),w-199,h-12,190,10.5f,ice,true,true);
        g.Restore(state);
    }
    // The APRS text window is the only scrolling region. Fit the actual
    // glyphs (including fallback fonts) without trimming packet contents.
    float aprsComment(const AprsReport& note,Tick now,float w,float top){
        Tick span=note.duration(true)*1000;
        Tick remain=view.focusAt>now?view.focusAt-now:0;
        Tick elapsed=view.position?(span-std::min(span,remain))/1000:0;
        int first=note.firstLine(elapsed,true);
        size_t steps=note.scrollSteps(true);
        size_t count=std::min(note.wideLines.size(),AprsReport::visibleLines);
        label(upper(c.tr(note.title)),0,top+11,w,10.4f,hot,false,true);
        const float textWidth=w-(steps?8:1),start=top+23,spacing=15;
        StringFormat fmt(StringFormat::GenericTypographic());
        fmt.SetFormatFlags(StringFormatFlagsNoWrap|StringFormatFlagsNoClip);
        fmt.SetLineAlignment(StringAlignmentCenter);
        Font font(L"Consolas",11.8f,FontStyleRegular,UnitPixel);
        SolidBrush ink(paper);
        for(size_t i=0;i<count;++i){
            const auto& s=note.wideLines[first+i];
            RectF bounds;
            g.MeasureString(s.c_str(),-1,&font,PointF(0,0),&fmt,&bounds);
            auto saved=g.Save();
            g.TranslateTransform(1.f,start+(i+.5f)*spacing);
            float fit=std::min(1.f,(textWidth-2)/std::max(1.f,bounds.Width));
            g.ScaleTransform(fit,fit);
            g.DrawString(s.c_str(),-1,&font,PointF(0,0),&fmt,&ink);
            g.Restore(saved);
        }
        if(steps){
            float length=spacing*count,thumb=std::max(10.f,length*count/note.wideLines.size());
            box(w-3,start,2,length,dim(ice,65));
            box(w-3,start+(length-thumb)*first/steps,2,thumb,hot);
        }
        float bottom=start+spacing*count+6;
        line(0,bottom,w,bottom,dim(ice,125),u);
        return bottom+6;
    }
    float queueRows(float w,Metric current){
        const auto& next=view.upcoming;
        int rows=int(std::count_if(next.begin(),next.end(),[](Metric id){return id!=Count;}));
        if(!rows)return 0;
        // One row rolls out into the fixed title as the new last item enters.
        constexpr float pitch=14,top=24;
        float offset=view.priorQueue[0]==current?(1-view.fade)*pitch:0;
        auto saved=g.Save();
        g.SetClip(RectF(0,top,w,pitch*rows),CombineModeIntersect);
        auto row=[&](int index,Metric id){
            float y=top+(index+.5f)*pitch+offset;
            auto name=upper(c.tr(readingName(id)));
            auto ink=dim(ice,BYTE(std::clamp(235.f-52*(index+offset/pitch),90.f,255.f)));
            label(name,20,y,w-20,std::min(10.3f,213.f/std::max<size_t>(1,name.size())),ink);
        };
        if(offset>0)row(-1,current);
        for(int i=0;i<rows;++i){
            label(format(L"+%d",i+1),0,top+(i+.5f)*pitch,19,9.2f,dim(signal,218-i*38),false,true);
            row(i,next[i]);
        }
        g.Restore(saved);
        line(0,top+pitch*rows+2,w,top+pitch*rows+2,dim(ice,96));
        return pitch*rows+6;
    }
    void side(Tick now){
        auto state=g.Save();
        g.TranslateTransform(width+view.sideGap*u,0);
        g.ScaleTransform(u,u);
        float w=view.sideWidth,h=height/u;
        if(view.widget)box(-3,0,w+5,h,Color(255,5,14,21));
        auto active=view.focus<view.targets.size()?&view.targets[view.focus]:nullptr;
        const bool air=view.featured==PollutionMap && view.pollution;
        auto id=active?active->type:air?PollutionMap:Count;
        auto color=active?tint(id,hot):ice;
        auto title=upper(c.tr(id!=Count?readingName(id):L"Regional map"));
        PointF ribbon[]={{0,0},{w,0},{w-9,21},{0,21}};
        SolidBrush ink(hot);
        if(theme){
            box(0,0,w,21,Color(255,46,23,8));
            box(0,0,2,21,hot);
            line(2,20,w-11,20,hot);line(w-11,20,w,12,hot);
            for(int i=0;i<3;i++)line(w-9+i*3.f,3,w-12+i*3.f,9,signal,1.5f);
        }else g.FillPolygon(&ink,ribbon,4);
        bool progress=active && view.position>0;
        float room=w-17-(progress?39:0);
        label(title,4,10,room,std::clamp(room*1.65f/std::max<size_t>(1,title.size()),8.7f,12.f),theme?hot:Color(0,0,0));
        if(progress){
            unsigned total=view.position+unsigned(std::count_if(view.targets.begin(),view.targets.end(),
                [&](auto& t){return t.queued && t.type==id && (view.moving || view.inFrame(t));}));
            label(format(L"%02u/%02u",view.position,total),w-54,10,39,10.3f,theme?paper:Color(0,0,0),true,true);
        }
        float shift=(view.widget && h<310 && id==Aprs)?0:queueRows(w,id);
        const auto& place=c.place;
        auto name=active?active->item.name:place.name;
        auto description=active?active->item.description(c):wstring(c.tr(L"No reports"));
        if(air){
            Instrument local;local.aqi=view.pollution->values[AirField::count/2];
            description=c.tr(local.airCategory());
        }
        auto note=id==Aprs?active->item.aprs.get():nullptr;
        bool comment=note && !note->wideLines.empty();
        bool tight=view.widget && h<345;
        float nameSize=std::min(name.size()>16?13.5f:17.5f,w/8);
        if(theme && !comment){
            box(0,shift+28,2,26,signal);
            label(name,5,shift+41,w-5,nameSize,paper,false,false,true);
        }else label(name,0,shift+(comment||tight?39:45),w,nameSize,paper,false,false,true);
        if(!description.empty() && description!=name)
            label(description,0,shift+(comment?62:tight?65:77),w,10.6f,theme?signal:color,false,false,true);
        float rule=shift+(comment?76:tight?80:96);
        line(0,rule,w,rule,dim(color,155),u);
        vector<FieldValue> fields;
        if(active){
            double miles=std::hypot(active->plotted.east,active->plotted.north);
            double bearing=std::fmod(std::atan2(active->plotted.east,active->plotted.north)/deg+360.,360.);
            fields=active->item.fields;
            if(fields.size()>4)fields.resize(4);
            if(fields.size()<=2){
                const double d=miles/earthRadius,a=bearing*deg,lat=c.place.lat*deg;
                double phi=std::asin(std::clamp(std::sin(lat)*std::cos(d)+std::cos(lat)*std::sin(d)*std::cos(a),-1.,1.));
                double lon=c.place.lon+std::atan2(std::sin(a)*std::sin(d)*std::cos(lat),std::cos(d)-std::sin(lat)*std::sin(phi))/deg;
                fields.push_back({L"LATITUDE",format(L"%+.3f",phi/deg),L"°"});
                fields.push_back({L"LONGITUDE",format(L"%+.3f",std::remainder(lon,360.)),L"°"});
            }
            fields.push_back({L"DISTANCE",distance(miles),L"MI"});
            fields.push_back({L"BEARING",format(L"%03u",unsigned(bearing+.5)%360),L"°"});
        }
        if(air){
            auto& data=*view.pollution;
            fields.push_back({L"US AQI",std::to_wstring(data.values[AirField::count/2]),L""});
            fields.push_back({L"PEAK AQI",std::to_wstring(data.values[data.peak]),L""});
            fields.push_back({L"UPDATED",L"",L"",view.pollutionAt});
        }
        float y=comment?aprsComment(*note,now,w,rule):rule+6;
        float step=std::clamp((h-65-y)/std::max(4.f,float(fields.size())),28.f,64.f);
        // On very wide, short displays use compact rows for all the stats.
        bool compact=!fields.empty() && y+step*fields.size()>h-56;
        if(compact)step=(h-56-y)/fields.size();
        for(auto& field:fields){
            if(theme){
                box(0,y,w,step-2,Color(255,27,17,9));
                box(0,y,2,std::max(2.f,step*.45f),hot);
            }
            if(!compact && y+step>h-56)break;
            auto text=field.text(c),unit=c.tr(field.unit);
            if(compact){
                label(upper(c.tr(field.title)),theme?4:0,y+step*.46f,w*.47f-2,9.4f,ice,false,true);
                if(!unit.empty())text+=L" "+unit;
                float size=std::clamp((w*.53f-3)*1.65f/std::max<size_t>(1,text.size()),8.8f,11.f);
                label(text,w*.47f,y+step*.46f,w*.53f,size,theme?paper:hot,true,true);
                y+=step;
                continue;
            }
            label(upper(c.tr(field.title)),theme?5:0,y+6,w-5,9.4f,theme?signal:ice,false,true);
            float pad=unit.empty()?0:std::max(24.f,7.f*unit.size()+4);
            float size=std::min(16.f,std::max(10.f,(w-pad)*1.65f/std::max<size_t>(1,text.size())));
            label(text,theme?4:0,y+step*.64f,w-pad-4,size,theme?paper:hot,false,true);
            if(pad)label(unit,w-pad,y+step*.64f,pad,10,signal,true,true);
            line(0,y+step-2,w,y+step-2,dim(ice,48));
            y+=step;
        }
        if(active){
            wstring source=id==Aircraft?L"adsb.lol":id==Satellites?L"CelesTrak":id==Marine || id==CruiseShips?L"AISHub contributors":
                id==LaunchBar?L"The Space Devs":channel(id).source;
            if(note)source=note->source==AprsReport::World?L"APRS World":
                note->source==AprsReport::Stream?L"APRS-IS":L"aprs.csv";
            // The timestamp remains the actual report time. Never project
            // past a fix or present a cached course as a live observation.
            if(id==Aircraft && active->item.utc && active->item.utc+15<view.utc){
                bool playing=active->remaining(now)>0;
                source=upper(c.tr(playing?L"Replay":L"Cached"));
            }
            label(source,0,h-38,w-47,9.3f,ice);
            bool timed=note && std::any_of(fields.begin(),fields.end(),[&](const auto& f){
                return f.instant==active->item.utc;
            });
            if(active->item.utc && !timed)label(c.timeLabel(active->item.utc),w-50,h-38,50,10,signal,true,true);
        }
        line(0,h-24,w,h-24,dim(hot,160),u);
        label(upper(c.tr(L"Map objects")),0,h-10,w-40,10,hot,false,true);
        label(format(L"%03u",unsigned(view.targets.size())),w-40,h-10,40,13,signal,true,true);
        g.Restore(state);
    }
    void draw(Tick now){
        auto saved=g.Save();
        g.SetClip(RectF(0,0,width,height),CombineModeIntersect);
        background();
        wakes();
        contacts();
        surround();
        g.Restore(saved);
        Pen border(dim(hot,156),1);
        g.DrawRectangle(&border,0.f,0.f,width,height);
        if(theme){
            float d=10*u;
            for(int i:{0,1})for(int j:{0,1}){
                float x=i*width,y=j*height,a=(1-2*i)*d,b=(1-2*j)*d;
                PointF clip[]={{x,y},{x+a,y},{x,y+b}};
                SolidBrush brush(hot);g.FillPolygon(&brush,clip,3);
                line(x+1.5f*a,y,x+3.5f*a,y,signal,1.6f*u);
            }
        }else brackets(0,0,width,height,14*u,2.3f*u,hot);
        side(now);
    }
};
}

// Sample uniform land and water directly. Interpolate coastlines, roads
// and relief at the current camera scale.
static void terrainRows(const FullMapView& v,vector<uint32_t>& dst,int first,int last){
    const auto& b=v.base;
    if(!b.range || b.pixels.empty() || b.width!=v.mapWidth || b.height!=v.mapHeight)return;
    const double factor=v.radius/b.range;
    auto blend=[](uint32_t a,uint32_t b,unsigned t){
        constexpr unsigned mask=0xff00ff;
        return ((((a&mask)*(256-t)+(b&mask)*t)>>8)&mask)|
               ((((a&0xff00)*(256-t)+(b&0xff00)*t)>>8)&0xff00);
    };
    int64_t x0=int64_t((1-factor)*v.mapWidth*32768);
    int dx=int(factor*65536+.5);
    for(int y=first;y<last;++y){
        int sy=std::min(int(((y-v.mapHeight/2)*factor+v.mapHeight/2)*256),(b.height-1)*256-1);
        auto src=b.pixels.data()+size_t(sy>>8)*b.width;
        auto row=dst.data()+size_t(v.top+y)*v.width+v.left;
        int64_t sx=x0;
        for(int x=0;x<v.mapWidth;++x,sx+=dx){
            int a=std::min(int(sx>>16),b.width-2);
            auto p=src+a;
            if(p[0]==p[1] && p[0]==p[b.width] && p[0]==p[b.width+1])row[x]=p[0];
            else{
                auto t=(sx>>8)&255;
                row[x]=blend(blend(p[0],p[1],t),blend(p[b.width],p[b.width+1],t),sy&255);
            }
        }
    }
    // A sparse screen of blue-white stipples follows modeled cloud cover.
    // Stop at the measured grid extent, even on an ultrawide display.
    if(v.clouds){
        float miles=float(2*v.radius/v.mapHeight);
        int w=v.mapWidth/2,h=v.mapHeight/2;
        int dx=std::min(w,int((AirField::span/2)/miles));
        int dy=std::min(h,int((AirField::rows/2)*AirField::spacing/miles));
        for(int y=std::max(-dy,first-h);y<std::min(dy,last-h);++y){
            auto row=dst.data()+size_t(v.top+h+y)*v.width+v.left+w;
            int sy=y-(y%3+3)%3;
            if(y!=sy && y!=first-h && y!=-dy)continue;
            for(int x=-dx+dx%4;x<dx;x+=4){
                float cover=v.clouds->sample(x*miles,-sy*miles);
                unsigned strength=unsigned(cover*.28f);
                if(!strength)continue;
                int n=std::min(4,dx-x);
                for(int j=0;j<std::min({sy+3-y,dy-y,last-h-y});++j){
                    auto p=row+j*v.width+x;
                    for(int k=0;k<n;++k)p[k]=blend(p[k],0x9bbacf,strength);
                }
                if(y==sy && cover>=30 && n==4){
                    auto& px=row[x+((y/3)&1)*2];
                    px=blend(px,0xc4ddff,strength*2);
                }
            }
        }
    }
    // RainViewer's latest local tile spans four times the reader radius.
    // Blend its premultiplied colors underneath traffic and place labels.
    if(v.radarRange>0 && !v.radar.empty()){
        constexpr unsigned strength=82;
        const float half=float(v.radarRange/v.radius)*v.mapHeight*.5f;
        int w=v.mapWidth/2,h=v.mapHeight/2;
        const int dx=std::min(w,int(half)),dy=std::min(h,int(half));
        for(int y=std::max(-dy,first-h);y<std::min(dy,last-h);++y){
            auto row=dst.data()+size_t(v.top+y+h)*v.width+v.left+w;
            const auto src=v.radar.data()+int((y/half+1)*128)*256;
            for(int x=-dx;x<dx;++x){
                auto px=src[int((x/half+1)*128)];
                if(px>>24){
                    const auto alpha=((px>>24)*strength)>>8;
                    row[x]=blend(row[x],0,alpha)+blend(0,px,strength);
                }
            }
        }
    }
}
// Split only the independent raster rows. Text, contacts and the final
// reflection are still drawn once, after every band has finished.
static void terrain(const FullMapView& view,vector<uint32_t>& pixels){
    constexpr int bands=4;
    if(view.mapWidth*view.mapHeight<1500000){
        terrainRows(view,pixels,0,view.mapHeight);
        return;
    }
    struct Job {
        const FullMapView& view;
        vector<uint32_t>& pixels;
        std::atomic<int> next{0};
        void run(){
            for(int i=next.fetch_add(1);i<bands;i=next.fetch_add(1)){
                int height=view.mapHeight;
                terrainRows(view,pixels,height*i/bands,height*(i+1)/bands);
            }
        }
    } job{view,pixels};
    auto work=CreateThreadpoolWork([](PTP_CALLBACK_INSTANCE,void* state,PTP_WORK){
        static_cast<Job*>(state)->run();
    },&job,nullptr);
    if(work)for(int i=1;i<bands;i++)SubmitThreadpoolWork(work);
    job.run();
    if(work){
        WaitForThreadpoolWorkCallbacks(work,FALSE);
        CloseThreadpoolWork(work);
    }
}

// Project one scale ahead on a worker. A job owns its input and bitmap,
// so the active camera never reads a partially rendered layer. Memory stays
// bounded to the current atlas and one spare, even on a world-scale zoom.
void FullMapView::prepareTerrain(){
    auto level=[](double r){return int(std::ceil(std::log(r)/std::log(1.6)));};
    auto scale=[](int step){return int(std::ceil(std::pow(1.6,step)));};
    int step=level(radius);
    auto air=featured==PollutionMap && !moving?pollution:nullptr;
    int range=air?int(std::ceil(radius)):scale(step);
    auto matches=[&](const MapLayer& b){
        return b.width==mapWidth && b.height==mapHeight && b.lat==config.place.lat &&
               b.lon==config.place.lon && b.range==range && b.airField==air;
    };
    if(!matches(base)){
        if(preparing.valid() && nextRange==range && nextAir==air){
            auto ready=preparing.get();
            if(matches(ready))base=std::move(ready);
        }
        if(!matches(base))base.prepare(config.place,range,320,false,0,air,mapWidth,mapHeight);
    }

    double target=to;
    bool toAir=incoming==PollutionMap;
    if(!moving){
        if(singleCategory() || featured==Count || upcoming[0]==Count)return;
        auto done=completed;done.set(featured);
        auto id=nextType(target,done,radius);
        if(id==Count)target=home;
        else target=std::max(target,radius);
        toAir=id==PollutionMap;
    }
    int end=level(target);
    int ahead=air?scale(step):step==end?0:scale(step+(end>step?1:-1));
    std::shared_ptr<const AirField> overlay;
    if(!ahead && toAir && pollution){ahead=int(std::ceil(target));overlay=pollution;}
    if(!ahead || (ahead==range && overlay==air))return;
    if(preparing.valid()){
        if((nextRange==ahead && nextAir==overlay) ||
           preparing.wait_for(std::chrono::milliseconds(0))!=std::future_status::ready)return;
        preparing.get(); // The live tour changed while we were preparing a scale.
    }
    nextRange=ahead;nextAir=overlay;
    try{
        preparing=std::async(std::launch::async,[p=config.place,w=mapWidth,h=mapHeight,ahead,overlay]{
            MapLayer next;
            try{next.prepare(p,ahead,320,false,0,overlay,w,h);}catch(...){next.range=0;}
            return next;
        });
    }catch(const std::system_error&){ /* The synchronous path still works. */ }
}

void FullMapView::paint(vector<uint32_t>& pixels,Tick now){
    advance(now);
    prepareTerrain();
    pixels.resize(size_t(width)*height);
    std::copy(header.begin(),header.end(),pixels.begin());
    std::fill(pixels.begin()+header.size(),pixels.end(),0);
    terrain(*this,pixels);
    {
        Bitmap image(width,height,width*4,PixelFormat32bppRGB,reinterpret_cast<BYTE*>(pixels.data()));
        Graphics g(&image);
        g.SetPageUnit(UnitPixel);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
        g.TranslateTransform(float(left),float(top));
        Plot(g,*this).draw(now);
    }
    // Keep a dim, compressed floor reflection below the map, with no
    // reserved row of panels. Use packed channels to avoid a second bitmap.
    int floor=widget?height:top+mapHeight+int(height*.022f);
    for(int y=floor;y<height;++y){
        int row=top+mapHeight-1-2*(y-floor);
        if(row<top)break;
        unsigned alpha=unsigned(88.*(height-y)/(height-floor));
        for(int x=0;x<width;++x){
            uint32_t p=pixels[size_t(row)*width+x];
            pixels[size_t(y)*width+x]=(((p&0xff00ff)*alpha>>8)&0xff00ff)|(((p&0xff00)*alpha>>8)&0xff00);
        }
    }
    if(widget){
        // UpdateLayeredWindow requires premultiplied BGRA. Keep the
        // desktop visible through the plot, with clear space around it.
        for(int y=top;y<top+mapHeight;++y){
            auto row=pixels.data()+size_t(y)*width;
            for(int x=0;x<width;++x){
                unsigned rgb=row[x]&0xffffff;
                bool plot=x>=left && x<left+mapWidth;
                unsigned opacity=plot?222:rgb?std::min(255u,152+std::max({rgb>>16,(rgb>>8)&255,rgb&255})):0;
                row[x]=(opacity<<24)|(((rgb&0xff00ff)*(opacity+1)>>8)&0xff00ff)|
                       (((rgb&0xff00)*(opacity+1)>>8)&0xff00);
            }
        }
        return;
    }
    if(config.brightness<100){
        unsigned gain=unsigned(std::clamp(config.brightness,20,100)*2.56);
        for(auto& p:pixels)p=(((p&0xff00ff)*gain>>8)&0xff00ff)|(((p&0xff00)*gain>>8)&0xff00);
    }
}
}
