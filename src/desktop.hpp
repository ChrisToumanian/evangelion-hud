#pragma once
#include "hud.hpp"

namespace hud {
constexpr wchar_t hudName[]=L"EvangelionHUD.Windshield.1";
constexpr wchar_t frameProperty[]=L"EvangelionHUD.PresentedFrame";

// On current Windows the HUD is a sibling of the icon view. On older
// desktops it is a child of a separate wallpaper window below the icons.
struct DesktopLayer {
    HWND parent=nullptr, icons=nullptr, wallpaper=nullptr;
    HWND insertAfter() const {
        if(!parent)return HWND_BOTTOM;
        return parent==wallpaper?HWND_TOP:icons;
    }
    bool available() const {
        return IsWindow(parent)&&IsWindow(icons)&&IsWindow(wallpaper);
    }
};
DesktopLayer desktopLayer(bool request);
}
