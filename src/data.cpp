#include "hud.hpp"
#include <shlobj.h>
#include <winhttp.h>
#include <picojson.h>

namespace hud {
using std::string;
using Json=picojson::value;
static string utf8(const wstring& s){
    int n=WideCharToMultiByte(CP_UTF8,0,s.data(),int(s.size()),nullptr,0,nullptr,nullptr);
    string buf(n,'\0');
    if(n)WideCharToMultiByte(CP_UTF8,0,s.data(),int(s.size()),buf.data(),n,nullptr,nullptr);
    return buf;
}
static wstring wide(const string& s){
    int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),int(s.size()),nullptr,0);
    wstring buf(n,0);
    if(n)MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),int(s.size()),buf.data(),n);
    return buf;
}
static double num(const Json& obj,const char* key,double fallback){
    const auto& v=obj.get(key);
    return v.is<double>() && std::isfinite(v.get<double>()) ? v.get<double>():fallback;
}
static wstring str(const Json& obj,const char* key){
    const auto& v=obj.get(key);
    return v.is<string>()?wide(v.get<string>()).substr(0,120):wstring();
}
static Place location(const Json& obj){
    return {str(obj,"name"), num(obj,"latitude",999),num(obj,"longitude",999)};
}
wstring settingsPath(bool fallback){
    if(fallback) {
        wchar_t folder[MAX_PATH]{};
        if(FAILED(SHGetFolderPathW(nullptr,CSIDL_LOCAL_APPDATA,nullptr,0,folder)))return {};
        return wstring(folder)+L"\\EvangelionHUD.json";
    }
    wchar_t exe[32768]{};
    GetModuleFileNameW(nullptr,exe,32768);
    const wstring path(exe);
    return path.substr(0,path.find_last_of(L"\\/")+1)+L"EvangelionHUD.json";
}
bool loadConfig(const wstring& path, Config& c){
    FILE* f=_wfopen(path.c_str(),L"rb");
    if(!f)return false;
    string bytes(32768,'\0');
    size_t n=fread(bytes.data(),1,bytes.size(),f);
    fclose(f);
    if(!n||n==bytes.size())return false;
    bytes.resize(n);
    Json obj;
    if(!picojson::parse(obj,bytes).empty()||!obj.is<picojson::object>())return false;
    auto integer=[&](const char* key,int def,int lo,int hi){
        auto val=num(obj,key,def);
        return val>=lo&&val<=hi?int(val):def;
    };
    auto flag=[&](const char* key,bool& v){if(obj.get(key).is<bool>())v=obj.get(key).get<bool>();};
    c.mask=integer("readings",c.mask,1,(1<<Count)-1);
    c.color=integer("primaryBGR",c.color,0,0xffffff);
    c.brightness=integer("brightness",100,20,100);
    c.corner=integer("corner",0,0,3);
    c.scale=integer("scale",defaultScale,75,200);
    if(std::find(std::begin(scales),std::end(scales),c.scale)==std::end(scales))c.scale=defaultScale;
    c.margin=integer("margin",20,0,120);
    auto interval=num(obj,"switchSeconds",defaultSwitchSeconds);
    auto match=std::find(std::begin(switchIntervals),std::end(switchIntervals),interval);
    c.switchSeconds=match==std::end(switchIntervals)?defaultSwitchSeconds:*match;
    c.monitor=str(obj,"monitor");
    flag("shuffle",c.shuffle);flag("animate",c.animate);flag("clickThrough",c.passthrough);
    flag("behindIcons",c.behindIcons);
    flag("graph",c.graph);flag("meter",c.meter);flag("fahrenheit",c.fahrenheit);
    auto p=location(obj);
    if(p.valid())c.place=p;
    return true;
}
bool saveConfig(const wstring& path,const Config& c){
    if(path.empty())return false;
    picojson::object obj;
    obj["readings"]=Json(double(c.mask));obj["primaryBGR"]=Json(double(c.color));
    obj["brightness"]=Json(double(c.brightness));obj["corner"]=Json(double(c.corner));
    obj["scale"]=Json(double(c.scale));obj["margin"]=Json(double(c.margin));
    obj["switchSeconds"]=Json(double(c.switchSeconds));
    obj["monitor"]=Json(utf8(c.monitor));obj["shuffle"]=Json(c.shuffle);
    obj["animate"]=Json(c.animate);obj["clickThrough"]=Json(c.passthrough);
    obj["behindIcons"]=Json(c.behindIcons);
    obj["graph"]=Json(c.graph);obj["meter"]=Json(c.meter);obj["fahrenheit"]=Json(c.fahrenheit);
    obj["name"]=Json(utf8(c.place.name));obj["latitude"]=Json(c.place.lat);obj["longitude"]=Json(c.place.lon);
    auto encoded=Json(obj).serialize(true);
    auto tmp=path+format(L".%lu.tmp",GetCurrentProcessId());
    HANDLE f=CreateFileW(tmp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(f==INVALID_HANDLE_VALUE)return false;
    DWORD written=0;
    bool ok=WriteFile(f,encoded.data(),DWORD(encoded.size()),&written,nullptr)&&written==encoded.size();
    CloseHandle(f);
    if(ok && MoveFileExW(tmp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING))return true;
    DeleteFileW(tmp.c_str());return false;
}

static wstring sky(int code){
    if(code==0)return L"CLEAR";
    if(code==1)return L"FAIR";
    if(code<=3)return L"CLOUDY";
    if(code<=48)return L"FOG";
    if(code<=57)return L"DRIZZLE";
    if(code<=67)return L"RAIN";
    if(code<=77||code==85||code==86)return L"SNOW";
    if(code<=82)return L"SHOWERS";
    return L"STORM";
}
Report parsePlaces(const string& body){
    Report r;
    Json obj;
    if(picojson::parse(obj,body).empty()&&obj.is<picojson::object>()){
        const auto& hits=obj.get("results");
        if(hits.is<picojson::array>())for(const auto& hit:hits.get<picojson::array>()){
            if(!hit.is<picojson::object>())continue;
            auto p=location(hit);
            if(!p.valid())continue;
            auto area=str(hit,"admin1"),country=str(hit,"country_code");
            // Keep the actual name separate from the search result's region.
            p.region=(area.empty()||area==p.name?L"":L", "+area)+(country.empty()?L"":L", "+country);
            r.matches.push_back(std::move(p));
        }
    }
    if(r.matches.empty())r.error=L"No match. Try a city and country code.";
    return r;
}
Report parseWeather(const string& body){
    Report r;
    r.error=L"Forecast unavailable";
    Json obj;
    if(!picojson::parse(obj,body).empty()||!obj.is<picojson::object>())return r;
    const auto& current=obj.get("current");
    const auto& daily=obj.get("daily");
    if(!current.is<picojson::object>()||!daily.is<picojson::object>())return r;
    auto first=[&](const char* key){
        const auto& v=daily.get(key);
        if(!v.is<picojson::array>()||v.get<picojson::array>().empty()||!v.get(0).is<double>())return 999.;
        return v.get(0).get<double>();
    };
    double temp=num(current,"temperature_2m",999), code=num(current,"weather_code",999);
    double lo=first("temperature_2m_min"), hi=first("temperature_2m_max"), rain=first("precipitation_probability_max");
    if(std::abs(temp)>110 || std::abs(lo)>110 || std::abs(hi)>110 || hi<lo || code<0 || code>99)return r;
    r.weather={temp,lo,hi,(rain>=0&&rain<=100)?int(rain):-1,sky(int(code)),GetTickCount64()};
    r.error.clear();return r;
}

// Fixed HTTPS endpoints only. Never block the tray thread or allow a redirect
// to send a location to a different service.
static string download(const wchar_t* host,const wstring& path){
    using Handle=std::unique_ptr<void,decltype(&WinHttpCloseHandle)>;
    Handle session(WinHttpOpen(L"EvangelionHUD/1.0",WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,nullptr,nullptr,0),WinHttpCloseHandle);
    if(!session)return {};
    WinHttpSetTimeouts(session.get(),4000,4000,5000,6000);
    Handle conn(WinHttpConnect(session.get(),host,INTERNET_DEFAULT_HTTPS_PORT,0),WinHttpCloseHandle);
    if(!conn)return {};
    Handle req(WinHttpOpenRequest(conn.get(),L"GET",path.c_str(),nullptr,nullptr,nullptr,WINHTTP_FLAG_SECURE),WinHttpCloseHandle);
    if(!req)return {};
    DWORD policy=WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
    WinHttpSetOption(req.get(),WINHTTP_OPTION_REDIRECT_POLICY,&policy,sizeof(policy));
    if(!WinHttpSendRequest(req.get(),nullptr,0,nullptr,0,0,0)||!WinHttpReceiveResponse(req.get(),nullptr))return {};
    DWORD status=0,len=sizeof(status);
    if(!WinHttpQueryHeaders(req.get(),WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,nullptr,&status,&len,nullptr)||status!=200)return {};
    string data;
    char block[4096];
    DWORD n=0;
    while(data.size()<262144){
        if(!WinHttpReadData(req.get(),block,sizeof(block),&n))return {};
        if(!n)return data;
        data.append(block,n);
    }
    return {};
}
Report searchPlaces(wstring city){
    wstring url=L"/v1/search?count=10&language=en&name=";
    for(unsigned char ch:utf8(city)){
        if((ch>='a'&&ch<='z')||(ch>='A'&&ch<='Z')||(ch>='0'&&ch<='9')||ch=='-')url+=wchar_t(ch);
        else url+=format(L"%%%02X",unsigned(ch));
    }
    auto body=download(L"geocoding-api.open-meteo.com",url);
    if(body.empty())return {{},{},L"Search failed. Check your internet connection."};
    return parsePlaces(body);
}
Report forecast(Place p){
    wstring path=format(L"/v1/forecast?latitude=%.4f&longitude=%.4f",p.lat,p.lon);
    path+=L"&current=temperature_2m,weather_code&daily=temperature_2m_min,temperature_2m_max,precipitation_probability_max&timezone=auto&forecast_days=1";
    return parseWeather(download(L"api.open-meteo.com",path));
}
void applyWeather(Sample& out,const WeatherData& data,const Config& c,Tick now){
    auto& r=out[Weather];
    r={};
    if(!c.on(Weather)||!data.fetched||now-data.fetched>=7200000)return;
    auto degree=[&](double x){return int(std::round(c.fahrenheit?x*1.8+32:x));};
    r.title=L"WEATHER";r.jp=c.place.name;r.shortName=L"WX";
    r.value=degree(data.temp);r.digits=std::to_wstring(int(r.value));
    r.unit=c.fahrenheit?L"°F":L"°C";
    r.detail=data.sky;
    if(now-data.fetched>=1800000)r.detail=format(L"OLD %llum",(now-data.fetched)/60000);
    r.note=format(L"%d° / %d°",degree(data.low),degree(data.high));
    if(data.rain>=0)r.note+=format(L"   %d%%",data.rain);
}
}
