// Run with a HUD on an interactive desktop. This checks frame submission and
// window placement, not whether another application covers the HUD.
#include "desktop.hpp"
#include <iostream>

int main(){
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    auto overlay=FindWindowW(hud::hudName,nullptr);
    if(!overlay || GetParent(overlay) || (GetWindowLongPtrW(overlay,GWL_STYLE)&WS_CHILD)){
        std::cerr<<"Missing top-level HUD overlay.\n";return 1;
    }
    auto style=GetWindowLongPtrW(overlay,GWL_EXSTYLE);
    if(!IsWindowVisible(overlay)||!(style&WS_EX_LAYERED)||!(style&WS_EX_NOACTIVATE)||
       (style&WS_EX_TOPMOST)||!(style&WS_EX_TRANSPARENT))return 1;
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
             <<" HUD at ("<<rect.left<<", "<<rect.top<<") as a top-level click-through overlay.\n";
}
