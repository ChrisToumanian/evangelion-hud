#pragma once
// Include after GDI+. Both map sizes place these last so a landmark can
// never displace a city, traffic marker, selection or instrument legend.
namespace hud {
namespace geography {
using namespace Gdiplus;
enum Kind {Airport,Lookout,Summit};
inline void drawMark(Graphics& g,Kind kind,float x,float y,float u,Color color){
    auto state=g.Save();
    g.TranslateTransform(x,y);
    g.ScaleTransform(u,u);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    Pen pen(color,1.05f);
    SolidBrush ink(color);
    switch(kind){
        case Airport:
            g.DrawEllipse(&pen,-3.6f,-3.6f,7.2f,7.2f);
            g.RotateTransform(35.f);
            g.FillRectangle(&ink,-.8f,-2.45f,1.6f,4.9f);
            break;
        case Lookout:
            g.FillRectangle(&ink,-2.6f,-3.4f,5.2f,2.4f);
            g.DrawLine(&pen,-3.6f,-.8f,3.6f,-.8f);
            g.DrawLine(&pen,-1.2f,-.8f,-2.4f,3.4f);
            g.DrawLine(&pen,1.2f,-.8f,2.4f,3.4f);
            g.DrawLine(&pen,-1.6f,1.5f,1.6f,1.5f);
            break;
        case Summit:{
            PointF mountain[]={{-3.6f,2.8f},{0,-3.5f},{3.6f,2.8f}};
            g.DrawPolygon(&pen,mountain,3);
            break;
        }
    }
    g.Restore(state);
}
inline wstring caption(const MapLayer::Landmark& p,Kind kind,bool large){
    auto name=p.name;
    auto replace=[&](const wchar_t* a,const wchar_t* b){
        auto pos=name.find(a);
        if(pos!=wstring::npos)name.replace(pos,wcslen(a),b);
    };
    if(kind==Lookout){
        replace(L" FIRE LOOKOUT",L"");
        replace(L" FIRE TOWER",L"");
        replace(L" LOOKOUT TOWER",L"");
        replace(L" LOOKOUT STATION",L"");
        replace(L" (HISTORICAL)",L" (HIST)");
    }
    if(kind!=Airport){
        replace(L"MOUNT ",L"MT ");
        replace(L" MOUNTAIN",L" MTN");
    }
    if(kind==Summit && large && name.size()<=19)name+=format(L" %d m",p.priority);
    return name;
}
template<class Clear,class Label>
void landmarks(Graphics& g,const MapLayer& layer,float cx,float cy,float zoom,float scale,
               bool large,int limit,vector<RectF>& busy,Clear clear,Label label){
    if(!limit)return;
    auto group=[&](Kind kind,const vector<MapLayer::Landmark>& sites,int maxLabels,Color tone){
        int count=0;
        for(auto& p:sites){
            if(count>=maxLabels)break;
            float x=cx+p.x*zoom,y=cy+p.y*zoom,r=5*scale;
            RectF icon(x-r,y-r,2*r,2*r);
            if(!clear(icon))continue;
            auto name=caption(p,kind,large);
            if(name.empty() || !label(x,y,name,tone))continue;
            drawMark(g,kind,x,y,scale,tone);
            icon.Inflate((large?13:4)*scale,(large?10:4)*scale);
            busy.push_back(icon);
            ++count;
        }
    };
    group(Airport,layer.airports,limit,Color(196,146,177,212));
    group(Lookout,layer.lookouts,std::max(1,limit/2),Color(194,209,168,104));
    group(Summit,layer.summits,limit,Color(193,146,191,160));
}
}
}
