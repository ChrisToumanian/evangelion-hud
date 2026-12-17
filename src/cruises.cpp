#include "instruments.hpp"
#include <set>

namespace hud {
namespace {
// Open Waters publishes a passenger layer as Mapbox vector tiles. Read
// just its identifiers and provider tags. Tile coordinates are quantized,
// so use the separate GeoJSON reports for actual positions and telemetry.
constexpr unsigned fleet[]{
#include "cruise-mmsi.inc"
};
bool varint(string_view& data,uint64_t& value){
    value=0;
    for(int i=0;i<64 && !data.empty();i+=7){
        auto b=static_cast<unsigned char>(data.front());data.remove_prefix(1);
        if(i==63 && b>1)return false;
        value|=uint64_t(b&127)<<i;
        if(!(b&128))return true;
    }
    return false;
}
template<class F> bool fields(string_view data,F consume){
    while(!data.empty()){
        uint64_t tag=0,n=0;
        if(!varint(data,tag) || tag<8 || tag>UINT32_MAX)return false;
        if((tag&7)==0){
            if(!varint(data,n))return false;
            consume(unsigned(tag),n,string_view{});
        }else{
            switch(tag&7){
            case 1:n=8;break;
            case 2:if(!varint(data,n))return false;break;
            case 5:n=4;break;
            default:return false;
            }
            if(n>data.size())return false;
            consume(unsigned(tag),0,data.substr(0,size_t(n)));
            data.remove_prefix(size_t(n));
        }
    }
    return true;
}
struct Value {string_view text;uint64_t number=0;};
bool readLayer(string_view layer,std::set<unsigned>& ids){
    vector<string_view> keys,features;
    vector<Value> values;
    string_view name;
    bool ok=true;
    if(!fields(layer,[&](unsigned tag,uint64_t,string_view part){
        if(tag==10)name=part;
        if(tag==18 && features.size()<20000)features.push_back(part);
        if(tag==26 && keys.size()<256)keys.push_back(part);
        if(tag==34 && values.size()<150000){
            Value value;
            if(!fields(part,[&](unsigned field,uint64_t n,string_view text){
                if(field==10)value.text=text;
                if(field==32 || field==40)value.number=n;
                if(field==48 && !(n&1))value.number=n/2;
            }))ok=false;
            values.push_back(value);
        }
    }) || !ok || name!="vessels")return false;
    for(auto feature:features){
        string_view tags,source;
        uint64_t mmsi=0;
        if(!fields(feature,[&](unsigned tag,uint64_t,string_view data){if(tag==18)tags=data;}))return false;
        while(!tags.empty()){
            uint64_t key=0,value=0;
            if(!varint(tags,key) || !varint(tags,value) || key>=keys.size() || value>=values.size())return false;
            if(keys[key]=="mmsi")mmsi=values[value].number;
            if(keys[key]=="source")source=values[value].text;
        }
        if(mmsi<=999999999 && std::binary_search(std::begin(fleet),std::end(fleet),unsigned(mmsi))
           && source=="aishub")ids.insert(unsigned(mmsi));
    }
    return true;
}
bool cruiseIds(string_view tile,std::set<unsigned>& ids){
    bool loaded=false;
    return fields(tile,[&](unsigned tag,uint64_t,string_view layer){
        if(tag==26 && readLayer(layer,ids))loaded=true;
    }) && loaded;
}
} // namespace

Instrument cruiseShips(const Place& place,Tick utc,Load get){
    if(!place.valid())return {};
    constexpr auto host=L"ais.openwaters.io";
    auto failure=[](){Instrument v;v.offline=true;v.headline=L"Feed unavailable";return v;};
    // The four world quadrants avoid sending the observer's location. A ship
    // near a tile edge can appear more than once. Deduplicate before lookup.
    std::set<unsigned> ids;
    bool received=false;
    for(int x=0;x<2;++x)for(int y=0;y<2;++y){
        auto path=format(L"/v1/vessels/tiles/1/%d/%d?type=60-69&kind=vessel&max_age=15m",x,y);
        auto tile=get(host,path);
        if(tile.empty())continue;
        if(cruiseIds(tile,ids))received=true;
    }
    if(!received)return failure();
    MarineFeed report;
    auto next=ids.begin();
    // Anonymous lookups accept ten MMSIs. Leave room for the local Marine
    // traffic map in the same minute, even when the catalog grows.
    for(int batch=0;next!=ids.end() && batch<10;++batch){
        vector<unsigned> group;
        wstring path=L"/v1/vessels?mmsi=";
        while(next!=ids.end() && group.size()<10){
            if(!group.empty())path+=L",";
            path+=std::to_wstring(*next);
            group.push_back(*next++);
        }
        auto body=get(host,path+L"&type=60-69&kind=vessel&max_age=15m");
        auto part=parseCruiseReports(body,place,utc,group);
        if(!part.ok)break;
        report.ok=true;
        for(const auto& ship:part.mapShips)report.include(ship);
    }
    if(!ids.empty() && !report.ok)return failure();
    Instrument result;result.kind=Instrument::Map;
    for(const auto& ship:report.mapShips){
        Contact pt;
        pt.name=ship.call;pt.miles=ship.miles;pt.bearing=ship.bearing;
        pt.strength=ship.track>=0?ship.track:ship.heading;
        pt.trackId=ship.mmsi;pt.utc=ship.seen;pt.speedKt=ship.stationary?0:ship.speed;
        pt.fields.push_back({L"MMSI",format(L"%09u",ship.mmsi),L""});
        if(ship.speed>=0)pt.fields.push_back({L"SPEED",format(L"%.1f",ship.speed),L"KT"});
        if(pt.strength>=0)pt.fields.push_back({ship.track>=0?L"COURSE":L"HEADING",format(L"%03d",int(pt.strength+.5)%360),L"°"});
        if(ship.length)pt.fields.push_back({L"LENGTH",std::to_wstring(ship.length),L"m"});
        (result.points.size()<mapHighlightLimit?result.points:result.mapExtras).push_back(std::move(pt));
    }
    if(!result.points.empty()){
        double distance=result.points.back().miles;
        result.range=distance>500?std::ceil(distance/250)*250:std::max(50.,distance);
    }
    return result;
}
} // namespace hud
