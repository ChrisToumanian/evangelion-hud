    // Scope uses reverse-video keys and a single level of emphasis. Keep
    // traces, markers and telemetry tied to the samples already on screen.
    void scopeKey(const wstring& key,float x,float y,float w,float h,float size,Color color){
        if(key.empty() || w<5)return;
        box(x,y-h/2,w,h,color);
        int luminance=color.GetR()*3+color.GetG()*6+color.GetB();
        type(key,x+2,y,w-4,size,luminance>1050?ink(Skin::Dark):Color(255,255,255),Skin::Title,1);
    }
    void scopeRule(float x,float y,float w,float h,Color color){
        Pen pen(color,.95f);
        if(w>1 && h>1)g.DrawRectangle(&pen,x,y,w,h);
    }
    void scopeHeader(const wstring& title,const wstring& tag,Color tagColor){
        float w=172+moreX;
        float a=textWidth(title,12,L"Consolas")+5;
        float b=tag.empty()?0:textWidth(tag,11.7f,L"Consolas")+5;
        if(a+b>w)a=std::clamp(a,w*.5f,w*.72f);
        scopeKey(title,8,14,a,14,12,hot);
        if(!tag.empty()){
            b=std::min(b,w-a);
            scopeRule(8+a,7.4f,b-1,13.2f,hot);
            type(tag,10+a,14,b-5,11.7f,tagColor.GetValue()==ice.GetValue()?hot:tagColor,Skin::Digits,1);
        }
    }
    void scopeCard(float x,float y,float w,const Card& d,bool overlay){
        Color color=d.alert?red:hot;
        float h=overlay?28:33;
        if(overlay)box(x,y,w,h,faded(ink(Skin::Dark),200));
        float a=std::min(w,textWidth(d.title,10.7f,L"Consolas")+6);
        if(overlay){
            scopeplot::bracket(g,{x,y,w,h},color);
            type(d.title,x+3,y+7,w-6,10.5f,color,Skin::Digits);
        }else{
            scopeKey(d.title,x,y+6,a,12,10.7f,color);
            scopeRule(x+.5f,y+12,w-1,h-12,color);
        }
        float suffix=d.unit.empty()?0:std::min(w*.4f,textWidth(d.unit,11,L"Consolas")+4);
        float cy=y+(overlay?19.5f:22.5f);
        type(d.value,x+3,cy,w-suffix-6,overlay?14:16,color,Skin::Title);
        type(d.unit,x+w-suffix-3,cy,suffix,11,color,Skin::Digits,2);
        if(d.percent>=0 && !overlay){
            float len=float(std::clamp(d.percent,0.,100.)*.01);
            if(len>0)box(x,y+h-1,len*w,2,mint);
        }
    }
    void scopeReadout(const Reading& r,bool weather){
        auto unit=r.percent?L"%":r.unit;
        if(weather)type(config.place.name,8,37,171,13,ice,Skin::Body,2);
        const float numberWidth=unit.empty()?172:131;
        scopeplot::bracket(g,{8,48,172,65},hot);
        type(r.digits,8,81,numberWidth,63,hot,Skin::Title,1);
        type(unit,140,97,40,25,hot,Skin::Digits,1);
        if(r.percent){
            for(int i=0;i<=20;i++)box(9+8.45f*i,121,1,i%5?3:6,ice);
            box(9,117,169*float(std::clamp(r.value*.01,0.,1.)),3,mint);
        }
        float key=std::min(76.f,textWidth(r.detail,11,L"Consolas")+6);
        scopeKey(r.detail,8,146,key,15,11,hot);
        scopeRule(8+key,139,171-key,14,hot);
        type(r.note,12+key,146,163-key,12,hot,Skin::Digits,2);
        art(Skin::ReadoutArt,0,0,188,165);
    }
    void scopeMeter(const Reading& r,bool secondary){
        float x=l.left(),end=l.right(),start=x+98,w=end-start-58;
        auto color=r.lowSpace()?red:mint;
        scopeKey(secondary?r.title:config.tr(L"SYSTEM STATUS"),x,22,84,14,11,hot);
        scopeRule(x+.5f,29,83,14,hot);
        type(r.volumeName.empty()?r.shortName:r.volumeName,x+3,36,78,12,hot,Skin::Digits);
        float level=std::clamp(float(r.value*.01),0.f,1.f);
        float pos=start+w*level;
        scopeRule(start,21,w,14,hot);
        if(level>0){
            auto save=g.Save();
            g.SetClip(RectF(start,21,w*level,14),CombineModeIntersect);
            for(float a=start-10;a<pos;a+=6)stroke(a,35,a+11,21,hot,2.65f);
            g.Restore(save);
        }
        for(int j=0;j<=10;j++)box(start+w*j/10,36,1,j%5?3:6,hot);
        box(pos-1,18,2,20,color);
        stroke(start+w,28,end-49,28,hot);
        scopeplot::pointer(g,end-49,18,48,20,hot);
        type(r.digits+L"%",end-43,28,41,16,hot,Skin::Title,1);
    }
    void scopeTrace(Metric id){
        auto& r=model.sample[id];
        auto& values=model.history[id];
        float x=l.left(),end=l.right(),start=x+79,w=end-start-2;
        scopeKey(r.shortName+config.tr(L" / 30s"),x,241,69,13,11,hot);
        scopeplot::pointer(g,x,250,69,19,hot);
        type(r.digits+L" "+r.unit,x+7,259,60,14,hot,Skin::Title,1);
        double peak=r.percent?100:values.empty()?1:std::max(1.,*std::max_element(values.begin(),values.end())*1.08);
        scopeRule(start,234,w,36,hot);
        Pen grid(faded(hot,152),.8f);grid.SetDashStyle(DashStyleDot);
        g.DrawLine(&grid,start,252.f,start+w,252.f);
        for(int i=1;i<5;i++)g.DrawLine(&grid,start+i*w/5,234.f,start+i*w/5,270.f);
        float prev=0;
        for(int i=0;i<30;++i){
            int n=int(values.size())-30+i;
            if(n<0)continue;
            float px=start+2+i*(w-4)/29;
            float y=267-std::round(30*std::clamp(values[n]/peak,0.,1.));
            if(prev){
                stroke(px-(w-4)/29,prev,px,prev,hot,1.1f);
                stroke(px,prev,px,y,hot,1.1f);
            }
            if(i==29)box(px-2,y-2,4,4,mint);
            prev=y;
        }
    }
    void scopeClock(const wstring& title,const wstring& value,float x,float w,bool clock){
        float tw=std::min(w-5,textWidth(title,10.5f,L"Consolas")+8);
        scopeKey(title,x+3,241,tw,13,10.5f,hot);
        scopeRule(x+3,247.5f,w-6,23,hot);
        type(value,x+5,259,w-10,clock?19:14,hot,Skin::Digits,1);
    }
    // Place the selected label first. A packed airspace may leave room
    // for only the symbol. Never displace a plane to fit its text.
    void scopeFlights(const vector<Flight>& contacts,const vector<PointF>& points,size_t selected){
        vector<RectF> busy{{8,30,16,28},{131+moreX,30,49,15},{136+moreX,122+moreY,44,15},
                           {89+moreX/2,79+moreY/2,10,10}};
        if(l.widePlot && l.sideCount())mapLabels([&](int,RectF bounds,bool){busy.push_back(bounds);});
        for(auto pt:points)busy.emplace_back(pt.X-8,pt.Y-8,16,16);
        if(!contacts[selected].description(config,true).empty()){
            bool high=points[selected].Y>116+moreY;
            busy.emplace_back(high?23.f:9.f,high?29.f:123+moreY,moreX+(high?105.f:123.f),14);
        }
        for(size_t k=0;k<contacts.size();++k){
            size_t i=(selected+k)%contacts.size();
            auto& plane=contacts[i];
            if(plane.call.empty())continue;
            auto p=points[i];
            float w=std::clamp(float(plane.call.size()*5.6f+5),38.f,62.f);
            bool placed=false;
            for(int detail:{1,0}){
                float h=14+(detail && plane.altitudeFt?10:0)+(detail && plane.groundSpeedKt?10:0);
                for(float offset:{.5f,.15f,.85f})for(float side:{1.f,-1.f}){
                    if(placed)continue;
                    RectF rect(p.X+(side>0?10:-w-10),p.Y-offset*h,w,h);
                    if(rect.X<8 || rect.GetRight()>180+moreX || rect.Y<30 || rect.GetBottom()>138+moreY ||
                       std::any_of(busy.begin(),busy.end(),[&](auto& r){return rect.IntersectsWith(r);}))continue;
                    float x=rect.X,y=rect.Y;
                    auto color=k?hot:mint;
                    box(x,y,w,h,faded(ink(Skin::Dark),234));
                    stroke(p.X+side*6,p.Y,p.X+side*10,p.Y,color,.9f);
                    scopeplot::bracket(g,rect,k?faded(hot,188):mint);
                    type(plane.call,x+1,y+7,w-2,10.7f,color,Skin::Title);
                    if(detail && plane.altitudeFt){
                        type(format(L"%d'",*plane.altitudeFt),x+1,y+17,w-2,10,ink(Skin::Paper),Skin::Digits);
                        y+=10;
                    }
                    if(detail && plane.groundSpeedKt)
                        type(format(L"%d KT",*plane.groundSpeedKt),x+1,y+17,w-2,10,ink(Skin::Paper),Skin::Digits);
                    rect.Inflate(2,2);busy.push_back(rect);placed=true;
                }
                if(placed)break;
            }
        }
    }
