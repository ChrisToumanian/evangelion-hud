#include "hud.hpp"
#include <charconv>
#include <string_view>
#include <math.h>
#include <stdio.h>

// Keep the upstream port's helper functions (including fmod) private to this
// translation unit. The catalog carries its own unrestricted numeric IDs.
namespace {
namespace sgp {
#include <sgp4/SGP4.c>
}
}
#undef pi
#undef twopi
#undef deg2rad

namespace hud {
namespace {
constexpr double radians=3.14159265358979323846/180.,kmPerMile=1.609344;
constexpr size_t maxBytes=8*1024*1024;
using Field=std::string_view;
struct Orbit {
    wstring name;
    unsigned id=0;
    bool knownPurpose=false;
    double epoch=0,rev=0,ecc=0,inc=0,node=0,arg=0,mean=0,drag=0;
};

template<typename T> bool number(Field field,T& n){
    if(field.empty())return false;
    auto end=field.data()+field.size();
    auto result=std::from_chars(field.data(),end,n);
    return result.ec==std::errc() && result.ptr==end && std::isfinite(double(n));
}
wstring decode(Field field){
    if(field.empty() || field.size()>128)return {};
    wchar_t out[129]{};
    int len=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,field.data(),int(field.size()),out,128);
    return wstring(out,len);
}
bool fields(Field line,std::array<Field,17>& parts){
    if(line.size()>1024)return false;
    if(!line.empty() && line.back()=='\r')line.remove_suffix(1);
    for(size_t i=0;i<parts.size();++i){
        if(line.empty())return false;
        if(line.front()=='"'){
            line.remove_prefix(1);
            size_t end=line.find('"');
            if(end==Field::npos)return false;
            parts[i]=line.substr(0,end);
            line.remove_prefix(end+1);
        }else{
            size_t end=line.find(',');
            parts[i]=line.substr(0,end);
            line.remove_prefix(parts[i].size());
        }
        if(i+1==parts.size())return line.empty();
        if(line.empty() || line.front()!=',')return false;
        line.remove_prefix(1);
    }
    return false;
}
const wchar_t* purposeOf(unsigned id,const wstring& name);
bool parse(const std::array<Field,17>& f,Orbit& o){
    if(!number(f[11],o.id) || !o.id || !number(f[3],o.rev) || o.rev<.1 || o.rev>18 ||
       !number(f[4],o.ecc) || o.ecc<0 || o.ecc>=1 || !number(f[5],o.inc) || o.inc<0 || o.inc>180 ||
       !number(f[6],o.node) || !number(f[7],o.arg) || !number(f[8],o.mean) ||
       !number(f[14],o.drag) || std::abs(o.drag)>10)return false;
    for(double angle:{o.node,o.arg,o.mean})if(angle<0 || angle>360)return false;
    auto stamp=decode(f[2]);
    if(stamp.empty())return false;
    if(stamp.back()!=L'Z')stamp+=L'Z';
    Tick seconds=parseLaunchTime(stamp);
    if(!seconds)return false;
    o.epoch=double(seconds);
    if(stamp[19]==L'.'){
        double weight=.1;
        for(size_t i=20;i+1<stamp.size();++i,weight*=.1)o.epoch+=weight*(stamp[i]-L'0');
    }
    o.name=decode(f[0]);
    o.knownPurpose=purposeOf(o.id,o.name)!=nullptr;
    return !o.name.empty();
}

double julian(double utc){return 2440587.5+(utc-11644473600.)/86400.;}
bool propagate(const Orbit& orbit,Tick utc,double position[3]){
    if(std::abs(double(utc)-orbit.epoch)>7*86400)return false;
    sgp::ElsetRec rec{};
    rec.whichconst=wgs72;
    rec.jdsatepoch=julian(orbit.epoch);
    rec.no_kozai=orbit.rev*(2*180*radians/1440.);
    rec.ecco=orbit.ecc;rec.bstar=orbit.drag;
    rec.inclo=orbit.inc*radians;rec.nodeo=orbit.node*radians;
    rec.argpo=orbit.arg*radians;rec.mo=orbit.mean*radians;
    if(!sgp::sgp4init('i',&rec) || rec.error)return false;
    double velocity[3]{};
    return sgp::sgp4(&rec,(double(utc)-orbit.epoch)/60.,position,velocity) && !rec.error;
}

struct Observer {
    double sl,cl,st,ct,rho,z;
    Observer(const Place& p,Tick utc){
        double theta=sgp::gstime(julian(double(utc)))+p.lon*radians;
        sl=std::sin(p.lat*radians);cl=std::cos(p.lat*radians);
        st=std::sin(theta);ct=std::cos(theta);
        // Rotate a WGS-84 sea-level observer into the TEME frame.
        constexpr double e2=.0066943799901413165;
        double n=6378.137/std::sqrt(1-e2*sl*sl);
        rho=n*cl;z=n*(1-e2)*sl;
    }
    bool project(const double r[3],Satellite& sat) const {
        double radial=ct*r[0]+st*r[1]-rho,dz=r[2]-z;
        double east=ct*r[1]-st*r[0],north=cl*dz-sl*radial,up=cl*radial+sl*dz;
        double horizontal=std::hypot(north,east);
        double range=std::hypot(horizontal,up);
        if(!std::isfinite(range) || range<=0)return false;
        sat.miles=range/kmPerMile;
        sat.elevation=std::atan2(up,horizontal)/radians;
        sat.bearing=std::atan2(east,north)/radians;
        if(sat.bearing<0)sat.bearing+=360;
        return true;
    }
};

std::string readFile(const wstring& path,size_t limit){
    FILE* f=_wfopen(path.c_str(),L"rb");
    if(!f)return {};
    std::string data;
    if(!fseek(f,0,SEEK_END)){
        long length=ftell(f);
        if(length>0 && size_t(length)<=limit && !fseek(f,0,SEEK_SET)){
            data.resize(size_t(length));
            if(fread(data.data(),1,data.size(),f)!=data.size())data.clear();
        }
    }
    fclose(f);
    return data;
}
bool writeFile(const wstring& path,const std::string& data){
    auto temp=path+format(L".%lu.tmp",GetCurrentProcessId());
    FILE* f=_wfopen(temp.c_str(),L"wb");
    if(!f)return false;
    auto written=fwrite(data.data(),1,data.size(),f);
    if(!fclose(f) && written==data.size() && MoveFileExW(temp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING))return true;
    DeleteFileW(temp.c_str());
    return false;
}
}

