#pragma once
#include "hud.hpp"

namespace hud {
struct SaverCommand {
    enum Mode { Tray, Run, Configure, Preview, Invalid } mode=Tray;
    HWND parent=nullptr;
    static SaverCommand parse(const wchar_t* args);
};

// The small child of Windows' Screen Saver Settings uses only local astronomy.
int runPreview(HINSTANCE module,HWND parent);
}
