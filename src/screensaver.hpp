#pragma once
#include "hud.hpp"

namespace hud {
constexpr UINT exitSaverMsg=WM_APP+28;

// Own the large render buffers only for the lifetime of the full-screen view.
struct SaverFrame {
    int width=0,height=0;
    Tick lastStripAt=0;
    int bandSlot=0;
    Surface atlas;
    vector<uint32_t> pixels,flat,blur,soft;
    static Grid gridFor(int width,int height);
    bool render(Model& model,const Config& settings,int w,int h,Tick utc);
};

struct ScreenSaver {
    HWND window=nullptr,owner=nullptr;
    RECT display{};
    POINT mouse{};
    bool wasHidden=false,leaving=false;
    Layout desktop;
    std::unique_ptr<SaverFrame> frame;
    bool open(HWND host,const RECT& work,Model& model,bool hidden);
    void close(Model& model);
    void update(Model& model,const Config& settings);
    static LRESULT CALLBACK proc(HWND w,UINT msg,WPARAM wp,LPARAM lp);
};
}
