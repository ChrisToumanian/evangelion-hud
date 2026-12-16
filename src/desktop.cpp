#include "desktop.hpp"

namespace hud {
namespace {
DesktopLayer findLayers(HWND shell){
    auto view=FindWindowExW(shell,nullptr,L"SHELLDLL_DefView",nullptr);
    if(view && (GetWindowLongPtrW(view,GWL_EXSTYLE)&WS_EX_LAYERED)){
        auto wallpaper=FindWindowExW(shell,view,L"WorkerW",nullptr);
        if(wallpaper)return {shell,view,wallpaper};
    }
    // Classic Explorer uses two top-level WorkerW windows. Only consider
    // windows owned by the shell process, never regular folder windows.
    DWORD pid=0;
    GetWindowThreadProcessId(shell,&pid);
    if(!pid)return {};
    HWND worker=nullptr;
    while((worker=FindWindowExW(nullptr,worker,L"WorkerW",nullptr))){
        DWORD owner=0;
        GetWindowThreadProcessId(worker,&owner);
        if(owner!=pid || !IsWindowVisible(worker))continue;
        auto icons=FindWindowExW(worker,nullptr,L"SHELLDLL_DefView",nullptr);
        if(!icons)continue;
        auto wallpaper=FindWindowExW(nullptr,worker,L"WorkerW",nullptr);
        if(wallpaper && IsWindowVisible(wallpaper) && GetWindowThreadProcessId(wallpaper,&owner) && owner==pid)
            return {wallpaper,icons,wallpaper};
    }
    return {};
}
}
DesktopLayer desktopLayer(bool request){
    auto shell=GetShellWindow();
    wchar_t name[32]{};
    if(!shell || !GetClassNameW(shell,name,32) || wcscmp(name,L"Progman")!=0)return {};
    auto layer=findLayers(shell);
    if(layer.parent || !request)return layer;
    // Explorer's undocumented wallpaper request. Bound the wait, recheck
    // the resulting hierarchy and fall back to a regular bottom window.
    constexpr UINT splitWallpaper=0x052C;
    SendMessageTimeoutW(shell,splitWallpaper,0xD,1,SMTO_ABORTIFHUNG|SMTO_BLOCK,750,nullptr);
    return findLayers(shell);
}
}
