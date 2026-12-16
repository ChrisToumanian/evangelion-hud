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
Color faded(Color c,BYTE opacity){return Color(opacity,c.GetR(),c.GetG(),c.GetB());}

struct Painter {
    Graphics& g;
    Color hot,line;
    const Model& model;
    const Config& config;
    const Layout& l;
    Painter(Graphics& graphics,const Model& m,const Config& c):g(graphics),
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
               bool right=false,const wchar_t* family=L"Bahnschrift"){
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
        if(config.language!=Language::English && text.size()>=4){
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
    void mainReading(const Reading& r,bool weather){
        auto saved=g.Save();
        g.TranslateTransform(l.side.empty()?66.f:l.flip?14.f:118.f,57);
        auto edge=faded(line,210);
        Pen outline(edge,1);
        g.DrawRectangle(&outline,.5f,.5f,187.f,164.f);
        for(float x:{0.f,188.f})for(float y:{0.f,165.f}){
            stroke(x,y,x+(x?-14:14),y,hot,3);
            stroke(x,y,x,y+(y?-14:14),hot,3);
        }
        for(float x:{0.f,188.f})stroke(x-5,82,x+5,82,line,1.4);
        for(float y:{0.f,165.f})stroke(94,y-3,94,y+3,line,1.4);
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
        else if(l.graph!=Count)trace();
        if(l.focus!=Count)forReading(model.sample[l.focus]).mainReading(model.sample[l.focus],l.focus==Weather);
        else if(config.mask&~(bit(Clock)|bit(Uptime))) {
            label(config.on(Weather)?config.place.name+L"  /  "+config.tr(L"WEATHER PENDING"):config.tr(L"AWAITING DATA"),14,152,292,13,line);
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
        if(clock||up){
            stroke(14,278,306,278,hot,1.6f);
            label(config.tr(l.held?L"Ⅱ HOLD":L"▶ AUTO"),14,296,70,11,mint,false,L"Segoe UI");
        }
        if(clock){
            SYSTEMTIME t{};GetLocalTime(&t);
            label(format(L"%02d:%02d:%02d",t.wHour,t.wMinute,t.wSecond),211,295,95,21,hot,true,L"Consolas");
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
        Painter(g,m,c).draw();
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
}
