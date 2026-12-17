#pragma once
#include "hud.hpp"
#include <shellapi.h>

namespace hud {
struct SaverCommand {
    enum Mode { Tray, Run, Configure, Preview, Invalid } mode=Tray;
    HWND parent=nullptr;
    static SaverCommand parse(const wchar_t* args);
};

// The optional ZIP companion is offered only when it is beside the widget.
struct SaverSetup {
    wstring widget,saver;
    static SaverSetup beside(const wstring& executable);
    bool available() const;
    bool install(HWND owner,decltype(&ShellExecuteExW) open=ShellExecuteExW) const;
};

// The small child of Windows' Screen Saver Settings uses only local astronomy.
int runPreview(HINSTANCE module,HWND parent);
}
