// Run with a visible HUD in click-through mode, on an interactive Explorer desktop.
#include "desktop.hpp"
#include <iostream>

int main(){
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    auto layer=hud::desktopLayer(false);
    if(!layer.available()){std::cerr<<"Separate Explorer layers unavailable.\n";return 1;}
    auto overlay=FindWindowExW(layer.parent,nullptr,hud::hudName,nullptr);
    if(!overlay || !IsWindowVisible(overlay)){
        auto popup=FindWindowW(hud::hudName,nullptr);
        std::cerr<<"No visible HUD on the wallpaper layer. Child present: "<<bool(overlay)
                 <<", parent visible: "<<IsWindowVisible(layer.parent)
                 <<", fallback window: "<<bool(popup)<<"\n";
        if(overlay)std::cerr<<"HUD styles: "<<std::hex<<GetWindowLongPtrW(overlay,GWL_STYLE)
                            <<", "<<GetWindowLongPtrW(overlay,GWL_EXSTYLE)<<"\n";
        return 1;
    }
    if(layer.parent!=layer.wallpaper){
        if(GetWindow(overlay,GW_HWNDPREV)!=layer.icons ||
           FindWindowExW(layer.parent,overlay,L"WorkerW",nullptr)!=layer.wallpaper){
            std::cerr<<"The HUD is not between the desktop icons and wallpaper.\n";return 1;
        }
    }
    auto style=GetWindowLongPtrW(overlay,GWL_EXSTYLE);
    if(!(style&WS_EX_LAYERED)||!(style&WS_EX_TRANSPARENT)||!(style&WS_EX_NOACTIVATE))return 1;
    RECT rect{};
    if(!GetWindowRect(overlay,&rect)||rect.right<=rect.left||rect.bottom<=rect.top ||
       !MonitorFromRect(&rect,MONITOR_DEFAULTTONULL))return 1;
    std::cout<<"Desktop icons precede the visible "<<rect.right-rect.left<<" x "<<rect.bottom-rect.top
             <<" HUD at ("<<rect.left<<", "<<rect.top<<").\n";
}
