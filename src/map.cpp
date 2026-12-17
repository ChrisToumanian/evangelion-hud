#include "hud.hpp"
#include <cstring>
#include <objidl.h>
#include <gdiplus.h>

namespace hud {
namespace {
using namespace Gdiplus;
constexpr double rad=3.14159265358979323846/180,earth=3958.76;
constexpr int step=3,cols=360/step,rows=180/step,unit=4096,edge=step*unit;

struct Reader {
    const BYTE *p,*end;
    size_t left() const {return size_t(end-p);}
    unsigned word(){
        unsigned value=p[0]+256u*p[1];
        p+=2;
        return value;
    }
    bool delta(int& value){
        if(!left() || (p[0]>=128 && left()<2))return false;
        unsigned n=*p++;
        if(n&128)n=(n&127)+128u*(*p++);
        value+=n&1?-int(n/2)-1:int(n/2);
        return value>=0 && value<=edge;
    }
};

// Tile offsets are relative to the end of the index, all little-endian.
// Each tile stores two lengths, two sets of delta-coded rings, then cities.
struct Atlas {
    const BYTE* index=nullptr;
    const BYTE* data=nullptr;
    size_t size=0;
    Atlas(){
        auto module=GetModuleHandleW(nullptr);
        auto resource=FindResourceW(module,MAKEINTRESOURCEW(3),RT_RCDATA);
        if(!resource)return;
        constexpr size_t header=4+4*(rows*cols+1);
        auto bytes=SizeofResource(module,resource);
        auto base=static_cast<const BYTE*>(LockResource(LoadResource(module,resource)));
        if(!base || bytes<header || std::memcmp(base,"HUD1",4))return;
        index=base+4;data=base+header;size=bytes-header;
    }
    Reader tile(int id) const {
        uint32_t bounds[2];
        std::memcpy(bounds,index+4*id,sizeof(bounds));
        if(bounds[0]>bounds[1] || bounds[1]>size)return {data,data};
        return {data+bounds[0],data+bounds[1]};
    }
};

// Azimuthal equidistant. All bearings and great-circle distances from
// the observer use the same north-up scale as the flight markers.
struct Projection {
    double sl,cl,lon,scale;
    PointF operator()(double latitude,double longitude) const {
        double phi=latitude*rad,dl=(longitude-lon)*rad;
        double s=std::sin(phi),c=std::cos(phi),z=c*std::cos(dl);
        double east=c*std::sin(dl),north=cl*s-sl*z;
        double len=std::sqrt(east*east+north*north);
        double f=len>1e-12?scale*std::atan2(len,sl*s+cl*z)/len:scale;
        return {float(f*east),float(-f*north)};
    }
};

struct Vertex {
    int x,y;
    bool cut(const Vertex& b) const {
        return (x==b.x && (x==0 || x==edge)) || (y==b.y && (y==0 || y==edge));
    }
};

struct Coast {
    GraphicsPath land,lines;
    vector<PointF> points;
    bool add(Reader r,const Projection& project,int south,int west){
        while(r.left()){
            if(r.left()<2)return false;
            unsigned n=r.word();
            if(n<3 || n>r.left()/2)return false;
            points.clear();
            Vertex prev{},first{};
            for(unsigned i=0;i<n;++i){
                Vertex v=prev;
                if(!r.delta(v.x) || !r.delta(v.y))return false;
                auto point=project(south+double(v.y)/unit,west+double(v.x)/unit);
                if(!i){first=v;lines.StartFigure();}
                else if(prev.cut(v))lines.StartFigure();
                else lines.AddLine(points.back(),point);
                points.push_back(point);
                prev=v;
            }
            if(!prev.cut(first))lines.AddLine(points.back(),points.front());
            land.AddPolygon(points.data(),int(n));
        }
        return true;
    }
};

void collect(Reader r,const Projection& project,int south,int west,int halfWidth,int halfHeight,vector<MapLayer::City>& cities){
    // Records are already in descending priority within each tile.
    constexpr size_t limit=48;
    while(r.left()>=6){
        int x=r.word(),y=r.word();
        unsigned rank=*r.p++,len=*r.p++;
        if(len>r.left() || (cities.size()>=limit && rank<=cities.back().rank))break;
        auto name=reinterpret_cast<const char*>(r.p);
        r.p+=len;
        auto pos=project(south+double(y)/unit,west+double(x)/unit);
        if(std::abs(pos.X)>halfWidth-3 || std::abs(pos.Y)>halfHeight-2)continue;
        wchar_t text[80];
        int count=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,name,len,text,80);
        if(count<=0)continue;
        auto where=std::upper_bound(cities.begin(),cities.end(),rank,
                                   [](unsigned a,const auto& b){return a>b.rank;});
        cities.insert(where,{pos.X,pos.Y,rank,wstring(text,count)});
        if(cities.size()>limit)cities.pop_back();
    }
}
}