struct OrbitCatalog::Impl {
    vector<Orbit> catalog;
    vector<size_t> nearby;
    Place observer;
    Tick scanned=0,fetched=0,retry=0;
    bool loaded=false,hideStarlink=false,hideNorad=false;
    std::string (*fetch)()=nullptr;
};
OrbitCatalog::OrbitCatalog(std::string (*fetch)()):impl(new Impl){impl->fetch=fetch;}
OrbitCatalog::~OrbitCatalog()=default;

size_t OrbitCatalog::load(const std::string& csv){
    if(csv.empty() || csv.size()>maxBytes)return 0;
    Field input(csv);
    vector<Orbit> parsed;
    std::array<Field,17> row;
    bool header=true;
    while(!input.empty()){
        size_t end=input.find('\n');
        auto line=input.substr(0,end);
        input.remove_prefix(line.size()+(end!=Field::npos));
        if(header){
            if(!fields(line,row) || row[0]!="OBJECT_NAME" || row[2]!="EPOCH" ||
               row[3]!="MEAN_MOTION" || row[11]!="NORAD_CAT_ID" || row[14]!="BSTAR")return 0;
            header=false;
        }else if(fields(line,row)){
            Orbit o;
            if(parse(row,o))parsed.push_back(std::move(o));
        }
    }
    if(parsed.empty())return 0;
    impl->catalog=std::move(parsed);
    impl->scanned=0;
    return impl->catalog.size();
}

SatelliteSky OrbitCatalog::predict(const Place& place,Tick utc,bool hideStarlink,bool hideNorad){
    auto& a=*impl;
    SatelliteSky sky{place,{},0,false,hideStarlink,hideNorad};
    if(!place.valid() || a.catalog.empty())return sky;
    Observer viewer(place,utc);
    bool scan=!a.scanned || a.hideStarlink!=hideStarlink || a.hideNorad!=hideNorad || utc<a.scanned || utc-a.scanned>=60 ||
              a.observer.lat!=place.lat || a.observer.lon!=place.lon;
    auto consider=[&](size_t index){
        const auto& orbit=a.catalog[index];
        if((hideStarlink && orbit.name.rfind(L"STARLINK",0)==0) || (hideNorad && !orbit.knownPurpose)){
            if(std::abs(double(utc)-orbit.epoch)<=7*86400)sky.computed=utc;
            return;
        }
        double r[3]{};
        Satellite item;
        if(!propagate(orbit,utc,r) || !viewer.project(r,item))return;
        // Keep a generous margin around nearby objects, including those
        // just below the horizon. Recheck the entire catalog every minute.
        if(scan && item.miles<1800)a.nearby.push_back(index);
        sky.computed=utc;
        if(item.elevation<=0)return;
        auto& items=sky.objects;
        if(items.size()==10 && item.miles>=items.back().miles)return;
        if(std::any_of(items.begin(),items.end(),[&](auto& other){return other.id==orbit.id;}))return;
        item.name=orbit.name;item.id=orbit.id;
        auto found=std::lower_bound(items.begin(),items.end(),item.miles,
                    [](const Satellite& x,double distance){return x.miles<distance;});
        items.insert(found,std::move(item));
        if(items.size()>10)items.pop_back();
    };
    if(scan){
        a.nearby.clear();
        for(size_t i=0;i<a.catalog.size();++i)consider(i);
        a.observer=place;
        a.hideStarlink=hideStarlink;
        a.hideNorad=hideNorad;
        a.scanned=utc;
    }else for(auto i:a.nearby)consider(i);
    if(sky.objects.size()<10 || sky.objects.back().miles>1000){
        a.scanned=0;
        if(!scan)return predict(place,utc,hideStarlink,hideNorad);
    }
    return sky;
}

