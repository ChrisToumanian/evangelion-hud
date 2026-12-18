#pragma once
// Short returns leave the sides of a contact label open on a crowded map.
// Both the tracking panel and full map use the same unit-scaled strokes.
namespace hud::scopeplot {
inline void bracket(Gdiplus::Graphics& g,Gdiplus::RectF r,Gdiplus::Color color,float u=1){
    using namespace Gdiplus;
    Pen pen(color,.88f*u);
    for(float sign:{1.f,-1.f}){
        float y=sign>0?r.Y:r.GetBottom(),d=sign*3*u;
        PointF rail[]={{r.X,y+d},{r.X,y},{r.GetRight(),y},{r.GetRight(),y+d}};
        g.DrawLines(&pen,rail,4);
    }
}
inline void pointer(Gdiplus::Graphics& g,float x,float y,float w,float h,Gdiplus::Color color){
    using namespace Gdiplus;
    float d=std::min(6.f,h/2);
    PointF shape[]={{x,y+h/2},{x+d,y},{x+w,y},{x+w,y+h},{x+d,y+h}};
    Pen pen(color,1);
    g.DrawPolygon(&pen,shape,5);
}
} // namespace hud::scopeplot
