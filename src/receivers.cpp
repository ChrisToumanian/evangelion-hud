#include "instruments.hpp"
#include <ws2tcpip.h>
#include <fstream>
#include <filesystem>
#include <sstream>
namespace hud {
namespace {
struct Network {
    WSADATA wsa{};
    bool ok=WSAStartup(MAKEWORD(2,2),&wsa)==0;
    ~Network(){if(ok)WSACleanup();}
};
struct Session {
    Network net;
    SOCKET s=INVALID_SOCKET;
    ~Session(){if(s!=INVALID_SOCKET)closesocket(s);}
    bool open(const char* host,const char* port,int wait){
        if(!net.ok)return false;
        addrinfo hints{},*records=nullptr;hints.ai_family=AF_INET;hints.ai_socktype=SOCK_STREAM;
        if(getaddrinfo(host,port,&hints,&records)||!records)return false;
        s=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
        u_long mode=1;
        bool ready=s!=INVALID_SOCKET && !ioctlsocket(s,FIONBIO,&mode);
        if(ready && connect(s,records->ai_addr,int(records->ai_addrlen))==SOCKET_ERROR){
            WSAPOLLFD poll{s,POLLWRNORM,0};
            ready=WSAGetLastError()==WSAEWOULDBLOCK && WSAPoll(&poll,1,wait)>0 &&
                  (poll.revents&POLLWRNORM) && !(poll.revents&(POLLERR|POLLHUP));
        }
        freeaddrinfo(records);return ready;
    }
    string read(const string& request,int ms,const char* end=nullptr){
        if(send(s,request.c_str(),int(request.size()),0)!=int(request.size()))return {};
        Tick stop=GetTickCount64()+ms;
        string body;char block[2048];
        while(body.size()<128*1024){
            Tick now=GetTickCount64();
            if(now>=stop)break;
            WSAPOLLFD poll{s,POLLRDNORM,0};
            if(WSAPoll(&poll,1,int(stop-now))<=0)break;
            int n=recv(s,block,sizeof(block),0);
            if(n<=0)break;
            body.append(block,n);
            if(end && body.find(end)!=string::npos)break;
        }
        return body;
    }
};
bool validID(const string& id,size_t limit){
    return !id.empty() && id.size()<=limit && id.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")==string::npos;
}
}
void readUps(Instrument& v){
    // The user must enable UPS. Only inspect the first local NUT device.
    Session client;
    if(!client.open("127.0.0.1","3493",250))return;
    std::istringstream data(client.read("LIST UPS\n",500,"END LIST UPS"));
    string line,name;
    while(std::getline(data,line)){
        std::istringstream in(line);string key;
        if(in>>key>>name && key=="UPS" && validID(name,48))break;
        name.clear();
    }
    if(name.empty())return;
    std::istringstream vars(client.read("LIST VAR "+name+"\n",500,"END LIST VAR"));
    std::map<string,double> stats;
    while(std::getline(vars,line)){
        std::istringstream row(line);string type,ups,key;char quote;double number;
        if(row>>type>>ups>>key>>quote>>number && quote=='"' && type=="VAR" &&
           ups==name && std::isfinite(number) && number>=0 && number<1e8)stats[key]=number;
    }
    Instrument found;found.headline=fromBytes(name);found.caption=L"NUT / UPS";
    if(stats.count("ups.load"))found.add(L"LOAD",format(L"%.1f",stats["ups.load"]),L"%");
    if(stats.count("input.voltage"))found.add(L"INPUT",format(L"%.1f",stats["input.voltage"]),L"V");
    if(stats.count("battery.runtime"))found.add(L"RUNTIME",format(L"%.1f",stats["battery.runtime"]/60),L"min");
    if(stats.count("battery.charge"))found.add(L"CHARGE",format(L"%.0f",stats["battery.charge"]),L"%");
    if(!found.fields.empty())v=std::move(found);
}
Instrument aprsPositions(string_view data,const Config& c,Tick utc){
    std::map<string,Contact> stations;
    while(!data.empty()){
        auto end=data.find('\n');auto packet=data.substr(0,end);
        data.remove_prefix(end==string_view::npos?data.size():end+1);
        if(packet.empty() || packet.size()>512 || packet[0]=='#')continue;
        auto dest=packet.find('>'),sep=packet.find(':');
        if(dest>9 || sep==string_view::npos || sep<=dest || sep+2>=packet.size())continue;
        string call(packet.substr(0,dest));
        if(!validID(call,9))continue;
        auto pos=packet.substr(sep+1);
        bool timed=pos[0]=='/'||pos[0]=='@';
        if((!timed && pos[0]!='!' && pos[0]!='=') || pos.size()<size_t(timed?27:20))continue;
        pos.remove_prefix(timed?8:1);
        // APRS uncompressed positions only. Do not infer coordinates for
        // ambiguous, compressed or Mic-E packets.
        auto coordinate=[&](int start,int digits,char plus,char minus){
            double value=0,minutes=0;int i=start;
            for(;i<start+digits;i++){
                if(pos[i]<'0'||pos[i]>'9')return double(NAN);
                value=value*10+(pos[i]-'0');
            }
            if(pos[i+2]!='.')return double(NAN);
            for(int k:{0,1,3,4}){
                if(pos[i+k]<'0'||pos[i+k]>'9')return double(NAN);
                minutes=minutes*10+pos[i+k]-'0';
            }
            if(minutes>=6000 || (pos[i+5]!=plus && pos[i+5]!=minus))return double(NAN);
            return (value+minutes/6000)*(pos[i+5]==minus?-1:1);
        };
        Contact pt;pt.name=fromBytes(call);pt.lat=coordinate(0,2,'N','S');pt.lon=coordinate(9,3,'E','W');pt.utc=utc;
        if(!std::isfinite(pt.lat)||!std::isfinite(pt.lon))continue;
        bool weather=pos[18]=='_';pt.subtitle=weather?L"WX":L"APRS";
        auto tail=pos.substr(19);
        if(tail.size()>=7 && tail[3]=='/' && tail.substr(0,7).find_first_not_of("0123456789/")==string_view::npos){
            int az=0,speed=0;
            if(sscanf(string(tail.substr(0,7)).c_str(),"%3d/%3d",&az,&speed)==2 && az<=360){
                pt.fields.push_back({weather?L"WIND":L"SPEED",std::to_wstring(speed),weather?L"mph":L"kt"});
                pt.fields.push_back({weather?L"FROM":L"COURSE",std::to_wstring(az),L"°"});
                if(speed && !weather)pt.subtitle=L"MOBILE";
            }
        }
        if(weather){
            auto t=tail.find('t');
            if(t!=string_view::npos && t+4<=tail.size()){
                int temp=0;
                if(sscanf(string(tail.substr(t+1,3)).c_str(),"%d",&temp)==1 && temp>=-99 && temp<160)
                    pt.fields.push_back({L"TEMP",std::to_wstring(c.degrees((temp-32)/1.8)),c.temperatureUnit()});
            }
        }
        stations[call]=std::move(pt);
    }
    Instrument card;
    for(auto& row:stations)card.nearby(c.place,std::move(row.second),10,100);
    return card;
}
Instrument readAprs(const Config& c,Tick utc){
    // A callsign file is a separate, explicit opt-in to cleartext APRS-IS.
    // No default identity, passcode, beacon, or packet forwarding.
    if(!c.on(Aprs))return {};
    std::ifstream f{std::filesystem::path(telemetryPath()+L"aprs-call.txt")};
    char line[12]{};
    if(!f.getline(line,sizeof(line)))return {};
    string call(line);
    if(!validID(call,9)||call.size()<3||call.find('_')!=string::npos)return {};
    auto& p=c.place;
    const char* region=p.lon< -30?(p.lat>15?"noam.aprs2.net":"soam.aprs2.net"):
                         p.lon<65?"euro.aprs2.net":p.lat< -10?"aunz.aprs2.net":"asia.aprs2.net";
    Session stream;
    if(!stream.open(region,"14580",3000))return {};
    char request[128];
    snprintf(request,sizeof(request),"user %s pass -1 vers EvangelionHUD 1.1 filter r/%.1f/%.1f/150\r\n",
            call.c_str(),p.lat,p.lon);
    return aprsPositions(stream.read(request,12000),c,utc);
}
} // namespace hud