SatelliteSky OrbitCatalog::poll(const Place& place,const wstring& path,bool hideStarlink,bool hideNorad){
    auto& a=*impl;
    auto utc=utcSeconds();
    const auto retryPath=path+L".retry";
    if(!a.loaded && !path.empty()){
        a.loaded=true;
        WIN32_FILE_ATTRIBUTE_DATA attrs{};
        if(GetFileAttributesExW(path.c_str(),GetFileExInfoStandard,&attrs)){
            const auto& ft=attrs.ftLastWriteTime;
            Tick stamp=((Tick(ft.dwHighDateTime)<<32)|ft.dwLowDateTime)/10000000;
            if(stamp<=utc && utc-stamp<=expiry && load(readFile(path,maxBytes))){
                a.fetched=stamp;
                a.retry=stamp+interval;
            }
        }
        Tick retry=0;
        if(number(readFile(retryPath,32),retry) && retry<=utc+86400)a.retry=std::max(a.retry,retry);
    }
    if(utc>=a.retry){
        // Back off across restarts too. CelesTrak asks clients to avoid
        // repeated requests after an error or an interrupted download.
        a.retry=utc+86400;
        if(!path.empty())writeFile(retryPath,std::to_string(a.retry));
        auto csv=a.fetch();
        if(load(csv)){
            a.fetched=utc=utcSeconds();
            a.retry=utc+interval;
            if(!path.empty()){
                writeFile(path,csv);
                writeFile(retryPath,std::to_string(a.retry));
            }
        }
    }
    if(!a.fetched || utc>a.fetched+expiry)return {place,{},0,false,hideStarlink,hideNorad};
    auto sky=predict(place,utc,hideStarlink,hideNorad);
    sky.cached=utc>=a.fetched+interval;
    return sky;
}

namespace {
const wchar_t* purposeOf(unsigned id,const wstring& name){
    if(id==25544)return L"RESEARCH LAB";
    if(id==20580)return L"TELESCOPE";
    if(name.rfind(L"STARLINK-",0)==0 && name.find(L" [DTC]")!=wstring::npos)return L"DIRECT TO CELL";
    auto starts=[&](const wchar_t* family){return name.rfind(family,0)==0;};
    if(starts(L"STARLINK-") || starts(L"ONEWEB-") || starts(L"KUIPER-") ||
       starts(L"QIANFAN-") || starts(L"HULIANWANG DIGUI-"))return L"BROADBAND";
    if(starts(L"NAVSTAR ") || starts(L"GPS ") || starts(L"BEIDOU-") ||
       name.find(L"[GLONASS")!=wstring::npos)return L"NAVIGATION";
    if(starts(L"FLOCK ") || starts(L"LANDSAT ") || starts(L"ICEYE-") ||
       starts(L"SENTINEL-2") || name==L"EOS-08" || name==L"FORMOSAT-5")return L"EARTH IMAGING";
    if(starts(L"IRIDIUM "))return L"COMMUNICATIONS";
    if(starts(L"LEMUR-"))return L"CUBESAT";
    return nullptr;
}

}
const wchar_t* Satellite::purpose() const {return purposeOf(id,name);}

void SatelliteGrid::select(const Place& p,bool hideStarlink,bool hideNorad){
    if(sky.hideStarlink!=hideStarlink || sky.hideNorad!=hideNorad ||
       p.lat!=sky.center.lat || p.lon!=sky.center.lon || p.valid()!=sky.center.valid()){
        sky={p,{},0,false,hideStarlink,hideNorad};
        index=0;
        nextAt=rotateAt=0;
    }
}

void SatelliteGrid::accept(SatelliteSky result,Tick now){
    if(result.hideStarlink!=sky.hideStarlink || result.hideNorad!=sky.hideNorad ||
       result.center.lat!=sky.center.lat || result.center.lon!=sky.center.lon)return;
    unsigned selected=index<sky.objects.size()?sky.objects[index].id:0;
    sky=std::move(result);
    if(index>=sky.objects.size())index=0;
    for(size_t i=0;i<sky.objects.size();++i)if(sky.objects[i].id==selected)index=i;
    nextAt=sky.computed?sky.computed+5:utcSeconds()+60;
    if(!rotateAt || !selected)rotateAt=now+3000;
}

void SatelliteGrid::advance(Tick now){
    if(!sky.objects.empty() && now>=rotateAt){
        index=(index+1)%sky.objects.size();
        rotateAt=now+3000;
    }
}

const wchar_t* SatelliteGrid::status(Tick utc) const {
    if(!sky.computed && nextAt)return L"Orbits unavailable";
    if(!sky.computed || utc<sky.computed || utc-sky.computed>30)return L"Updating orbits…";
    if(sky.objects.empty())return sky.hideNorad||sky.hideStarlink?L"No matching satellites":L"No satellites above horizon";
    return nullptr;
}
} // namespace hud
