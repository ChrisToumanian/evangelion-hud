#pragma once
#include "hud.hpp"

namespace Gdiplus { class Graphics; }

namespace hud {
constexpr UINT exitSaverMsg=WM_APP+28;

// Only the final pixels and their animated accents cross threads.
struct SaverImage {
    int width=0,height=0,brightness=100;
    vector<uint32_t> pixels,patch;
    MotionLayer motion;
    vector<RECT> previous;
    void animate(HDC dc,const RECT& display,Tick now);
    void present(HDC dc,const RECT& display,Tick now);
};

// Keep layout history, cached maps and GDI handles with the renderer.
struct SaverFrame : SaverImage {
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
    vector<uint32_t> flat,blur,soft;
    static Grid gridFor(int width,int height);
    bool render(Model& model,const Config& settings,int w,int h,Tick utc);
};

// Draw directly in wall coordinates. The chrome stays in the same logical
// units as a normal panel, while the plot has a larger viewport.
void drawFeature(Gdiplus::Graphics& g,Surface& atlas,MapLayer& map,const Model& model,
                 const Config& settings,const Panel& panel);

class SaverRenderer;
struct ScreenSaver {
    ScreenSaver();
    ~ScreenSaver();
    HWND window=nullptr,owner=nullptr;
    RECT display{};
    POINT mouse{};
    bool wasHidden=false,leaving=false;
    Layout desktop;
    bool liveMotion=false,ticking=false,ready=false;
    SaverImage image;
    std::unique_ptr<SaverRenderer> renderer;
    bool open(HWND host,const RECT& work,Model& model,bool hidden);
    void close(Model& model);
    void update(const Model& model,const Config& settings);
    void presentNext();
    static LRESULT CALLBACK proc(HWND w,UINT msg,WPARAM wp,LPARAM lp);
};
}
