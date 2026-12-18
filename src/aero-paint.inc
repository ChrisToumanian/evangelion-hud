    // Each panel is a tiny translucent handheld with its own recessed display.
    void aeroFrame(float w,float h){
        aero::body(g,{.8f,.8f,w-1.6f,h-1.6f},15,ink(Skin::Dark),hot);
        if(l.focus==SystemInfo)return;
        GraphicsPath screen;
        RectF r(5,26,w-10,h-31);
        aero::rounded(screen,r,10);
        LinearGradientBrush glass(PointF(0,24),PointF(0,h-2),
            aero::tint(ink(Skin::Dark),Color(0,18,71),.63f),
            aero::tint(ink(Skin::Dark),hot,.12f));
        g.FillPath(&glass,&screen);
        Pen rim(faded(ice,161),.8f);
        g.DrawPath(&rim,&screen);
    }
    void aeroHeader(const wstring& title,const wstring& tag,Color tagColor){
        float w=188+moreX;
        float badge=tag.empty()?0:std::min((w-22)*.36f,textWidth(tag,10.5f,skin->fonts[Skin::Body].c_str())+1);
        bool lights=textWidth(title,10,skin->fonts[Skin::Title].c_str(),FontStyleBold)+badge+51<w;
        float x=lights?41.f:10.f;
        if(lights){
            aero::bead(g,13,13.5f,3.4f,Color(255,107,177));
            aero::bead(g,22,13.5f,3.4f,Color(255,199,41));
            aero::bead(g,31,13.5f,3.4f,mint);
        }
        float span=w-x-9;
        bool stack=textWidth(title,9,skin->fonts[Skin::Title].c_str(),FontStyleBold)+badge+4>span;
        float room=stack?span:span-badge-4;
        type(title,x,stack?8:14,room,stack?10:12.8f,ink(Skin::Dark),Skin::Title);
        type(title,x,stack?7:13,room,stack?10:12.8f,ink(Skin::Paper),Skin::Title);
        type(tag,stack?x:w-9-badge,stack?18:14,stack?span:badge,stack?9:10.5f,
             tagColor.GetValue()==red.GetValue()?red:ink(Skin::Paper),Skin::Body,2);
    }
    void aeroBank(float x,float y,float w,int i,Card d,bool overlay=false){
        auto saved=g.Save();
        g.TranslateTransform(x,y);
        float h=overlay?31:39;
        Color key=d.alert?red:hot,white=ink(Skin::Paper);
        aero::body(g,{.75f,.75f,w-1.5f,h-1.5f},overlay?7:10,ink(Skin::Dark),key,true);
        if(overlay && authored(d,w,true)){g.Restore(saved);return;}
        art(Skin::SideArt,0,0,w,h);
        auto light=i%3==0?mint:i%3==1?Color(255,140,205):Color(255,206,72);
        aero::bead(g,8.5f,9,3.1f,d.alert?red:light);
        float size=overlay?15:17;
        float unit=d.unit.empty()?0:std::min(w*.40f,textWidth(d.unit,10,skin->fonts[Skin::Body].c_str())+1);
        bool top=unit && d.value.size()>6;
        type(d.title,15,10,w-20-(top?unit:0),10,d.alert?red:white,Skin::Title);
        type(d.value,5,overlay?21.5f:24.5f,w-10-(top?0:unit),size,d.alert?red:white,Skin::Display);
        type(d.unit,w-unit-5,top?9:overlay?22:26,unit,10,d.alert?red:mint,Skin::Body,2);
        if(d.percent>=0 && !overlay){
            box(8,34,w-16,1.5f,ink(Skin::Dark));
            box(8,34,(w-16)*std::clamp(float(d.percent/100),0.f,1.f),1.5f,d.alert?red:mint);
        }
        g.Restore(saved);
    }
    void aeroScope(float cx,float cy,float radius){
        auto saved=g.Save();
        float y=cy-radius-2,w=172+moreX,h=2*radius+4;
        g.SetClip(RectF(8,y,w,h),CombineModeIntersect);
        art(Skin::PlotArt,8,y,w,h);
        LinearGradientBrush lens(PointF(8,y-1),PointF(8,y+h+1),faded(hot,52),faded(ice,6));
        g.FillRectangle(&lens,8.f,y,w,h);
        for(float f:{.48f,.94f,1.f})ring(cx,cy,radius*f,faded(ice,f==1?195:99),.75f);
        for(int i=0;i<32;++i){
            float a=i*.19634954f,u=sinf(a),v=cosf(a);
            float r=radius-(i%4?1.7f:4.f);
            stroke(cx+r*u,cy+r*v,cx+radius*u,cy+radius*v,faded(mint,162),.8f);
        }
        g.Restore(saved);
    }
    void aeroMeter(const Reading& r,bool secondary){
        float x=l.left(),end=l.right(),a=x+98,w=end-a-63;
        bandArt(8);
        type(secondary?r.title:config.tr(L"SYSTEM STATUS"),x+7,22,88,11.5f,ink(Skin::Paper),Skin::Title);
        type(!r.volumeName.empty()?r.volumeName:r.shortName,x+7,38,85,12,ice,Skin::Body);
        aero::body(g,{a,21,w,19},9,Color(4,22,56),ice,true);
        float fill=(w-5)*float(std::clamp(r.value,0.,100.)/100);
        if(fill>.1f)aero::gel(g,{a+2.5f,23.5f,fill,14},r.lowSpace()?red:mint);
        for(int j=1;j<10;j++)stroke(a+w*j/10,24,a+w*j/10,37,faded(ink(Skin::Dark),112),.8f);
        type(r.digits+L"%",end-61,31,54,18,ink(Skin::Paper),Skin::Display,2);
    }
    void aeroTrace(Metric source){
        auto& r=model.sample[source];
        auto& values=model.history[source];
        float x=l.left()+7,left=x+88,end=l.right()-8;
        bandArt();
        type(r.shortName+config.tr(L" / 30s"),x,243,83,12,ink(Skin::Paper),Skin::Title);
        type(r.digits+L" "+r.unit,x,261,83,15,ink(Skin::Paper),Skin::Display);
        GraphicsPath well;
        aero::rounded(well,{left-3,235,end-left+6,34},6);
        SolidBrush shade(Color(150,0,24,72));g.FillPath(&shade,&well);
        for(int i=1;i<6;i++)stroke(left+(end-left)*i/6,236,left+(end-left)*i/6,268,faded(ice,81),.6f);
        double peak=r.percent?100:values.empty()?1:std::max(1.,*std::max_element(values.begin(),values.end())*1.1);
        PointF pts[32];
        int n=int(std::min<size_t>(30,values.size()));
        if(!n)return;
        for(int k=0;k<n;k++){
            float t=float(std::clamp(values[values.size()-n+k]/peak,0.,1.));
            pts[k]={end-2-(end-left-3)*(n-1-k)/29,265-26*t};
        }
        if(n>1){
            pts[n]={pts[n-1].X,267};pts[n+1]={pts[0].X,267};
            LinearGradientBrush fill(PointF(0,233),PointF(0,268),faded(mint,195),faded(hot,21));
            g.FillPolygon(&fill,pts,n+2);
            Pen pen(mint,1.45f);pen.SetLineJoin(LineJoinRound);g.DrawLines(&pen,pts,n);
        }
        aero::bead(g,pts[n-1].X,pts[n-1].Y,3.1f,mint);
    }
    void aeroReadout(const Reading& r,bool weather){
        auto saved=g.Save();
        GraphicsPath window;
        aero::rounded(window,{6,27,176,105},9);
        g.SetClip(&window,CombineModeIntersect);
        LinearGradientBrush sky(PointF(0,25),PointF(0,133),Color(0,93,202),Color(101,237,255));
        g.FillPath(&sky,&window);
        if(weather){
            // Two layers of rolling hills, each with its own light direction.
            LinearGradientBrush ridge(PointF(46,98),PointF(47,141),Color(215,255,55),Color(31,163,49));
            LinearGradientBrush hill(PointF(140,99),PointF(131,137),Color(198,255,48),Color(44,149,18));
            g.FillEllipse(&ridge,-75.f,104.f,210.f,86.f);
            g.FillEllipse(&hill,46.f,99.f,218.f,86.f);
            // Sunlit blades trace the foreground ridge, below the numbers.
            Pen blade(Color(139,239,255,116),.72f);
            for(int i=0;i<65;++i){
                float x=80+i*1.6f,t=(x-155)/109;
                float y=142-43*std::sqrt(1-t*t);
                g.DrawLine(&blade,x,y+2,x+1.6f,y-.55f-(i*23%11)*.19f);
            }
            aero::bead(g,148,111,15,ice,true);
            aero::bead(g,169,97,4.2f,ice,true);
            type(config.place.name,39,38,136,12.5f,ink(Skin::Paper),Skin::Title,2);
        }
        for(auto b:{PointF(20,91),PointF(35,112),PointF(80,110),PointF(164,54)})
            aero::bead(g,b.X,b.Y,b.X==35?10.f:b.X==164?7.f:4.f,ice,true);
        art(Skin::ReadoutArt,0,0,188,165);
        auto number=skin->number;
        if(r.unit.empty()&&!r.percent)number.width=168;
        auto shadow=number;shadow.y+=1.6f;shadow.ink=Skin::Dark;
        field(shadow,r.digits,180);
        field(number,r.digits,180);
        auto unit=skin->unit;
        wstring suffix=r.percent?L"%":r.unit;
        shadow=unit;shadow.y+=1.35f;shadow.ink=Skin::Dark;
        field(shadow,suffix,180);
        field(unit,suffix,180);
        if(!weather && r.percent){
            float w=162*std::clamp(float(r.value/100),0.f,1.f);
            aero::body(g,{11,110,166,13},6,ink(Skin::Dark),ice,true);
            if(w>0)aero::gel(g,{13,112,w,9},mint);
        }
        g.Restore(saved);
        type(r.detail,10,146,62,11.6f,mint,Skin::Title);
        type(r.note,73,146,105,12,ink(Skin::Paper),Skin::Digits,2);
    }
