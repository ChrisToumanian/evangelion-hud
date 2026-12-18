#include "instruments.hpp"
#import <Cocoa/Cocoa.h>
#include <CoreAudio/CoreAudio.h>
#include <IOKit/ps/IOPowerSources.h>
#include <mach/mach.h>
#include <sys/sysctl.h>
#include <sys/mount.h>
#include <libproc.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <arpa/inet.h>

namespace hud {
#include "readings.inc"
namespace {
constexpr double GiB=1073741824.;
wstring systemString(const char* key){
    char buffer[256]{};
    size_t size=sizeof(buffer);
    return sysctlbyname(key,buffer,&size,nullptr,0)?L"":mac::wide(buffer);
}
struct NetworkSample {
    AdapterInfo adapter;
    uint64_t rx=0,tx=0;
};
NetworkSample network(){
    NetworkSample result;
    ifaddrs* list=nullptr;
    if(getifaddrs(&list))return result;
    for(auto p=list;p;p=p->ifa_next){
        if(!p->ifa_addr || !(p->ifa_flags&IFF_UP) || p->ifa_flags&IFF_LOOPBACK)continue;
        int family=p->ifa_addr->sa_family;
        if(family==AF_LINK && p->ifa_data){
            auto info=static_cast<if_data*>(p->ifa_data);
            result.rx+=info->ifi_ibytes;
            result.tx+=info->ifi_obytes;
        }
        if(family!=AF_INET || result.adapter.available())continue;
        char ip[INET_ADDRSTRLEN]{};
        auto addr=reinterpret_cast<sockaddr_in*>(p->ifa_addr);
        if(!inet_ntop(AF_INET,&addr->sin_addr,ip,sizeof(ip)))continue;
        result.adapter.localIp=mac::wide(ip);
        result.adapter.name=mac::wide(p->ifa_name);
        result.adapter.id=if_nametoindex(p->ifa_name);
    }
    freeifaddrs(list);
    return result;
}
void battery(Reading& r){
    auto snapshot=IOPSCopyPowerSourcesInfo();
    if(!snapshot)return;
    NSArray* sources=CFBridgingRelease(IOPSCopyPowerSourcesList(snapshot));
    for(id item in sources){
        NSDictionary* source=(__bridge NSDictionary*)IOPSGetPowerSourceDescription(snapshot,(__bridge CFTypeRef)item);
        if(![source[@"Type"] isEqual:@"InternalBattery"])continue;
        double max=[source[@"Max Capacity"] doubleValue];
        if(max>0)percent(r,100*[source[@"Current Capacity"] doubleValue]/max,L"BATTERY",L"電源",L"BAT",L"POWER",
            [source[@"Is Charging"] boolValue]?L"CHARGING":[source[@"Power Source State"] isEqual:@"AC Power"]?L"AC":L"BATTERY");
        break;
    }
    CFRelease(snapshot);
}
void audio(Reading& r){
    AudioObjectPropertyAddress addr{kAudioHardwarePropertyDefaultOutputDevice,kAudioObjectPropertyScopeGlobal,kAudioObjectPropertyElementMain};
    AudioDeviceID device=0;
    UInt32 n=sizeof(device);
    if(AudioObjectGetPropertyData(kAudioObjectSystemObject,&addr,0,nullptr,&n,&device))return;
    addr={kAudioDevicePropertyVolumeScalar,kAudioDevicePropertyScopeOutput,kAudioObjectPropertyElementMain};
    Float32 level=0;
    n=sizeof(level);
    if(AudioObjectGetPropertyData(device,&addr,0,nullptr,&n,&level)){
        addr.mElement=1;
        if(AudioObjectGetPropertyData(device,&addr,0,nullptr,&n,&level))return;
    }
    percent(r,level*100,L"VOLUME",L"音量",L"VOL",L"OUTPUT",L"CORE AUDIO");
}
vector<Reading> volumes(){
    vector<Reading> result;
    struct statfs* mounts=nullptr;
    int count=getmntinfo(&mounts,MNT_NOWAIT);
    for(int i=0;i<count;++i){
        auto& disk=mounts[i];
        auto path=std::string_view(disk.f_mntonname);
        // APFS exposes several helper volumes for the same startup disk.
        if(!(disk.f_flags&MNT_LOCAL) || !disk.f_blocks ||
           (path!="/" && !path.starts_with("/Volumes/")))continue;
        auto label=path=="/"?L"Startup":mac::wide(path.substr(9));
        auto size=double(disk.f_blocks)*disk.f_bsize/GiB;
        auto free=double(disk.f_bavail)*disk.f_bsize/GiB;
        auto& r=result.emplace_back();
        percent(r,100*(1-free/size),L"DISK USED",L"",label.c_str(),L"FREE",decimal(free)+L" GiB");
        r.capacityGiB=size;r.volumeName=r.sideTitle=label;r.sideValue=decimal(free);r.sideUnit=L"GiB";
    }
    return result;
}
}
wstring parseAddress(const std::string& body,bool ipv6){
    if(body.empty() || body.size()>64 || body.find('\0')!=std::string::npos)return {};
    auto text=body.substr(0,body.find_last_not_of(" \r\n\t")+1);
    int family=ipv6?AF_INET6:AF_INET;
    in6_addr addr{};
    char ip[INET6_ADDRSTRLEN]{};
    if(inet_pton(family,text.c_str(),&addr)!=1 || !inet_ntop(family,&addr,ip,sizeof(ip)))return {};
    return mac::wide(ip);
}
struct Sampler::Impl {
    uint64_t total=0,idle=0;
    Tick sampled=0,diskDue=0;
    NetworkSample link;
    vector<Reading> disks;
};
Sampler::Sampler():impl(new Impl){}
Sampler::~Sampler()=default;
Sample Sampler::poll(unsigned mask,const wstring& resolution,bool,bool){
    auto& previous=*impl;
    auto now=GetTickCount64();
    Sample sample;
    auto host=mach_host_self();
    if(mask&bit(Cpu)){
        host_cpu_load_info_data_t cpu{};
        mach_msg_type_number_t count=HOST_CPU_LOAD_INFO_COUNT;
        if(host_statistics(host,HOST_CPU_LOAD_INFO,(host_info_t)&cpu,&count)==KERN_SUCCESS){
            uint64_t idle=cpu.cpu_ticks[CPU_STATE_IDLE],total=0;
            for(auto tick:cpu.cpu_ticks)total+=tick;
            if(total>previous.total && previous.total && idle>=previous.idle){
                double usage=1.-double(idle-previous.idle)/(total-previous.total);
                percent(sample[Cpu],usage*100,L"CPU LOAD",L"演算負荷",L"CPU",L"30s PEAK",L"");
            }
            previous.total=total;previous.idle=idle;
        }
    }
    NSProcessInfo* system=NSProcessInfo.processInfo;
    auto total=double(system.physicalMemory)/GiB;
    if(mask&bit(SystemInfo)){
        auto v=system.operatingSystemVersion;
        auto& info=sample.info;
        info.architecture=systemString("hw.machine");
        info.rows={{L"OS",format(L"macOS %ld.%ld.%ld",long(v.majorVersion),long(v.minorVersion),long(v.patchVersion))},
                   {L"HOST",systemString("hw.model")},{L"RES",resolution},
                   {L"CPU",systemString("machdep.cpu.brand_string")},{L"RAM",decimal(total)+L" GiB"},
                   {L"THR",std::to_wstring(system.activeProcessorCount)},{L"BLD",systemString("kern.osversion")}};
    }
    if((mask&bit(Ram)) && total>0){
        vm_statistics64_data_t vm{};
        mach_msg_type_number_t count=HOST_VM_INFO64_COUNT;
        if(host_statistics64(host,HOST_VM_INFO64,(host_info64_t)&vm,&count)==KERN_SUCCESS){
            // Count active, wired and compressed memory. Reclaimable file
            // cache is excluded so this is an estimate of resident use.
            double used=(double(vm.active_count)+vm.wire_count+vm.compressor_page_count)*vm_kernel_page_size/GiB;
            percent(sample[Ram],100*used/total,L"MEMORY",L"メモリ",L"RAM",L"USED",decimal(used)+L" / "+decimal(total)+L" GiB");
            auto& r=sample[Ram];r.sideTitle=L"RAM USED";r.sideValue=decimal(used);r.sideUnit=L"GiB";r.capacityGiB=total;
        }
    }
    mach_port_deallocate(mach_task_self(),host);
    if(mask&bit(Disk)){
        if(now>=previous.diskDue){previous.disks=volumes();previous.diskDue=now+30000;}
        sample.drives=previous.disks;
        if(!sample.drives.empty())sample[Disk]=sample.drives.front();
    }
    if(mask&(bit(Adapter)|bit(Rx)|bit(Tx))){
        auto current=network();
        if(mask&bit(Adapter))sample.adapter=current.adapter;
        double elapsed=(now-previous.sampled)/1000.;
        if(previous.sampled && elapsed>0 && elapsed<5){
            if(current.rx>=previous.link.rx)traffic(sample[Rx],(current.rx-previous.link.rx)/elapsed,true);
            if(current.tx>=previous.link.tx)traffic(sample[Tx],(current.tx-previous.link.tx)/elapsed,false);
        }
        previous.link=current;
        previous.sampled=now;
    }
    if(mask&bit(Battery))battery(sample[Battery]);
    if(mask&bit(Audio))audio(sample[Audio]);
    if(mask&bit(Processes)){
        int count=proc_listallpids(nullptr,0);
        if(count>0){
            auto& r=sample[Processes];
            r.title=r.sideTitle=L"PROCESSES";r.decoration=L"プロセス";r.shortName=L"PROC";r.value=count;
            r.digits=r.sideValue=std::to_wstring(count);r.detail=L"SYSTEM";r.note=L"macOS";
        }
    }
    if(mask&bit(Idle)){
        auto& r=sample[Idle];
        auto sec=unsigned(CGEventSourceSecondsSinceLastEventType(kCGEventSourceStateCombinedSessionState,kCGAnyInputEventType));
        r.value=sec;r.digits=r.sideValue=std::to_wstring(sec<60?sec:sec<3600?sec/60:sec/3600);
        r.unit=r.sideUnit=sec<60?L"s":sec<3600?L"min":L"h";
        r.title=r.sideTitle=L"IDLE TIME";r.decoration=L"待機";r.shortName=L"IDLE";r.detail=L"SESSION";r.note=L"NO INPUT";
    }
    return sample;
}

struct LocalReader::Impl {
    std::array<Tick,EndMetric> due{};
    EnergyMeter energy;
};
LocalReader::LocalReader():impl(new Impl){}
LocalReader::~LocalReader()=default;
Series LocalReader::read(const Config& c,Tick utc,Metric,const ReadingSet* demand){
    @autoreleasepool {
        Series out;
        auto due=[&](Metric id){
            if(!c.on(id) || utc<impl->due[id] || (demand && !(*demand)[id]))return false;
            impl->due[id]=utc+channel(id).seconds;
            return true;
        };
        if(due(Ups))readUps(out[Ups]);
        if(due(Connectivity)){
            auto adapter=network().adapter;
            auto& card=out[Connectivity];
            card.headline=adapter.available()?L"CONNECTED":L"OFFLINE";
            card.caption=adapter.name;
            card.stamp=utc;
        }
        if(due(BatteryLife)){
            double left=IOPSGetTimeRemainingEstimate();
            if(left>0 && std::isfinite(left)){
                auto& card=out[BatteryLife];
                card.headline=remaining(utc+Tick(left),utc);card.caption=L"BATTERY";card.stamp=utc;
            }
        }
        // User-provided sensors remain opt-in and never require a privileged helper.
        if(c.on(CpuWatts)||c.on(GpuWatts)||c.on(Vram)){
            auto local=parseTelemetry(telemetryPath()+L"power.csv",Vram,c,utc);
            out.merge(local);
        }
        return out;
    }
}
}
