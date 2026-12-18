#pragma once
#include "hud.hpp"

namespace hud {
// Map layers, OS icons and sky charts have independent native palettes.
// Preserve coverage for premultiplied desktop pixels and keep warning red
// distinct from amber. Index by peak intensity to retain fine vector lines.
inline void phosphor(uint32_t* pixels,size_t count,COLORREF primary,uint32_t background=0,bool map=false){
    const unsigned r=GetRValue(primary),g=GetGValue(primary),b=GetBValue(primary);
    const unsigned peak=std::max({r,g,b,1u});
    uint32_t ramp[256],alarm[256];
    for(unsigned i=0;i<256;i++){
        ramp[i]=((i*r/peak)<<16)|((i*g/peak)<<8)|(i*b/peak);
        alarm[i]=((i*207/255)<<16)|((i*120/255)<<8)|(i*105/255);
    }
    for(auto end=pixels+count;pixels!=end;++pixels){
        auto p=*pixels,rgb=p&0xffffff;
        // The large map is composed in RGB. Recover coverage for the
        // transparent widget, or expose the wall canvas in unlit areas.
        if(!map && rgb==background)continue;
        unsigned x=rgb>>16,y=rgb>>8&255,z=rgb&255;
        unsigned level=std::max({x,y,z});
        if(map && level<25){*pixels=background;continue;}
        unsigned alpha=map?std::min(255u,level+level/3)<<24:p&0xff000000;
        *pixels=alpha|(x*2>y*5 && x>z*2 ? alarm[x]:ramp[level]);
    }
}
}
