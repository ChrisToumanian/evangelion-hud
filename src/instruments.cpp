#include "instruments.hpp"
#include <mmsystem.h>

namespace hud {
Channels defaultChannels(){
    Channels result;
    for(auto& ch:channels)result.set(ch.id);
    // Capture, external probes and connections to optional local services are opt-in.
    for(auto id:{Aprs,Latency,Spectrum,LocalAI,Ups,BatteryLife,TopApps})result.reset(id);
    return result;
}
bool inMode(Mode mode,Metric id){
    if(mode==AllMode || id==Clock || id==LocalDate || id==Uptime || id==EventLog)return true;
    const auto group=extra(id)?channel(id).group:GroupCount;
    switch(mode){
    case SystemMode:return group==HardwareGroup || id==Outages || (id<Count && id!=Weather &&
        id!=Weekly && id!=Aircraft && id!=Marine && id!=Satellites);
    case OrbitMode:return id==Satellites || group==SpaceGroup || id==HamPass || id==TotalSats ||
        id==Sidereal || id==Julian || id==Zulu;
    case RegionMode:return group==LocalGroup || group==RadioGroup || group==TimeGroup ||
        group==GlobalGroup || id==Ocean || id==Tides || id==Weather || id==Weekly || id==Aircraft || id==Marine;
    case EnvironmentMode:return group==EarthGroup || id==TotalQuakes || id==Water ||
        id==Snow || id==Pressure || id==Stations || id==SpaceWx || id==Weather || id==Weekly;
    case MarineMode:return id==Marine || id==Ocean || id==Tides || id==Weather || id==Pressure || id==Alerts;
    case TrafficMode:return id==Marine || id==Aircraft || id==Rail || id==Road || id==TotalPlanes;
    case RadioMode:return group==RadioGroup || id==SpaceWx || id==Locator;
    case AviationMode:return id==Aircraft || id==Airfields || id==Metar || id==Stations ||
        id==Radar || id==Pressure || id==TotalPlanes || id==Zulu;
    case WeatherMode:return id==Weather || id==Weekly || id==Radar || id==Alerts || id==Lightning ||
        id==AirQuality || id==Snow || id==Pressure || id==Stations || id==Metar || id==RadioWx;
    case AstronomyMode:return id==Moon || id==Sun || id==Planets || id==Meteors || id==Asteroids ||
        id==Daylight || id==Sidereal || id==Julian;
    case NetworkMode:return id==Adapter || id==Rx || id==Tx || id==Connectivity || id==Latency ||
        id==Outages || id==Cables;
    case PowerMode:return id==CpuWatts || id==GpuWatts || id==Battery || id==BatteryLife ||
        id==Ups || id==PowerGrid || id==Renewables;
    case GlobalMode:return group==GlobalGroup || id==WorldTime;
    case TimeMode:return group==TimeGroup;
    default:return false;
    }
}
void Config::setAllReadings(bool on){
    mask=on?(1u<<Count)-1:0;
    enabled.reset();
    if(on)for(const auto& ch:channels)enabled.set(ch.id);
    launches=nowPlaying=graph=meter=publicIp=on;
}
Config Config::active() const{
    Config result=*this;
    if(mode!=AllMode){
        for(int i=0;i<Count;i++)if(!inMode(mode,Metric(i)))result.mask&=~bit(Metric(i));
        for(auto& ch:channels)if(!inMode(mode,ch.id))result.enabled.reset(ch.id);
        if(mode!=OrbitMode)result.launches=false;
        if(mode!=SystemMode)result.nowPlaying=false;
    }
    return result;
}
wstring fromBytes(string_view s){
    s=s.substr(0,320);
    wchar_t buffer[321]{};
    int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),int(s.size()),buffer,320);
    wstring v(buffer,n);
    for(auto& ch:v)if(ch<32)ch=' ';
    return v;
}
wstring utcLabel(Tick t,bool date){
    t*=10000000;
    FILETIME ft{DWORD(t),DWORD(t>>32)};
    SYSTEMTIME d{};
    if(!FileTimeToSystemTime(&ft,&d))return {};
    return date?format(L"%02d/%02d %02d:%02dZ",d.wMonth,d.wDay,d.wHour,d.wMinute):
                format(L"%02d:%02dZ",d.wHour,d.wMinute);
}
wstring remaining(Tick t,Tick utc){
    auto n=t>utc?t-utc:0;
    return n>=86400?format(L"%llud %02lluh",n/86400,n/3600%24):
                      format(L"%02llu:%02llu:%02llu",n/3600,n/60%60,n%60);
}
double bearingTo(const Place& p,double lat,double lon){
    double a=p.lat*deg,b=lat*deg,d=(lon-p.lon)*deg;
    return std::fmod(360+std::atan2(std::sin(d)*std::cos(b),std::cos(a)*std::sin(b)-
           std::sin(a)*std::cos(b)*std::cos(d))/deg,360.);
}
void Instrument::add(wstring key,wstring value,wstring u){
    if(!value.empty() && fields.size()<4)fields.push_back({std::move(key),std::move(value),std::move(u)});
}
void Instrument::nearby(const Place& p,Contact v,size_t limit,double radius){
    if(!(std::abs(v.lat)<=90 && std::abs(v.lon)<=180) || v.name.empty())return;
    v.miles=distanceMiles(p.lat,p.lon,v.lat,v.lon);
    if(!std::isfinite(v.miles) || v.miles>radius || (points.size()==limit && v.miles>=points.back().miles))return;
    v.bearing=bearingTo(p,v.lat,v.lon);
    auto pos=std::upper_bound(points.begin(),points.end(),v.miles,[](double d,const Contact& item){return d<item.miles;});
    points.insert(pos,std::move(v));
    if(points.size()>limit)points.pop_back();
    kind=Map;
}
size_t Instrument::pick(Tick utc) const{
    if(points.empty())return 0;
    if(deadline && utc<=deadline+30)return 0;
    return size_t((utc>=stamp?utc-stamp:0)/4)%points.size();
}
void sound(int kind){
    // One tiny PCM buffer per tone. Never touch system volume or the microphone.
    struct Wave {char riff[4];uint32_t length;char fmt[8];uint32_t size;uint16_t type,channels;
        uint32_t rate,bytes;uint16_t align,bits;char data[4];uint32_t count;int16_t pcm[1764];};
    static const auto tones=[]{
        std::array<Wave,3> out{};
        for(int i=0;i<3;i++){
            auto& w=out[i];memcpy(w.riff,"RIFF",4);w.length=sizeof(w)-8;memcpy(w.fmt,"WAVEfmt ",8);
            w.size=16;w.type=w.channels=1;w.rate=22050;w.bytes=44100;w.align=2;w.bits=16;
            memcpy(w.data,"data",4);w.count=sizeof(w.pcm);
            for(int n=0;n<1764;n++){
                double t=n/22050.,f=i==0?660:i==1?1100:440;
                w.pcm[n]=short((i==2?370:1050)*std::sin(t*360*deg*f)*std::sin(180*deg*n/1764));
            }
        }
        return out;
    }();
    PlaySoundW(reinterpret_cast<LPCWSTR>(&tones[kind]),nullptr,SND_MEMORY|SND_ASYNC|SND_NODEFAULT|SND_NOSTOP);
}
void Instruments::note(wstring title,wstring text,Tick utc){
    Contact v;v.name=std::move(title);v.subtitle=std::move(text);v.utc=utc;
    events.insert(events.begin(),std::move(v));
    if(events.size()>36)events.pop_back();
}
void Instruments::show(Model& m,Metric id,Tick tick){
    requested=id;requestedUntil=tick+30000;
    m.layout.focus=id;m.layout.focusAt=requestedUntil;
}
static bool hardware(Metric feed){return feed==Vram||feed==Spectrum||feed==TopApps||feed==Health||feed==Ups||feed==LocalAI||feed==Latency;}
static bool ready(std::future<Series>& f){
    return f.valid() && f.wait_for(std::chrono::seconds(0))==std::future_status::ready;
}
static Series predictFromDisk(const Place& place,const wstring& path,Tick utc){
    if(path.empty())return {};
    auto file=_wfopen(path.c_str(),L"rb");
    if(!file)return {};
    fseek(file,0,SEEK_END);auto length=ftell(file);rewind(file);
    string bytes;
    if(length>0 && length<=8*1024*1024){
        bytes.resize(length);
        if(fread(bytes.data(),1,length,file)!=size_t(length))bytes.clear();
    }
    fclose(file);
    OrbitCatalog catalog;
    PassData data;
    if(catalog.load(bytes))catalog.passes(place,utc,data);
    return std::move(data.series);
}
void Instruments::update(Model& m,const Config& c,Settings& s,Tick tick,const wstring& path){
    const auto utc=utcSeconds();
    auto& views=m.instruments;
    bool changed=false;
    if(!now)note(L"HUD",L"ONLINE",utc);
    now=utc;
    const unsigned filter=c.radioModes+32*c.radioBands+unsigned(c.fahrenheit)*512;
    if(c.place.lat!=place.lat || c.place.lon!=place.lon || !place.valid()){
        ++revision;place=c.place;filters=filter;
        views.clear();due.fill(0);expires.fill(0);notices.fill({});clockAt=0;
        note(L"LOCATION",place.name,utc);
    }else if(filters!=filter){
        ++revision;
        for(auto id:{Repeater,Ocean,Snow,Metar,Stations}){
            if(id!=Repeater && (filters^filter)<512)continue;
            views.erase(id);due[channel(id).feed]=0;
        }
        filters=filter;
    }
    if(tick>=requestedUntil || !c.on(requested))requested=Count;
    for(auto& spec:channels)if(c.on(spec.id) && notices[spec.id].empty() && !views.count(spec.id))
        due[spec.feed]=0;
    auto publish=[&](Series result,Metric feed){
        for(auto& spec:channels)if(spec.feed==feed && c.on(spec.id)){
            Metric id=spec.id;
            auto found=result.find(id);
            if(found==result.end() || found->second.empty()){
                notices[id]=c.tr(id==Iss?L"No visible pass":id==TrainsSky?L"No group pass":L"No reports");
                if(!views.count(id) || views[id].offline || id==Alerts || id==Lightning)views.erase(id);
                continue;
            }
            auto& v=found->second;
            if(!v.stamp)v.stamp=utc;
            if(!v.event.empty() && v.event!=seen[id]){
                seen[id]=v.event;note(spec.name,v.event,utc);
                if(c.priority && v.alertUntil>=utc && tick>=priorityAt && !m.layout.held && !extra(requested)){
                    m.layout.focus=id;m.layout.focusAt=tick+22000;priorityAt=tick+60000;
                    if(c.tones)sound(1);
                }
            }else if(v.event.empty())seen[id].clear();
            expires[id]=utc+std::max<unsigned>(8,spec.seconds*2);
            notices[id]=utcLabel(v.stamp==1?utc:v.stamp)+L"  "+spec.source;
            views[id]=std::move(v);
        }
    };
    for(auto& task:tasks)if(ready(task.work)){
        Series result;
        try{result=task.work.get();}catch(...){}
        if(task.revision==revision){
            publish(std::move(result),task.feed);
        }else due[task.feed]=0;
    }
    if(ready(pcTask)){
        Series results;
        try{results=pcTask.get();}catch(...){}
        for(auto& spec:channels)if(hardware(spec.feed) && c.on(spec.id)){
            auto it=results.find(spec.id);
            if(it==results.end())continue;
            if(it->second.empty()){
                notices[spec.id]=c.tr(L"No sensor");
                views.erase(spec.id);
                continue;
            }
            Series hit;hit.emplace(spec.id,std::move(it->second));
            // Update each sensor independently, including those sharing a sampler.
            auto& v=hit.at(spec.id);
            v.stamp=utc;
            if(v.event.empty() && spec.id==LocalAI)seen[spec.id].clear();
            if(!v.event.empty() && seen[spec.id]!=v.event){
                note(spec.name,v.event,utc);seen[spec.id]=v.event;
                if(c.priority && v.alertUntil>utc && !m.layout.held && !extra(requested)){
                    m.layout.focus=spec.id;m.layout.focusAt=tick+15000;
                }
            }
            expires[spec.id]=utc+std::max(12u,spec.seconds*2);
            notices[spec.id]=utcLabel(utc)+L"  "+spec.source;
            views[spec.id]=std::move(v);
        }
    }
    if(utc!=clockAt){
        clockAt=utc;
        Series time;
        clocks(time,c.place,utc);
        publish(std::move(time),Zulu);
        bool any=false;
        for(auto& spec:channels)if(hardware(spec.feed) && c.on(spec.id))any=true;
        if(any && !pcTask.valid()){
            const bool fft=m.layout.shows(Spectrum)||requested==Spectrum||
                (m.layout.panels.empty()?m.auxiliary==Spectrum && !m.strip.visible()&&!m.showSong&&!m.showCooling&&!m.showNetwork:
                 std::any_of(m.layout.strips.begin(),m.layout.strips.end(),[](auto& p){return p.auxiliary==Spectrum;}));
            auto selected=fft?Spectrum:m.layout.focus;
            pcTask=std::async(std::launch::async,[this,c,utc,selected]{return reader.read(c,utc,selected);});
        }
    }
    if(c.on(EventLog)){
        auto& log=views[EventLog];
        log.kind=Instrument::Table;log.points=events;log.caption=L"UTC";log.legend=L"SESSION";
        log.stamp=events.front().utc;
    }
    for(auto it=views.begin();it!=views.end();){
        auto id=it->first;auto& v=it->second;
        // Modes only change visibility. Retain fresh samples across mode changes
        // to avoid polling a provider again when switching back.
        if((v.offline && id!=requested) || (expires[id] && utc>=expires[id] && !v.offline)){
            it=views.erase(it);continue;
        }
        if(v.alertUntil && utc>v.alertUntil)v.warning=false;
        if(id==Alerts || id==Lightning){
            v.points.erase(std::remove_if(v.points.begin(),v.points.end(),[&](auto& pt){
                return (id==Alerts?pt.utc:pt.utc+1800)<=utc;
            }),v.points.end());
            if(v.points.empty()&&!v.offline){it=views.erase(it);continue;}
        }
        if(v.deadline && utc>=v.deadline && (id==Iss||id==TrainsSky||id==HamPass||id==Asteroids||id==Meteors||id==Tides||id==Reentry)){
            while(!v.points.empty() && v.points.front().utc<=utc)v.points.erase(v.points.begin());
            v.deadline=v.points.empty()?0:v.points.front().utc;
            if(!v.deadline){if(id==Iss||id==TrainsSky||id==HamPass)due[Iss]=0;it=views.erase(it);continue;}
        }
        ++it;
    }
    if(auto it=views.find(Iss);c.on(Iss) && it!=views.end()){
        auto t=it->second.deadline;
        if(t>utc && t-utc<=300 && seen[Iss]!=utcLabel(t,true)){
            seen[Iss]=utcLabel(t,true);note(L"ISS",seen[Iss],utc);
            if(c.priority && !m.layout.held && !extra(requested) && tick>=priorityAt){
                m.layout.focus=Iss;m.layout.focusAt=tick+20000;priorityAt=tick+60000;
                if(c.tones)sound(1);
            }
        }
    }
    // Two bounded workers. Always serve a manual selection before a background refresh.
    for(auto& task:tasks)if(!task.work.valid()){
        Metric target=Count;int best=-1;
        for(auto& spec:channels){
            Metric feed=spec.feed;
            if(!c.on(spec.id) || hardware(feed)||feed==Zulu||feed==EventLog||utc<due[feed])continue;
            if(feed==Iss && !m.satellites.sky.computed)continue;
            if((tasks[0].work.valid() && tasks[0].feed==feed)||(tasks[1].work.valid() && tasks[1].feed==feed))continue;
            int rank=spec.id==requested?10:m.layout.shows(spec.id)?8:feed==Moon?7:feed==Quakes||feed==SpaceWx||feed==Alerts?6:!due[feed]?4:1;
            if(rank>best){best=rank;target=feed;}
        }
        if(!extra(target))break;
        if(target==Voyager||target==Asteroids){
            // JPL permits one query at a time per client.
            bool busy=false;
            for(auto& other:tasks)if(other.work.valid() && (other.feed==Voyager||other.feed==Asteroids))busy=true;
            if(busy)break;
        }
        auto interval=channel(target).seconds;
        due[target]=utc+interval;
        for(auto& ch:channels)if(ch.feed==target && c.on(ch.id))notices[ch.id]=c.tr(L"Updating…");
        task.feed=target;task.revision=revision;
        task.work=std::async(std::launch::async,[target,c,utc,path]{
            if(target==Iss)return predictFromDisk(c.place,path,utc);
            if(target==Moon){Series out;ephemeris(out,c.place,utc);return out;}
            if(target==Repeater||target==Airfields||target==RadioWx||target==Peaks)return stationViews(target,c,utc);
            return getViews(target,c,utc);
        });
    }
    if(extra(requested) && (!views.count(requested)||views.at(requested).offline)){
        auto& card=views[requested];
        card.offline=true;card.headline=notices[requested].empty()?c.tr(L"Updating…"):notices[requested];
        card.caption=channel(requested).source;card.legend=L"—";
    }
    if(s.window && s.readingList){
        for(auto& spec:channels)if(s.reports[spec.id]!=notices[spec.id]){
            s.reports[spec.id]=notices[spec.id];changed=true;
        }
        if(changed)s.sync();
    }
}
void Instruments::transitions(Model& m,const Config& c,Tick tick){
    auto utc=m.viewUtc;
    bool hot=false;
    for(auto& t:m.sample.cooling.temps)hot|=t.highTemp();
    if(hot && !heat){note(L"THERMAL",L"HIGH",utc);if(c.tones)sound(1);}
    heat=hot;
    if(m.strip.urgent && launch!=m.strip.key){launch=m.strip.key;note(L"LAUNCH",m.strip.provider,utc);if(c.tones)sound(1);}
    bool playing=m.sample.song.available();
    if(playing && !music){note(L"AUDIO",L"PLAYING",utc);soundAt=tick+9000;}
    music=playing;
    if(c.priority && !m.layout.held){
        if(!m.strip.urgent && m.layout.panels.empty() && (hot || (playing && tick<soundAt))){
            m.strip={};m.showNetwork=false;m.showCooling=hot;m.showSong=!hot;
        }
        if(c.on(Aircraft) && !m.air.status(tick) && !m.air.feed.planes.empty()){
            auto& first=m.air.feed.planes.front();
            if(first.miles<=1.0 && first.call!=flight){
                flight=first.call;note(L"OVERHEAD",first.call,utc);
                if(tick>=priorityAt && !extra(requested)){
                    priorityAt=tick+90000;m.showAircraft(tick);m.air.index=0;m.arrange(c,tick);
                }
            }
        }
    }
    if(last!=m.layout.focus && last!=Count && c.tones)sound(2);
    last=m.layout.focus;
}
} // namespace hud
