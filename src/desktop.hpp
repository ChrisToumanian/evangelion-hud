#pragma once
#include "hud.hpp"

namespace hud {
constexpr wchar_t hudName[]=L"norad-at-home.Windshield.1";
constexpr wchar_t frameProperty[]=L"norad-at-home.PresentedFrame";

HWND createDesktopOverlay();
}
