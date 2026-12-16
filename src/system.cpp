#include "hud.hpp"
#include <cwctype>

namespace hud {
namespace {
wstring machineText(const wchar_t* path,const wchar_t* name){
    wchar_t buf[256]{};
    DWORD size=sizeof(buf);
    return RegGetValueW(HKEY_LOCAL_MACHINE,path,name,RRF_RT_REG_SZ,nullptr,buf,&size)==ERROR_SUCCESS?buf:L"";
}
void eraseAll(wstring& text,const wchar_t* part){
    for(size_t i=0;(i=text.find(part,i))!=wstring::npos;)text.erase(i,wcslen(part));
}
}

// Prefer the actual model number over vendor boilerplate in the narrow column.
wstring compactDeviceName(wstring name){
    for(auto token:{L"(R)",L"(TM)",L"(tm)",L"®",L"™"})eraseAll(name,token);
    for(auto suffix:{L" @ ",L" with Radeon",L" w/ Radeon",L" with Intel",L" Processor",L" Laptop GPU",L" CPU"}){
        auto pos=name.find(suffix);
        if(pos!=wstring::npos && pos>0)name.resize(pos);
    }
    if(auto core=name.find(L"-Core");core!=wstring::npos){
        while(core && iswdigit(name[core-1]))--core;
        if(core && name[core-1]==L' ')name.resize(core);
    }
    auto gen=name.find(L" Gen Intel ");
    if(gen!=wstring::npos)name.erase(0,gen+5);
    for(auto vendor:{L"Intel Core ",L"AMD Ryzen ",L"NVIDIA GeForce ",L"AMD Radeon "}){
        if(name.rfind(vendor,0)==0)name.erase(0,name.find(L' ')+1);
    }
    wstring value;
    for(auto ch:name){
        if(!iswspace(ch))value+=ch;
        else if(!value.empty() && value.back()!=L' ')value+=L' ';
    }
    if(!value.empty() && value.back()==L' ')value.pop_back();
    return value;
}

SystemSummary querySystemSummary(const wstring& monitor){
    SystemSummary info;
    SYSTEM_INFO native{};
    GetNativeSystemInfo(&native);
    info.architecture=native.wProcessorArchitecture==PROCESSOR_ARCHITECTURE_ARM64?L"ARM64":L"x64";
    constexpr auto version=L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion";
    auto build=machineText(version,L"CurrentBuildNumber");
    auto release=machineText(version,L"DisplayVersion");
    auto os=machineText(version,L"ProductName");
    // Windows 11 can retain the earlier product name in this registry field.
    if(os.find(L"Server")==wstring::npos && !build.empty())
        os=wcstoul(build.c_str(),nullptr,10)>=22000?L"Windows 11":L"Windows 10";
    if(os.empty())os=L"Windows";
    if(!release.empty())os+=L" "+release;
    auto cpu=machineText(L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0",L"ProcessorNameString");

    // Pair the active adapter and native pixel mode by Windows display ID.
    DISPLAY_DEVICEW selected{};
    for(DWORD i=0;;++i){
        DISPLAY_DEVICEW display{};
        display.cb=sizeof(display);
        if(!EnumDisplayDevicesW(nullptr,i,&display,0))break;
        if(!(display.StateFlags&DISPLAY_DEVICE_ACTIVE))continue;
        if(monitor==display.DeviceName){selected=display;break;}
        if(display.StateFlags&DISPLAY_DEVICE_PRIMARY_DEVICE)selected=display;
    }
    DEVMODEW mode{};
    mode.dmSize=sizeof(mode);
    wstring resolution,refresh;
    if(EnumDisplaySettingsW(selected.cb?selected.DeviceName:nullptr,ENUM_CURRENT_SETTINGS,&mode)){
        resolution=format(L"%lu × %lu",mode.dmPelsWidth,mode.dmPelsHeight);
        if(mode.dmDisplayFrequency>1)refresh=format(L"%lu Hz",mode.dmDisplayFrequency);
    }
    info.rows={{L"OS",os},{L"RES",resolution},{L"CPU",compactDeviceName(cpu)},
               {L"GPU",compactDeviceName(selected.DeviceString)},{L"RAM",L""}};
    if(!refresh.empty())info.rows.push_back({L"RATE",refresh});
    if(auto threads=GetActiveProcessorCount(ALL_PROCESSOR_GROUPS))
        info.rows.push_back({L"THR",std::to_wstring(threads)});
    if(!build.empty())info.rows.push_back({L"BLD",build});
    return info;
}
}
