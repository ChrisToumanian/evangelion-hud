// Run with a HUD on an interactive desktop. This checks frame submission and
// window placement, not whether another application covers the HUD.
#include "desktop.hpp"
#include <iostream>

int main(){
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    auto overlay=FindWindowW(hud::hudName,nullptr);
    bool desktopChild=!overlay;
    if(desktopChild){
        auto layer=hud::desktopLayer(false);
        if(!layer.available()){std::cerr<<"No HUD window found.\n";return 1;}
        overlay=FindWindowExW(layer.parent,nullptr,hud::hudName,nullptr);
        if(!overlay){std::cerr<<"Missing HUD window.\n";return 1;}
        if(layer.parent!=layer.wallpaper && (GetWindow(overlay,GW_HWNDPREV)!=layer.icons ||
           FindWindowExW(layer.parent,overlay,L"WorkerW",nullptr)!=layer.wallpaper)){
            std::cerr<<"The HUD is not between the desktop icons and wallpaper.\n";return 1;
        }
    }
    auto style=GetWindowLongPtrW(overlay,GWL_EXSTYLE);
    if(!IsWindowVisible(overlay)||!(style&WS_EX_LAYERED)||!(style&WS_EX_NOACTIVATE)||
       (style&WS_EX_TOPMOST)||(desktopChild&&!(style&WS_EX_TRANSPARENT)))return 1;
    RECT rect{};
    if(!GetWindowRect(overlay,&rect)||rect.right<=rect.left||rect.bottom<=rect.top ||
       !MonitorFromRect(&rect,MONITOR_DEFAULTTONULL))return 1;
    auto first=GetPropW(overlay,hud::frameProperty);
    Sleep(2200);
    auto second=GetPropW(overlay,hud::frameProperty);
    if(!first||!second||first==second){
        std::cerr<<"No new frame accepted by Windows during the check.\n";return 1;
    }
    std::cout<<"Windows accepted new frames for the "<<rect.right-rect.left<<" x "<<rect.bottom-rect.top
             <<" HUD at ("<<rect.left<<", "<<rect.top<<") in "<<(desktopChild?"behind-icons":"standard")<<" mode.\n";
}
