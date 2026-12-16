#include "hud.hpp"
#include <objidl.h>
#include <gdiplus.h>

namespace hud {
using namespace Gdiplus;
Surface::~Surface(){
    if(dc){SelectObject(dc,old);DeleteObject(bitmap);DeleteDC(dc);}
}
bool Surface::resize(int width){
    if(size==width && dc)return true;
    titles.clear();
    BITMAPINFO bi{};
    auto& b=bi.bmiHeader;
    b.biSize=sizeof(b);b.biWidth=width;b.biHeight=-width;b.biPlanes=1;b.biBitCount=32;
    void* bits=nullptr;
    HBITMAP dib=CreateDIBSection(nullptr,&bi,DIB_RGB_COLORS,&bits,nullptr,0);
    if(!dib)return false;
    if(!dc)dc=CreateCompatibleDC(nullptr);
    if(!dc){DeleteObject(dib);return false;}
    auto prev=SelectObject(dc,dib);
    if(bitmap)DeleteObject(bitmap);else old=prev;
    bitmap=dib;pixels=static_cast<uint32_t*>(bits);size=width;
    blur.resize(size*size);
    return true;
}

namespace {
const Color ice(143,220,250),mint(159,237,188),red(255,65,39);
constexpr int instrumentY=57,rowsY=42,rowHeight=20;
Color faded(Color c,BYTE opacity){return Color(opacity,c.GetR(),c.GetG(),c.GetB());}

struct Painter {
    Graphics& g;
    Surface& surface;
    Color hot,line;
    const Model& model;
    const Config& config;
    const Layout& l;
    Painter(Graphics& graphics,Surface& target,const Model& m,const Config& c):g(graphics),surface(target),
        hot(GetRValue(c.color),GetGValue(c.color),GetBValue(c.color)),
        line(c.color==orange?Color(255,116,26):hot),model(m),config(c),l(m.layout){}
    Painter forReading(const Reading& r) const {
        Painter p=*this;
        if(r.lowSpace())p.hot=p.line=red;
        return p;
    }
    void stroke(float x,float y,float x2,float y2,Color color,float width=1){
        Pen pen(color,width);g.DrawLine(&pen,x,y,x2,y2);
    }
    void box(float x,float y,float w,float h,Color color){
        SolidBrush brush(color);g.FillRectangle(&brush,x,y,w,h);
    }
    void label(const wstring& text,float x,float y,float width,float size,Color color,
               bool right=false,const wchar_t* family=L"Bahnschrift",bool fitText=false){
        if(text.empty())return;
        // Select a native font for CJK glyphs only. Keep the instrument
        // numerals and Latin technical abbreviations in their original faces.
        if(wcscmp(family,L"Yu Gothic") &&
           std::any_of(text.begin(),text.end(),[](wchar_t ch){return ch>=0x3000 && ch<=0xD7FF;})){
            if(config.language==Language::Korean||config.language==Language::Chinese)family=config.locale().font;
            else family=L"Yu Gothic UI";
        }
        Font face(family,size,FontStyleRegular,UnitPixel);
        Font fallback(L"Segoe UI",size,FontStyleRegular,UnitPixel);
        auto* font=face.GetLastStatus()==Ok?&face:&fallback;
        SolidBrush brush(color);
        StringFormat fmt(StringFormat::GenericTypographic());
        fmt.SetFormatFlags(StringFormatFlagsNoWrap|StringFormatFlagsNoClip);
        fmt.SetTrimming(StringTrimmingEllipsisCharacter);
        fmt.SetAlignment(right?StringAlignmentFar:StringAlignmentNear);
        fmt.SetLineAlignment(StringAlignmentCenter);
        RectF rect(x,y-size,width,2*size);
        if(fitText || (config.language!=Language::English && text.size()>=4)){
            RectF bounds;
            g.MeasureString(text.c_str(),int(text.size()),font,PointF(0,0),&fmt,&bounds);
            if(bounds.Width>width){
                const float fit=std::max(.78f,width/bounds.Width);
                Font smaller(family,size*fit,FontStyleRegular,UnitPixel);
                if(smaller.GetLastStatus()==Ok){
                    g.DrawString(text.c_str(),int(text.size()),&smaller,rect,&fmt,&brush);
                    return;
                }
            }
        }
        g.DrawString(text.c_str(),int(text.size()),font,rect,&fmt,&brush);
    }
    void polygon(std::initializer_list<PointF> pts,Color c){
        SolidBrush fill(c);g.FillPolygon(&fill,pts.begin(),int(pts.size()));
    }
    void digit(wchar_t ch,float x,float y,float scale){
        static constexpr unsigned masks[]{63,6,91,79,102,109,125,7,127,111};
        unsigned on=(ch>=L'0'&&ch<=L'9')?masks[ch-L'0']:ch==L'-'?64:0;
        auto saved=g.Save();
        g.TranslateTransform(x,y);g.ScaleTransform(scale,scale);
        auto color=[&](int index){return (on&(1u<<index))?hot:faded(hot,27);};
        polygon({{5,2},{7,0},{51,0},{53,2},{47,8},{11,8}},color(0));
        polygon({{56,5},{58,7},{58,47},{54,51},{50,47},{50,11}},color(1));
        polygon({{54,55},{58,59},{58,99},{56,101},{50,95},{50,59}},color(2));
        polygon({{5,104},{11,98},{47,98},{53,104},{51,106},{7,106}},color(3));
        polygon({{2,101},{0,99},{0,59},{4,55},{8,59},{8,95}},color(4));
        polygon({{0,7},{2,5},{8,11},{8,47},{4,51},{0,47}},color(5));
        polygon({{6,53},{10,49},{48,49},{52,53},{48,57},{10,57}},color(6));
        g.Restore(saved);
    }
    void systemInfo(){
        const auto& info=model.sample.info;
        const auto* mono=L"Consolas";
        // A small terminal-style window, drawn in the HUD's own primary color.
        for(int i=0;i<8;++i){
            float y=9+i*3.35f+(i>=4?1.5f:0);
            box(10,y,12,2.65f,hot);
            box(24,y,12,2.65f,hot);
        }
        label(L"hud@windows",44,15,100,14,hot,false,mono);
        label(info.architecture,137,15,41,11.5f,ice,true,mono);
        label(L"------------",44,30,91,11,line,false,mono);
        if(config.decorativeJapanese)label(L"端末情報",120,30,58,10.4f,line,true,L"Yu Gothic");
        stroke(9,39,179,39,faded(line,175));
        const auto count=info.rows.size();
        for(size_t i=0;i<std::min<size_t>(SystemSummary::visible,count);++i){
            auto& item=info.rows[(model.firstRow+i)%count];
            float y=rowsY+(i+.5f)*rowHeight;
            label(config.tr(item.key),10,y,28,11.4f,ice,false,mono,true);
            label(L":",36,y,8,11.5f,line,false,mono);
            label(item.value.empty()?L"—":item.value,46,y,133,12.4f,hot,false,mono,true);
        }
        // Two fixed rows of terminal swatches. Keep warning red exclusive to alerts.
        const Color ramp[]{line,hot,Color(255,188,93),Color(255,221,159),mint,
                           Color(101,211,197),ice,Color(104,170,225),Color(217,232,242)};
        for(int i=0;i<9;++i){
            box(10+i*18.8f,146,17.4f,5,faded(ramp[i],130));
            box(10+i*18.8f,152,17.4f,5,ramp[i]);
        }
    }
    void weatherIcon(int code,float x,float y){
        auto saved=g.Save();
        g.TranslateTransform(x,y);
        Pen pen(hot,1.28f);
        pen.SetLineJoin(LineJoinRound);
        pen.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
        if(code<0){
            stroke(-3,0,3,0,hot,1.2f);
        }else if(code<=1){
            g.DrawEllipse(&pen,-3.4f,-3.4f,6.8f,6.8f);
            for(int i=0;i<8;i++){
                float angle=i*.78539816f,dx=std::cos(angle),dy=std::sin(angle);
                g.DrawLine(&pen,5.2f*dx,5.2f*dy,7.f*dx,7.f*dy);
            }
        }else if(code==45||code==48){
            for(int i=-1;i<=1;i++)g.DrawLine(&pen,i?-6.f:-4.f,i*3.2f,i?4.f:6.f,i*3.2f);
        }else{
            const bool wet=code>=50;
            if(!wet)g.TranslateTransform(0,2.f);
            if(code==2){
                g.DrawArc(&pen,.8f,-8.1f,6.f,6.f,204.f,185.f);
                stroke(4,-10,4,-9,hot);
                stroke(7,-8,8,-9,hot);
            }
            GraphicsPath cloud;
            cloud.AddBezier(-4.f,1.f,-9.f,1.f,-9.f,-5.f,-4.f,-5.f);
            cloud.AddBezier(-4.f,-5.f,-3.f,-9.6f,3.4f,-9.f,4.f,-5.f);
            cloud.AddBezier(4.f,-5.f,9.f,-5.f,9.f,1.f,4.f,1.f);
            cloud.CloseFigure();
            g.DrawPath(&pen,&cloud);
            if(code>=95){
                polygon({{0,2},{3,2},{1,4},{3,4},{-2,8},{0,5},{-2,5}},hot);
            }else if((code>=71&&code<=77)||code==85||code==86){
                for(float u:{-4.f,0.f,4.f}){
                    stroke(u-1.2f,4.5f,u+1.2f,4.5f,ice);
                    stroke(u,3.2f,u,5.8f,ice);
                }
            }else if(wet){
                for(float u:{-3.f,1.f,5.f})stroke(u,3.f,u-1.5f,code<=57?5.f:6.6f,ice,1.3f);
            }
        }
        g.Restore(saved);
    }
    void weeklyForecast(){
        const auto& sample=model.sample;
        const auto* mono=L"Consolas";
        polygon({{7,7},{83,7},{76,25},{7,25}},line);
        bool dark=GetRValue(config.color)*3+GetGValue(config.color)*6+GetBValue(config.color)<850;
        auto title=wstring(config.tr(sample.cachedWeek?L"CACHED":L"7-DAY"))+(config.fahrenheit?L" °F":L" °C");
        label(title,11,16,64,11.4f,dark?Color(245,245,245):Color(23,9,2),false,L"Bahnschrift",true);
        label(config.place.name,84,16,95,12.6f,ice,true,L"Segoe UI",true);
        for(size_t i=0;i<sample.week.size()&&i<7;++i){
            auto& day=sample.week[i];
            wchar_t weekday[32]{};
            if(!GetDateFormatEx(config.locale().code,0,&day.date,L"ddd",weekday,32,nullptr))
                GetDateFormatEx(L"en-US",0,&day.date,L"ddd",weekday,32,nullptr);
            CharUpperBuffW(weekday,DWORD(wcslen(weekday)));
            float y=39+18.f*i;
            if(i)stroke(10,y-9,178,y-9,faded(line,60),.65f);
            label(weekday,10,y,32,11.8f,hot,false,mono,true);
            weatherIcon(day.code,52,y);
            label(format(L"%d°",config.degrees(day.high)),62,y,32,12.8f,hot,true,mono,true);
            label(L"/",98,y,9,11.2f,faded(hot,190),false,mono);
            label(format(L"%d°",config.degrees(day.low)),106,y,31,12.8f,hot,true,mono,true);
            auto rain=day.rain<0?L"—":format(L"%d%%",day.rain);
            label(rain,144,y,35,12.3f,ice,true,mono);
        }
    }
    void flightGrid(){
        const auto& grid=model.air;
        const auto& planes=grid.feed.planes;
        const auto* mono=L"Consolas";
        polygon({{7,7},{91,7},{83,25},{7,25}},line);
        bool dark=GetRValue(config.color)*3+GetGValue(config.color)*6+GetBValue(config.color)<850;
        label(config.tr(L"AIR TRAFFIC"),11,16,71,11.5f,dark?Color(245,245,245):Color(23,9,2),false,L"Bahnschrift",true);
        label(config.aircraftPlace.name,91,16,89,12.6f,ice,true,L"Segoe UI",true);
        constexpr float cx=94,cy=84,extent=48;
        for(int i=-4;i<=4;i++){
            Color guide=faded(ice,i?55:129);
            float offset=i*19.2f;
            stroke(cx+offset,30,cx+offset,137,guide,.7f);
            if(std::abs(i)<=2)stroke(8,cy+offset,180,cy+offset,guide,.7f);
        }
        Pen ring(faded(ice,100),.7f);
        for(float r:{19.2f,38.4f}){
            g.DrawEllipse(&ring,cx-r,cy-r,2*r,2*r);
            ring.SetDashStyle(DashStyleDash);
        }
        label(config.tr(L"N"),9,36,15,10,ice,false,mono);
        stroke(12,43,12,55,ice);stroke(9,46,12,42,ice);stroke(12,42,15,46,ice);
        polygon({{cx,cy-4},{cx+4,cy},{cx,cy+4},{cx-4,cy}},mint);
        polygon({{cx,cy-2},{cx+2,cy},{cx,cy+2},{cx-2,cy}},Color(20,43,38));
        stroke(8,140,180,140,faded(line,185));
        auto status=grid.status(GetTickCount64());
        int range=FlightGrid::radius;
        // Fit busy areas to the smallest range that still includes every marker.
        if(!status && !planes.empty()){
            for(int r:{2,5,10,15,20})if(planes.back().miles<=r){range=r;break;}
        }
        label(format(L"%d %ls",range,config.tr(L"MI")),132,36,47,10,ice,true,mono,true);
        if(status||planes.empty()){
            label(config.tr(status?status:L"No aircraft reported"),10,152,168,11.7f,ice,false,L"Segoe UI",true);
            return;
        }
        label(format(L"%02d:%02d",grid.stamp.wHour,grid.stamp.wMinute),137,130,42,10.4f,mint,true,mono);
        const size_t selected=grid.index%planes.size();
        std::array<PointF,FlightGrid::limit> points;
        for(size_t i=0;i<planes.size();++i){
            constexpr double radians=3.14159265358979323846/180;
            const float radius=float(planes[i].miles/range*extent);
            points[i]={cx+radius*float(std::sin(planes[i].bearing*radians)),
                       cy-radius*float(std::cos(planes[i].bearing*radians))};
        }
        auto marker=[&](size_t i,bool active){
            const auto& flight=planes[i];
            float nearest=1000;
            for(size_t j=0;j<planes.size();++j)if(i!=j){
                float dx=points[i].X-points[j].X,dy=points[i].Y-points[j].Y;
                nearest=std::min(nearest,dx*dx+dy*dy);
            }
            auto saved=g.Save();
            g.TranslateTransform(points[i].X,points[i].Y);
            Color tint=active?ice:hot;
            if(active){
                SolidBrush shade(Color(192,12,22,30));
                g.FillEllipse(&shade,-8.f,-8.f,16.f,16.f);
                Pen outline(ice,1.1f);
                g.DrawEllipse(&outline,-8.f,-8.f,16.f,16.f);
            }
            // Keep reported positions fixed even in a tight airport cluster.
            if(!active && nearest<13*13)g.ScaleTransform(.7f,.7f);
            if(flight.track<0 || (!active && nearest<6*6)){
                SolidBrush dot(tint);
                g.FillEllipse(&dot,-2.7f,-2.7f,5.4f,5.4f);
            }else{
                g.RotateTransform(float(flight.track));
                if(nearest>14*14){
                    stroke(0,6.3f,0,9,faded(tint,167),1.1f);
                    stroke(0,10,0,12,faded(tint,115));
                }
                polygon({{0,-6.3f},{1,-5},{1,-2.1f},{5.6f,.8f},{5.6f,2},{1,1},{.7f,4},
                         {2.4f,5.1f},{2.4f,6},{0,5.5f},{-2.4f,6},{-2.4f,5.1f},{-.7f,4},
                         {-1,1},{-5.6f,2},{-5.6f,.8f},{-1,-2.1f},{-1,-5}},tint);
            }
            g.Restore(saved);
        };
        auto clip=g.Save();
        g.SetClip(RectF(6,27,176,112));
        for(size_t i=0;i<planes.size();i++)if(i!=selected)marker(i,false);
        const auto& current=planes[selected];
        marker(selected,true);
        g.Restore(clip);
        polygon({{9,148},{14,152},{9,156}},ice);
        label(format(L"%02u/%02u",unsigned(selected+1),unsigned(planes.size())),17,152,39,11.4f,ice,false,mono);
        label(current.call,60,152,61,13.2f,ice,false,mono,true);
        label(format(L"%.1f %ls",current.miles,config.tr(L"MI")),122,152,57,12.6f,ice,true,mono,true);
    }
    void mainReading(const Reading& r,bool weather){
        auto saved=g.Save();
        g.TranslateTransform(float(l.mainLeft()),float(instrumentY));
        auto edge=faded(line,210);
        Pen outline(edge,1);
        g.DrawRectangle(&outline,.5f,.5f,187.f,164.f);
        for(float x:{0.f,188.f})for(float y:{0.f,165.f}){
            stroke(x,y,x+(x?-14:14),y,hot,3);
            stroke(x,y,x,y+(y?-14:14),hot,3);
        }
        for(float x:{0.f,188.f})stroke(x-5,82,x+5,82,line,1.4);
        for(float y:{0.f,165.f})stroke(94,y-3,94,y+3,line,1.4);
        if(l.focus==SystemInfo){
            systemInfo();g.Restore(saved);return;
        }
        if(l.focus==Weekly){
            weeklyForecast();g.Restore(saved);return;
        }
        if(l.focus==Aircraft){
            flightGrid();g.Restore(saved);return;
        }
        polygon({{7,7},{98,7},{90,25},{7,25}},line);
        bool dark=GetRValue(config.color)*3+GetGValue(config.color)*6+GetBValue(config.color)<850;
        label(r.title,12,16,79,11.7f,dark?Color(245,245,245):Color(23,9,2));
        if(weather){
            label(config.place.name,8,35,172,12.5f,ice,true,L"Segoe UI");
            label(config.tr(L"WX"),104,16,74,12,line,true,L"Consolas");
        }else if(!r.volumeName.empty())label(r.volumeName,100,16,79,11,r.lowSpace()?red:ice,true,L"Segoe UI");
        else label(r.decoration,100,16,79,11,line,true,L"Yu Gothic");
        wstring data=r.digits;
        int digits=int(data.size())-int(data.find(L'.')!=wstring::npos);
        if(digits==1){data.insert(data.begin(),L' ');digits++;}
        float scale=std::min(weather?.69f:.76f,111.f/(digits*70-12));
        float center=r.unit.empty()?94.f:69.f;
        float left=center-scale*(digits*70-12)*.5f,top=(weather?88.f:82.f)-53*scale;
        for(auto ch:data){
            if(ch==L'.')box(left-10*scale,top+97*scale,8*scale,8*scale,hot);
            else {digit(ch,left,top,scale);left+=70*scale;}
        }
        if(r.percent){
            Pen sign(hot,3.3f);
            g.DrawEllipse(&sign,134,83,12,12);g.DrawEllipse(&sign,152,108,12,12);
            stroke(135,120,164,81,hot,3.3f);
        }else label(r.unit,128,111,50,weather?24:15,hot,true);
        stroke(8,137,180,137,faded(line,190));
        label(r.detail,9,150,67,10.5f,line);
        label(r.note,76,150,103,r.note.size()>15?10.5f:12.5f,hot,true);
        g.Restore(saved);
    }
    void meter(){
        auto& r=model.sample[l.meter];
        auto saved=g.Save();
        if(l.bands)g.TranslateTransform(0,221);
        label(config.tr(L"SYSTEM STATUS"),14,19,110,13,line);
        if(!r.volumeName.empty())label(r.volumeName,126,18,78,11,r.lowSpace()?red:ice,false,L"Segoe UI");
        else if(config.decorativeJapanese)label(L"システム監視",126,18,82,11,line,false,L"Yu Gothic");
        for(float x:{208.f,215.f,222.f})polygon({{x,24},{x+6,13},{x+10,13},{x+4,24}},line);
        label(r.shortName+L" "+r.digits+L"%",233,19,73,13,hot,true);
        for(int k=0;k<36;k++)box(14+8.11f*k,32,6.65f,14,k<int(std::round(r.value*.36))?hot:faded(line,50));
        for(int k=0;k<=4;k++)stroke(14+k*73,48,14+k*73,51,line);
        g.Restore(saved);
    }
    void trace(){
        auto saved=g.Save();
        if(l.bands)g.TranslateTransform(0,-221);
        auto& r=model.sample[l.graph];
        auto& series=model.history[l.graph];
        for(float y:{234.f,252.f,270.f})stroke(14,y,306,y,faded(ice,60),.7f);
        for(float x:{17.f,88.f,160.f,232.f,303.f}){
            stroke(x,232,x,272,faded(ice,60),.7f);stroke(x-4,252,x+4,252,ice);stroke(x,248,x,256,ice);
        }
        label(r.shortName+config.tr(L" / 30s"),20,242,68,11,ice,false,L"Consolas");
        label(r.digits+L" "+r.unit,20,262,67,11,hot,false,L"Consolas");
        if(!series.empty()){
            double max=r.percent?100:std::max(1.,*std::max_element(series.begin(),series.end())*1.15);
            float px=0,py=0;
            for(size_t k=0;k<series.size();k++){
                float x=303.f-215.f*(series.size()-1-k)/29.f;
                float y=269.f-float(34.*std::clamp(series[k]/max,0.,1.));
                if(k)stroke(px,py,x,y,hot,1.55f);
                px=x;py=y;
            }
            SolidBrush dot(hot);g.FillEllipse(&dot,px-2.5f,py-2.5f,5.f,5.f);
        }
        g.Restore(saved);
    }
    void trackText(const wstring& text,int top,int right,float size,Color color){
        constexpr int left=77,height=16;
        const bool cjk=std::any_of(text.begin(),text.end(),[](wchar_t ch){return ch>=0x3000 && ch<=0xD7FF;});
        const auto* family=cjk?(config.language==Language::English?L"Yu Gothic UI":config.locale().font):L"Bahnschrift";
        Font font(family,size,FontStyleRegular,UnitPixel);
        StringFormat fmt(StringFormat::GenericTypographic());
        fmt.SetFormatFlags(StringFormatFlagsNoWrap);
        RectF bounds;
        g.MeasureString(text.c_str(),int(text.size()),&font,PointF(0,0),&fmt,&bounds);
        if(!config.animate||bounds.Width<=right-left||font.GetLastStatus()!=Ok){
            auto clip=g.Save();
            g.SetClip(RectF(left,float(top),float(right-left),height));
            label(text,left,top+height/2,right-left,size,color,false,family);
            g.Restore(clip);
            return;
        }
        // Rasterize the long line once per sample. The marquee timer only
        // moves an existing strip of pixels, without redrawing the HUD.
        auto px=[&](int n){return MulDiv(n,surface.size,320);};
        int y=top-(l.bands?221:0);
        RECT rect{px(left),px(y),px(right),px(y+height)};
        int stride=px(int(std::ceil(bounds.Width))+26),h=rect.bottom-rect.top;
        Surface::Marquee row{rect,stride,vector<uint32_t>(stride*h)};
        {
            Bitmap bitmap(stride,h,stride*4,PixelFormat32bppPARGB,reinterpret_cast<BYTE*>(row.ink.data()));
            Graphics lineGraphics(&bitmap);
            lineGraphics.SetPageUnit(UnitPixel);
            lineGraphics.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
            lineGraphics.ScaleTransform(surface.size/320.f,surface.size/320.f);
            fmt.SetLineAlignment(StringAlignmentCenter);
            RectF area(0,0,bounds.Width+12,height);
            SolidBrush shadow(Color(190,0,0,0)),brush(color);
            for(auto p:{PointF(-1,0),PointF(1,0),PointF(0,-1),PointF(0,1)}){
                auto offset=area;offset.Offset(p.X,p.Y);
                lineGraphics.DrawString(text.c_str(),int(text.size()),&font,offset,&fmt,&shadow);
            }
            lineGraphics.DrawString(text.c_str(),int(text.size()),&font,area,&fmt,&brush);
        }
        surface.titles.push_back(std::move(row));
    }
    void player(){
        const auto& song=model.sample.song;
        auto saved=g.Save();
        if(l.bands)g.TranslateTransform(0,-221);
        for(float y:{231.f,273.f})stroke(14,y,306,y,faded(ice,100),.7f);
        stroke(69,235,69,269,faded(ice,105),.8f);
        // Twelve recent output peaks, oldest at left. No synthesized spectrum.
        if(song.peak>=0){
            for(unsigned k=0;k<12;++k){
                const int i=int(model.levels.size())-12+int(k);
                int high=i<0?0:int(std::round(std::sqrt(std::max(0.f,model.levels[i]))*8));
                for(int j=0;j<8;++j){
                    Color tint=j>=high?faded(line,44):j==high-1?mint:hot;
                    box(15+k*4.1f,255-j*2.8f,3,1.8f,tint);
                }
            }
        }else{
            polygon({{35,237},{35,255},{49,246}},hot);
        }
        polygon({{15,261},{15,268},{20,264.5f}},mint);
        label(config.tr(L"PLAYING"),23,264,42,9.7f,mint,false,L"Bahnschrift",true);
        bool timed=song.position>=0 && song.duration>0;
        int right=timed?238:305;
        trackText(song.title,song.artist.empty()?242:233,right,13.2f,hot);
        if(!song.artist.empty())trackText(song.artist,249,right,11.3f,ice);
        if(timed){
            auto elapsed=playbackTime(song.position);
            if(elapsed.size()==5){
                float x=248;
                for(auto ch:elapsed){
                    if(ch==L':'){box(x,241,2.2f,2.2f,hot);box(x,248,2.2f,2.2f,hot);x+=6;}
                    else{digit(ch,x,236,.167f);x+=13;}
                }
            }else label(elapsed,240,246,65,14.3f,hot,true,L"Consolas",true);
            label(playbackTime(song.duration),242,262,62,11.2f,ice,true,L"Consolas");
            auto x=77+159*float(std::clamp(song.position/song.duration,0.,1.));
            stroke(77,268,236,268,faded(ice,100),1.4f);
            stroke(77,268,x,268,hot,1.5f);
            box(x-1,266,3,4,mint);
        }
        g.Restore(saved);
    }
    void launches(){
        const auto& launch=model.strip;
        auto saved=g.Save();
        if(l.bands)g.TranslateTransform(0,-221);
        const auto accent=launch.urgent?red:hot;
        const auto secondary=launch.urgent?red:ice;
        if(launch.urgent){
            // Striped rails and a word label keep the alert legible without flashing.
            for(float x:{14.f,299.f}){
                for(int i=0;i<5;++i){
                    float y=231+8*i;
                    polygon({{x,y+5},{x+7,y},{x+7,y+4},{x,y+9}},red);
                }
            }
            for(float y:{231.f,273.f}){
                stroke(14,y,104,y,red,1.4f);
                stroke(216,y,306,y,red,1.4f);
            }
        }else{
            for(float y:{231.f,273.f})stroke(14,y,306,y,faded(ice,100),.7f);
            for(float y:{236.f,252.f,268.f})stroke(14,y,19,y,ice,1.2f);
        }
        polygon({{24,233},{83,233},{79,245},{24,245}},accent);
        label(config.tr(launch.urgent?L"CAUTION":L"LAUNCH"),28,239,52,10.3f,Color(24,10,4));
        label(launch.provider,88,239,103,12.2f,accent);
        label(launch.countdown,192,239,104,13.4f,accent,true,L"Consolas");
        label(launch.description,24,253,launch.when.empty()?270:172,11.6f,accent);
        label(launch.when,198,253,98,11.5f,secondary,true,L"Consolas");
        label(launch.site,24,266,183,10.8f,secondary);
        label(launch.status,207,266,89,10.6f,launch.urgent?red:mint,true,L"Consolas");
        g.Restore(saved);
    }
    void draw(){
        if(l.meter!=Count)forReading(model.sample[l.meter]).meter();
        if(model.strip.visible())launches();
        else if(model.showSong&&model.sample.song.available())player();
        else if(l.graph!=Count)trace();
        if(l.focus!=Count)forReading(model.sample[l.focus]).mainReading(model.sample[l.focus],l.focus==Weather);
        else if(config.mask&~(bit(Clock)|bit(Uptime))) {
            auto message=config.tr(model.sample.weatherUnavailable?L"Forecast unavailable":L"WEATHER PENDING");
            label(config.wantsWeather()?config.place.name+L"  /  "+message:config.tr(L"AWAITING DATA"),14,152,292,13,line);
        }
        float x=l.flip?215.f:14.f;
        float y=60+21*int(4-l.side.size());
        for(auto id:l.side){
            auto& r=model.sample[id];
            auto p=forReading(r);
            label(r.sideTitle,x,y+2,92,11,p.line,false,r.volumeName.empty()?L"Bahnschrift":L"Segoe UI");
            label(r.sideValue,x,y+22,62,21,p.hot);
            label(r.sideUnit,x+60,y+26,31,11,p.hot,true,L"Consolas");
            stroke(x,y+35,x+91,y+35,faded(p.line,110));
            y+=42;
        }
        bool clock=config.on(Clock),up=config.on(Uptime);
        SYSTEMTIME local{};
        if(clock||up){
            GetLocalTime(&local);
            stroke(14,278,306,278,hot,1.6f);
            auto date=format(L"%04d-%02d-%02d",local.wYear,local.wMonth,local.wDay);
            label(l.held?config.tr(L"Ⅱ HOLD"):date,14,296,70,11,mint,false,L"Segoe UI");
        }
        if(clock){
            label(format(L"%02d:%02d:%02d",local.wHour,local.wMinute,local.wSecond),211,295,95,21,hot,true,L"Consolas");
        }
        if(up){
            auto mins=GetTickCount64()/60000;
            auto text=mins>=1440?format(config.tr(L"UP %llud %lluh"),mins/1440,mins/60%24):format(config.tr(L"UP %lluh %02llum"),mins/60,mins%60);
            label(text,85,296,clock?115:221,11,ice,true,L"Consolas");
        }
    }
};
}

void Surface::render(const Model& m,const Config& c,uint32_t* output){
    if(!output)output=pixels;
    if(!output)return;
    {
        Bitmap buffer(size,size,size*4,PixelFormat32bppPARGB,reinterpret_cast<BYTE*>(output));
        Graphics g(&buffer);
        g.SetPageUnit(UnitPixel);
        g.Clear(Color(0,0,0,0));
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
        g.ScaleTransform(size/320.f,size/320.f);
        titles.clear();scrollStart=m.songSince;
        Painter(g,*this,m,c).draw();
    }
    // A small separable alpha blur creates contrast only underneath lit strokes.
    const int rad=std::max(1,size/160), span=2*rad+1;
    for(int y=0;y<size;y++){
        int sum=0;
        for(int x=-rad;x<size;x++){
            if(x+rad<size)sum+=output[y*size+x+rad]>>24;
            if(x>rad)sum-=output[y*size+x-rad-1]>>24;
            if(x>=0)blur[y*size+x]=sum;
        }
    }
    for(int x=0;x<size;x++){
        int sum=0;
        for(int y=-rad;y<size;y++){
            if(y+rad<size)sum+=blur[(y+rad)*size+x];
            if(y>rad)sum-=blur[(y-rad-1)*size+x];
            if(y<0)continue;
            auto& pixel=output[y*size+x];
            unsigned alpha=pixel>>24;
            unsigned shadow=std::min(211,2*sum/(span*span));
            pixel+=((255-alpha)*shadow/255)<<24;
        }
    }
    scrollTitles(GetTickCount64(),output);
}

bool Surface::scrollTitles(Tick now,uint32_t* output){
    if(titles.empty()||!pixels)return false;
    const Tick advance=now>scrollStart+1400?(now-scrollStart-1400)*18*size/320000:0;
    if(!output && advance==scrollOffset)return false;
    if(!output)output=pixels;
    scrollOffset=advance;
    for(auto& row:titles){
        const auto& r=row.area;
        const int dx=int(advance%row.stride);
        const int width=r.right-r.left;
        const int line=std::min(width,row.stride-dx);
        for(int y=r.top;y<r.bottom;++y){
            auto src=row.ink.data()+(y-r.top)*row.stride;
            auto dst=output+y*size+r.left;
            std::copy_n(src+dx,line,dst);
            if(line<width)std::copy_n(src,width-line,dst+line);
        }
    }
    return true;
}

// Render once per sample. Split on the gaps between instruments so each
// number, label and unit reaches the screen together, even after a swap.
vector<Surface::Part> Surface::changes(const Layout& l,const vector<uint32_t>& frame) const {
    vector<Part> parts;
    if(!pixels || frame.size()!=size_t(size)*size)return parts;
    auto px=[&](int value){return MulDiv(value,size,320);};
    auto add=[&](unsigned delay,int left,int top,int right,int bottom){
        RECT r{px(left),px(top),px(right),px(bottom)};
        for(int y=r.top;y<r.bottom;++y){
            auto start=y*size+r.left;
            if(!std::equal(pixels+start,pixels+y*size+r.right,frame.data()+start)){
                parts.push_back({delay,r});
                break;
            }
        }
    };
    add(0,0,275,320,320); // Clock and uptime
    add(l.bands?535:305,0,0,320,53);
    add(l.bands?305:535,0,229,320,275);
    const int split=l.flip?211:109;
    add(115,l.side.empty()||l.flip?0:split,53,l.side.empty()||!l.flip?320:split,229);
    constexpr unsigned sideTimes[]{205,425,655,785};
    const int count=int(l.side.size());
    int top=53;
    for(int i=0;i<count;i++){
        int bottom=i+1==count?229:97+21*(4-count)+42*i;
        add(sideTimes[i],l.flip?split:0,top,l.flip?320:split,bottom);
        top=bottom;
    }
    std::sort(parts.begin(),parts.end(),[](const Part& a,const Part& b){return a.delayMs<b.delayMs;});
    return parts;
}
void Surface::reveal(const Part& part,const vector<uint32_t>& frame){
    auto& r=part.area;
    for(int y=r.top;y<r.bottom;++y){
        auto start=y*size+r.left;
        std::copy_n(frame.data()+start,r.right-r.left,pixels+start);
    }
}

void Surface::scrollRows(const Layout& layout,const vector<uint32_t>& before,
                         const vector<uint32_t>& after,double progress){
    if(!pixels || before.size()!=size_t(size)*size || after.size()!=before.size())return;
    const auto px=[&](int x){return MulDiv(x,size,320);};
    const int left=px(layout.mainLeft()+7),width=px(layout.mainLeft()+181)-left;
    const int top=px(instrumentY+rowsY);
    const int bottom=px(instrumentY+rowsY+SystemSummary::visible*rowHeight);
    const int step=px(rowHeight);
    double t=std::clamp(progress,0.,1.);
    const int shift=int(std::round(step*t*t*(3-2*t)));
    for(int y=top;y<bottom;++y){
        const bool entering=y+shift>=bottom;
        const bool settled=shift==step;
        const int source=settled?y:y+shift-(entering?step:0);
        const auto& frame=settled||entering?after:before;
        std::copy_n(frame.data()+source*size+left,width,pixels+y*size+left);
    }
}
}
