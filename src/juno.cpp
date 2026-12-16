#include "instruments.hpp"
#include <astronomy/astronomy.h>
#include <sstream>

namespace hud {
namespace {
using P=JovianView::Position;
using State=JovianView::State;
constexpr double epoch=11644473600.+946728000.; // J2000, Windows seconds
P plus(P a,P b){return {a.x+b.x,a.y+b.y,a.z+b.z};}
P scale(P a,double s){return {a.x*s,a.y*s,a.z*s};}
double dot(P a,P b){return a.x*b.x+a.y*b.y+a.z*b.z;}
double length(P a){return sqrt(dot(a,a));}
P unit(P a){return scale(a,1/length(a));}
P cross(P a,P b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
template<typename T>P xyz(const T& v){return {v.x,v.y,v.z};}
wstring hour(Tick t){
    auto d=Astronomy_UtcFromTime(Astronomy_TimeFromDays((double(t)-epoch)/86400));
    return format(L"%%27%04d-%02d-%02d%%20%02d:00%%27",d.year,d.month,d.day,d.hour);
}
vector<State> readVectors(const string& body){
    auto start=body.find("$$SOE"),end=body.find("$$EOE");
    if(start==string::npos || end==string::npos || end<=start || body.size()>512*1024)return {};
    auto head=body.substr(0,start);
    for(auto key:{"Target body name: Juno (spacecraft) (-61)","Center body name: Jupiter (599)",
                  "GEOMETRIC cartesian states","KM-S","ICRF","JDUT"})
        if(head.find(key)==string::npos)return {};
    std::istringstream input(body.substr(start+5,end-start-5));
    string line;
    vector<State> orbit;
    while(std::getline(input,line)){
        if(line.find_first_not_of(" \t\r")==string::npos)continue;
        double jd;
        State s{};
        auto& p=s.km;auto& v=s.velocity;
        if(sscanf(line.c_str(),"%lf,%*[^,],%lf,%lf,%lf,%lf,%lf,%lf",&jd,&p.x,&p.y,&p.z,&v.x,&v.y,&v.z)!=7 ||
           !(jd>2457400 && jd<2500000 && length(p)>60000 && length(p)<1e8 && length(v)<100))return {};
        s.utc=unixBase+Tick(std::round((jd-2440587.5)*86400));
        if(!orbit.empty() && s.utc!=orbit.back().utc+600)return {};
        orbit.push_back(s);
    }
    return orbit;
}
// Use JPL's velocities for cubic interpolation during fast perijove passes.
// Never extrapolate beyond the returned ephemeris.
bool interpolate(const vector<State>& orbit, double when,P& p){
    if(orbit.size()<2 || when<orbit.front().utc || when>orbit.back().utc)return false;
    auto i=std::min(orbit.size()-2,size_t((when-orbit.front().utc)/600));
    const auto& a=orbit[i];const auto& b=orbit[i+1];
    double t=(when-a.utc)/600,u=1-t;
    p=plus(plus(scale(a.km,(1+2*t)*u*u),scale(b.km,(1+2*u)*t*t)),
           plus(scale(a.velocity,600*t*u*u),scale(b.velocity,-600*t*t*u)));
    return true;
}
void readSchedule(JovianView& map,const string& body,Tick utc){
    std::istringstream in(body);
    string line;
    const string months="JANFEBMARAPRMAYJUNJULAUGSEPOCTNOVDEC";
    while(std::getline(in,line)){
        // NAIF's columns are orbit number, apoapsis UTC, spacecraft clock, perijove UTC.
        int n,y,day;
        string month,time,skip;
        std::istringstream fields(line);
        if(!(fields>>n>>skip>>skip>>skip>>skip>>skip>>y>>month>>day>>time))continue;
        auto m=months.find(month);
        if(n<=0 || n>9999 || y<2016 || y>2100 || day<1 || day>31 ||
           month.size()!=3 || m==string::npos || m%3 || time.size()!=8)continue;
        auto t=parseLaunchTime(format(L"%04d-%02d-%02dT",y,int(m/3)+1,day)+fromBytes(time)+L"Z");
        if(t && t+3600>utc && t<utc+365*86400)map.perijoves.emplace_back(n,t);
    }
    std::sort(map.perijoves.begin(),map.perijoves.end());
}
}
Instrument junoView(Load get,const Place& place,Tick utc){
    Instrument v;v.jovian=std::make_shared<JovianView>();
    auto start=utc-utc%3600-6*3600;
    wstring path=L"/api/horizons.api?format=text&COMMAND=%27-61%27&CENTER=%27500%40599%27&OBJ_DATA=NO"
        L"&MAKE_EPHEM=YES&EPHEM_TYPE=VECTORS&VEC_TABLE=2&REF_PLANE=FRAME&VEC_CORR=NONE"
        L"&OUT_UNITS=KM-S&TIME_TYPE=UT&CSV_FORMAT=YES&START_TIME="+hour(start)+
        L"&STOP_TIME="+hour(start+54*3600)+L"&STEP_SIZE=%2710%20m%27";
    auto& map=*v.jovian;
    map.orbit=readVectors(get(L"ssd.jpl.nasa.gov",path));
    readSchedule(map,get(L"naif.jpl.nasa.gov",L"/pub/naif/JUNO/kernels/spk/juno_pred_orbit.orb"),utc);
    projectJuno(v,place,utc);
    if(!map.tracked)map.orbit.clear();
    return v;
}
void projectJuno(Instrument& v,const Place& place,Tick utc){
    if(!v.jovian)v.jovian=std::make_shared<JovianView>();
    auto& m=*v.jovian;
    m.lat=place.lat;m.lon=place.lon;
    m.tracked=m.outside=false;m.craft={};m.nextObservation=0;
    v.fields.clear();v.kind=Instrument::Jovian;v.stamp=utc;v.offline=false;
    v.headline.clear();v.caption.clear();v.legend.clear();
    auto t=Astronomy_TimeFromDays((double(utc)-epoch)/86400.);
    auto site=Astronomy_MakeObserver(place.lat,place.lon,0);
    auto observer=Astronomy_ObserverVector(&t,site,EQUATOR_J2000);
    auto jupiter=Astronomy_GeoVector(BODY_JUPITER,t,NO_ABERRATION);
    auto hor=Astronomy_Rotation_EQJ_HOR(&t,site);
    if(observer.status || jupiter.status || hor.status)return;
    P earth=scale(plus(xyz(jupiter),scale(xyz(observer),-1)),KM_PER_AU);
    double distance=length(earth),delay=distance/299792.458;
    auto emission=Astronomy_AddDays(t,-delay/86400);
    auto moons=Astronomy_JupiterMoons(emission);
    auto axis=Astronomy_RotationAxis(BODY_JUPITER,&emission);
    if(axis.status || moons.io.status || moons.europa.status || moons.ganymede.status || moons.callisto.status)return;

    // Tangent plane at Jupiter. Right increases azimuth and up increases
    // elevation, like the USC dashboard, without a discontinuity at 360°.
    P sight=unit(earth),zenith{hor.rot[0][2],hor.rot[1][2],hor.rot[2][2]};
    P right=cross(sight,zenith);
    if(length(right)<1e-8)right=cross(sight,xyz(axis.north));
    right=unit(right);
    P up=cross(right,sight);
    m.northAngle=float(atan2(dot(xyz(axis.north),right),dot(xyz(axis.north),up))/deg);
    auto project=[&](P offset){
        double depth=dot(offset,sight);
        double scale=distance/(distance+depth)/JUPITER_EQUATORIAL_RADIUS_KM;
        double x=dot(offset,right)*scale,y=-dot(offset,up)*scale;
        return JovianView::Marker{float(x),float(y),depth>0 && x*x+y*y<1};
    };
    // Zoom only to the four moons. A remote spacecraft cannot shrink their view.
    m.radius=9;
    int i=0;
    for(auto moon:{moons.io,moons.europa,moons.ganymede,moons.callisto}){
        auto& p=m.moons[i++];p=project(scale(xyz(moon),KM_PER_AU));
        m.radius=std::min(m.radius,std::min(74/std::max(.01f,std::abs(p.x)),39/std::max(.01f,std::abs(p.y))));
    }
    for(auto& p:m.moons){p.x*=m.radius;p.y*=m.radius;}
    P offset{};
    if(interpolate(m.orbit,utc-delay,offset) && interpolate(m.orbit,utc-length(plus(earth,offset))/299792.458,offset)){
        m.tracked=true;
        auto& p=m.craft;p=project(offset);
        p.x*=m.radius;p.y*=m.radius;
        float edge=std::max(std::abs(p.x)/78,std::abs(p.y)/42);
        if(edge>1){p.x/=edge;p.y/=edge;m.outside=true;}
        v.add(L"JUNO RANGE",format(L"%.2f",length(offset)/JUPITER_EQUATORIAL_RADIUS_KM),L"Rj");
        v.add(L"JUPITER ΔZ",format(L"%+.2f",dot(offset,sight)/JUPITER_EQUATORIAL_RADIUS_KM),L"Rj");
    }else{
        v.add(L"Jupiter",format(L"%.1f",distance/1e6),L"Mkm");
        v.add(L"JUNO",L"No reports");
    }
    auto target=plus(earth,offset);
    auto dir=jupiter;dir.x=target.x;dir.y=target.y;dir.z=target.z;
    auto sky=Astronomy_HorizonFromVector(Astronomy_RotateVector(hor,dir),REFRACTION_NORMAL);
    if(sky.status==ASTRO_SUCCESS)v.add(L"AZ / EL",format(L"%03d° %+.0f°",int(round(sky.lon))%360,sky.lat));
    v.add(L"LIGHT TIME",format(L"%.2f",length(target)/299792.458/60),L"min");
    for(auto [number,peri]:m.perijoves){
        auto event=Astronomy_TimeFromDays((double(peri)-epoch)/86400.);
        auto range=Astronomy_GeoVector(BODY_JUPITER,event,NO_ABERRATION);
        if(range.status)continue;
        auto observed=peri+Tick(std::round(Astronomy_VectorLength(range)/C_AUDAY*86400));
        if(observed<=utc)continue;
        v.caption=format(L"PJ %02d",number);m.nextObservation=observed;
        break;
    }
}
} // namespace hud
