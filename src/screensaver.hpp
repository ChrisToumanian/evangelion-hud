#pragma once
#include "hud.hpp"

namespace Gdiplus { class Graphics; }

namespace hud {
constexpr UINT exitSaverMsg=WM_APP+28;

// Own the large render buffers only for the lifetime of the full-screen view.
struct SaverFrame {
    int width=0,height=0;
    Tick lastStripAt=0;
    int bandSlot=0;
    Metric featured=Count;
    vector<Metric> sides;
    Tick lastMoveAt=0;
    unsigned sideTurn=0;
    void chooseSides(const Layout& layout,const Config& settings);
    Tick changeAt=0;
    std::array<unsigned,EndMetric> lastShown{};
    unsigned sequence=0;
    MapLayer featureMap;
    Surface atlas;
    Panel chooseFeature(const Model& model,const Config& settings,Tick utc);
    vector<uint32_t> pixels,flat,blur,soft;
    static Grid gridFor(int width,int height);
    bool render(Model& model,const Config& settings,int w,int h,Tick utc);
};

// Draw directly in wall coordinates. The chrome stays in the same logical
// units as a normal panel, while the plot has a larger viewport.
void drawFeature(Gdiplus::Graphics& g,Surface& atlas,MapLayer& map,const Model& model,
                 const Config& settings,const Panel& panel);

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