// The orbit feed gives slant range, not distance along the surface.
// Resolve the line of sight into radial and horizontal components.
double Satellite::groundMiles() const {
    double angle=elevation*rad;
    return earth*std::atan2(miles*std::cos(angle),earth+miles*std::sin(angle));
}

bool MapLayer::prepare(const Place& place,int miles,int cell,bool satellite,int extraWidth){
    using namespace Gdiplus;
    static const Atlas atlas;
    if(!atlas.data || !place.valid() || miles<1 || cell<1)return false;
    // The larger viewport keeps the same geographic range and aspect
    // ratio around the observer, including the extra area at each side.
    const int extraHalf=extraWidth>=320?88:0;
    const int extent=(satellite?43:48)+extraHalf,halfHeight=(satellite?47:54)+extraHalf;
    const int halfWidth=86+extraWidth/2;
    const int resolution=std::min(cell,960);
    const int w=std::max(1,MulDiv(2*halfWidth,resolution,320)),h=std::max(1,MulDiv(halfHeight*2,resolution,320));
    if(width==w && height==h && lat==place.lat && lon==place.lon && range==miles)return true;
    range=0;cities.clear();
    double phi=place.lat*rad;
    Projection project{std::sin(phi),std::cos(phi),place.lon,earth*extent/miles};
    // Reject tiles outside the enclosing circle, allowing for half a tile
    // diagonal. The spherical test wraps naturally at the international date line.
    double angle=std::hypot(double(halfWidth),double(halfHeight))/project.scale + step*.71*rad;
    double bound=std::cos(std::min(angle,175*rad));
    double dx[cols];
    for(int col=0;col<cols;++col)dx[col]=std::cos(((col+.5)*step-180-place.lon)*rad);
    Coast coast;
    for(int row=0;row<rows;++row){
        int south=row*step-90;
        double latCenter=(south+step*.5)*rad;
        if(std::abs(phi-latCenter)>angle)continue;
        double a=project.sl*std::sin(latCenter),b=project.cl*std::cos(latCenter);
        for(int col=0;col<cols;++col){
            if(a+b*dx[col]<bound)continue;
            auto r=atlas.tile(row*cols+col);
            if(r.left()<4)continue;
            unsigned fine=r.word(),coarse=r.word();
            if(fine+coarse>r.left())return false;
            auto mid=r.p+fine,end=mid+coarse;
            int west=col*step-180;
            if(!coast.add(miles<240?Reader{r.p,mid}:Reader{mid,end},project,south,west))return false;
            collect({end,r.end},project,south,west,halfWidth,halfHeight,cities);
        }
    }

    // Build only the patch under the plot. Cover water first, then clear
    // land using a single even-odd path so adjacent tiles share clean edges.
    pixels.resize(w*h);
    Bitmap image(w,h,w*4,PixelFormat32bppPARGB,reinterpret_cast<BYTE*>(pixels.data()));
    Graphics canvas(&image);
    canvas.SetPageUnit(UnitPixel);
    canvas.Clear(Color(54,25,108,156));
    canvas.TranslateTransform(w*.5f,h*.5f);
    canvas.ScaleTransform(w/(2.f*halfWidth),h/(2.f*halfHeight));
    if(coast.land.GetPointCount()){
        canvas.SetCompositingMode(CompositingModeSourceCopy);
        SolidBrush clear(Color(0,0,0,0));
        canvas.FillPath(&clear,&coast.land);
        canvas.SetCompositingMode(CompositingModeSourceOver);
    }
    if(coast.lines.GetPointCount()){
        canvas.SetSmoothingMode(SmoothingModeAntiAlias);
        Pen coastline(Color(165,104,199,233),.85f);
        coastline.SetLineJoin(LineJoinRound);
        canvas.DrawPath(&coastline,&coast.lines);
    }
    // Soften coastlines under the compass, scale and snapshot time without
    // adding opaque boxes. This runs only when the cached map is rebuilt.
    canvas.Flush(FlushIntentionSync);
    for(int y=0;y<h;++y)for(int x=0;x<w;++x){
        float u=x*(2.f*halfWidth)/w,v=y*(halfHeight*2.f)/h;
        float gap=std::min(std::max(u-10,v-26),std::max(134+extraWidth-u,std::min(v,halfHeight*2.f-v)-12));
        if(gap>=5)continue;
        auto& px=pixels[y*w+x];
        unsigned factor=unsigned(64+192*std::max(0.f,gap)/5);
        px=((((px&0xff00ff)*factor)>>8)&0xff00ff)|((((px>>8)&0xff00ff)*factor)&0xff00ff00);
    }
    width=w;height=h;lat=place.lat;lon=place.lon;range=miles;
    return true;
}
} // namespace hud
