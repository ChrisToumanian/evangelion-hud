#include "desktop.hpp"

namespace hud {
HWND createDesktopOverlay(){
    // A top-level popup stays visible over the wallpaper. It never accepts
    // input or becomes a child of an Explorer window.
    constexpr DWORD style=WS_EX_LAYERED|WS_EX_NOACTIVATE|WS_EX_TRANSPARENT|WS_EX_TOOLWINDOW;
    return CreateWindowExW(style,hudName,L"NORAD@home",WS_POPUP,0,0,0,0,
                           nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
}
}
