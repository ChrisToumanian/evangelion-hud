    // Amp. Metal and LCDs are drawn at the requested scale.
    void ampFrame(float w,float h){
        deck::casework(g,0,0,w,h);
        if(l.focus==SystemInfo){deck::well(g,4,4,w-8,h-8,ink(Skin::Dark));return;}
        deck::well(g,5,21,w-10,h-26,ink(Skin::Dark));
    }
    void ampHeader(const wstring& text,const wstring& badge,Color badgeInk){
        float w=188+moreX;
        float tail=badge.empty()?0:std::min(w*.34f,textWidth(badge,10,skin->fonts[Skin::Body].c_str())+6);
        float room=w-31-tail;
        float size=11.2f;
        float titleWidth=textWidth(text,size,skin->fonts[Skin::Title].c_str(),FontStyleBold)+5;
        bool wrap=tail && titleWidth*.76f>room;
        if(wrap){tail=0;room=w-31;size=9.6f;}
        float mid=13+room*.5f,cy=wrap?7.3f:11.3f;
        float span=std::min(room,titleWidth),a=mid-span/2;
        deck::rail(g,14,11,a-15);
        deck::rail(g,mid+span/2,11,room*.5f-span/2-2);
        type(text,a+.65f,cy+1,span,size,Color(3,4,13),Skin::Title,1);
        type(text,a,cy,span,size,ink(Skin::Paper),Skin::Title,1);
        if(!badge.empty()){
            if(wrap)type(badge,15,16.3f,w-31,8.7f,badgeInk,Skin::Body,1);
            else{
                deck::well(g,w-16-tail,4,tail,14,ink(Skin::Dark));
                type(badge,w-13-tail,11,tail-6,10,badgeInk.GetValue()==red.GetValue()?red:hot,Skin::Body,1);
            }
        }
        // A small signal pulse and a recessed status lamp occupy the end caps.
        stroke(3,11,6,11,mint);stroke(6,11,7.4f,7,mint);
        stroke(7.4f,7,9.3f,14,mint);stroke(9.3f,14,11.2f,10,mint);
        deck::well(g,w-12,7,8,8,ink(Skin::Dark));box(w-10,9,3.5f,3.5f,hot);
    }
    void ampBand(float top){
        float x=l.left(),w=l.right()-x;
        deck::casework(g,x,top+1,w,44);
        deck::well(g,x+3,top+4,w-6,38,ink(Skin::Dark));
    }
    void ampCard(float x,float y,float w,int i,const Card& d,bool overlay){
        auto saved=g.Save();
        g.TranslateTransform(x,y);
        float h=overlay?31:39;
        g.SetClip(RectF(0,0,w,h),CombineModeIntersect);
        deck::casework(g,0,0,w,h);
        deck::well(g,3,13,w-6,h-16,ink(Skin::Dark));
        if(overlay && authored(d,w,true)){g.Restore(saved);return;}
        art(Skin::SideArt,0,0,w,h);
        auto color=d.alert?red:hot;
        float width=std::min(w-9,textWidth(d.title,9.4f,skin->fonts[Skin::Title].c_str(),FontStyleBold)+1);
        type(d.title,5,7.4f,width,9.4f,d.alert?red:ink(Skin::Paper),Skin::Title);
        deck::rail(g,width+8,7.5f,w-width-13);
        float unit=d.unit.empty()?0:std::min(w*.34f,textWidth(d.unit,9.4f,skin->fonts[Skin::Digits].c_str())+1);
        float cy=overlay?20.8f:24.f;
        type(d.value,6,cy,w-12-unit,overlay?13:16,color,Skin::Digits);
        type(d.unit,w-unit-6,cy+.65f,unit,9.4f,d.alert?red:mint,Skin::Digits,2);
        if(d.percent>=0 && !overlay){
            float fraction=std::clamp(float(d.percent*.01),0.f,1.f);
            for(int j=0;j<18;++j)
                box(6+j*(w-12)/18,32,(w-12)/18-.7f,1.8f,j<18*fraction?color:faded(color,46));
        }else if(!overlay && d.value.size()<6){
            for(int j=0;j<3;j++)box(w-16+j*3.5f,31.5f,2.2f,1.5f,j==i%3?mint:faded(mint,64));
        }
        g.Restore(saved);
    }
    void ampScope(float cx,float cy,float radius){
        auto saved=g.Save();
        float y=cy-radius-2,w=172+moreX,h=2*radius+4;
        g.SetClip(RectF(8,y,w,h),CombineModeIntersect);
        art(Skin::PlotArt,8,y,w,h);
        for(float f:{.5f,1.f})ring(cx,cy,radius*f,faded(hot,116),.7f);
        stroke(8,cy,8+w,cy,faded(hot,68),.7f);stroke(cx,y,cx,y+h,faded(hot,68),.7f);
        for(int i=0;i<24;++i){
            float a=i*.26179939f,u=cosf(a),v=sinf(a);
            float r=radius-(i%3?1.7f:3.6f);
            stroke(cx+r*u,cy+r*v,cx+radius*u,cy+radius*v,faded(mint,195),.85f);
        }
        g.Restore(saved);
    }
    // Keep the play deck decorative. The HUD remains click-through.
    void ampKeys(float x,float y){
        Color icon(44,52,66);
        auto triangle=[&](float a,float b,float dir){
            polygon({{a-dir*2.7f,b-4.6f},{a+dir*3.4f,b},{a-dir*2.7f,b+4.6f}},icon);
        };
        for(int i=0;i<5;++i){
            float a=x+i*19;
            deck::key(g,a,y,18.5f,16);
            if(i==0 || i==4){
                float s=i==0?-1.f:1.f;
                triangle(a+9-s*1.6f,y+8,s);
                box(a+8+s*4,y+4,1.6f,8,icon);
            }else if(i==1)triangle(a+9,y+8,1);
            else if(i==2){box(a+6,y+4,2,8,icon);box(a+10,y+4,2,8,icon);}
            else box(a+5.5f,y+4.5f,7,7,icon);
        }
    }
    void ampReadout(const Reading& r,bool weather){
        box(4,21,180,139,Color(52,53,82));
        deck::well(g,7,23,174,81,ink(Skin::Dark));
        auto number=skin->number;
        if(r.unit.empty()&&!r.percent)number.width=154;
        auto name=weather?config.place.name:r.volumeName.empty()?r.shortName:r.volumeName;
        polygon({{13,29},{13,37},{18,33}},hot);
        type(name,23,33,112,11,hot,Skin::Digits);
        if(weather && model.sample.weatherCode>=0)weatherIcon(model.sample.weatherCode,164,34);
        for(int i=0;i<4;i++)box(13,54+i*10,3,5,faded(mint,59));
        if(!deck::lcd(g,r.digits,number.x,number.y,std::min(180-number.x,number.width),number.size,ink(number.ink),number.align))
            field(number,r.digits,180);
        field(skin->unit,r.percent?L"%":r.unit,180);
        art(Skin::ReadoutArt,0,0,188,165);
        deck::well(g,7,107,174,19,ink(Skin::Dark));
        type(r.detail,12,116.5f,60,10.7f,hot,Skin::Body);
        type(r.note,74,116.5f,102,11,ink(Skin::Paper),Skin::Digits,2);
        ampKeys(8,134);
        float level=r.percent?float(std::clamp(r.value*.01,0.,1.)):.5f;
        deck::fader(g,109,137,51,level,Color(255,149,29));
        deck::fader(g,109,148,51,.5f,hot);
        polygon({{172,131},{163,142},{169,142},{165,153},{178,139},{172,139},{177,131}},Color(255,171,37));
        stroke(172,132,165,140,mint);
    }
    void ampDay(int n,float y,const wstring& weekday,const ForecastDay& day){
        Color text=n?hot:ink(Skin::Paper);
        if(!n)box(8,y-8,165,16,Color(23,45,169));
        type(std::to_wstring(n+1)+L".",10,y,13,10,text,Skin::Digits);
        type(weekday,24,y,29,10.5f,text,Skin::Title);
        weatherIcon(day.code,62,y);
        type(format(L"%d°",config.degrees(day.high)),70,y,30,12.5f,text,Skin::Digits,2);
        type(format(L"%d°",config.degrees(day.low)),99,y,30,12.5f,text,Skin::Digits,2);
        type(day.rain<0?L"—":format(L"%d%%",day.rain),132,y,36,11.5f,text,Skin::Digits,2);
        if(!n){
            box(174,29,4,121,Color(64,63,92));
            deck::key(g,173,30,6,20);
        }
    }
    void ampMeter(const Reading& r,bool secondary){
        float x=l.left(),right=l.right(),a=x+96,w=right-a-59;
        deck::casework(g,x,9,right-x,44);
        deck::well(g,x+5,14,84,34,ink(Skin::Dark));
        type(secondary?r.title:config.tr(L"SYSTEM STATUS"),x+9,23,76,9.8f,ink(Skin::Paper),Skin::Title);
        type(r.volumeName.empty()?r.shortName:r.volumeName,x+9,38,76,12,hot,Skin::Digits);
        float level=std::clamp(float(r.value*.01),0.f,1.f);
        deck::well(g,right-54,14,49,34,ink(Skin::Dark));
        type(r.digits+L"%",right-50,31,41,16,r.lowSpace()?red:hot,Skin::Digits,1);
        // The equalizer thumbs are a ten-sample history, oldest first.
        auto& values=model.history[l.meter];
        for(int i=0;i<10;i++){
            float cx=a+(i+.5f)*w/10;
            int idx=int(values.size())-10+i;
            float sample=i==9?level:idx>=0?std::clamp(float(values[idx]*.01),0.f,1.f):-1;
            deck::well(g,cx-3,13,6,36,Color(15,15,26));
            if(sample<0)continue;
            Color tint=r.lowSpace()?red:sample>.72f?hot:sample>.35f?mint:Color(255,146,27);
            box(cx-1.1f,14,2.2f,33,tint);
            float y=44-26*sample;
            deck::key(g,cx-4.5f,y-4,9,8);
            for(float j:{-1.3f,.6f})box(cx-2,y+j,4,.85f,Color(41,47,61));
        }
        art(Skin::BarArt,x,8,right-x,46);
    }
    void ampColumn(float x,float bottom,float w,int value){
        for(int j=0;j<10;++j){
            auto tint=j>=8?Color(255,91,35):j>=6?mint:hot;
            box(x,bottom-3*j,w,2,j<value?tint:faded(tint,28));
        }
        if(value)box(x,bottom-3*(value-1),w,.78f,ink(Skin::Paper));
    }
    void ampPlayer(){
        const auto& song=model.sample.song;
        float x=l.left(),end=l.right();
        deck::casework(g,x,230,end-x,44);
        deck::well(g,x+4,234,69-x-4,36,ink(Skin::Dark));
        // These are recent speaker levels from the existing audio sampler.
        if(song.peak>=0){
            float step=(61-x)/12;
            for(int j=0;j<12;++j){
                int i=int(model.levels.size())-12+j;
                int lit=i<0?0:int(std::round(10*std::sqrt(std::clamp(model.levels[i],0.f,1.f))));
                ampColumn(x+6+j*step,265,step-.85f,lit);
            }
        }else{
            polygon({{36,242},{36,262},{51,252}},hot);
        }
        bool timed=song.position>=0 && song.duration>0;
        float right=timed?235:end-9;
        deck::well(g,72,233,right-69,32,ink(Skin::Dark));
        trackText(song.title,song.artist.empty()?241:233,int(right),12.5f,hot);
        if(!song.artist.empty())trackText(song.artist,248,int(right),11.4f,ice);
        if(timed){
            deck::well(g,241,233,end-245,37,ink(Skin::Dark));
            auto elapsed=playbackTime(song.position);
            if(!deck::lcd(g,elapsed,245,245,end-254,13.2f,hot))
                type(elapsed,245,245,end-254,14,hot,Skin::Digits,1);
            type(playbackTime(song.duration),245,260,end-254,10.2f,ink(Skin::Paper),Skin::Digits,1);
            float progress=float(std::clamp(song.position/song.duration,0.,1.));
            box(75,267,right-75,3,Color(20,20,34));
            box(75,267,(right-75)*progress,3,Color(254,151,29));
            deck::key(g,75+(right-86)*progress,265,11,7);
        }else deck::rail(g,76,269,right-76);
        art(Skin::BarArt,x,229,end-x,46);
    }
    void ampTrace(Metric source){
        auto& r=model.sample[source];
        auto& values=model.history[source];
        float x=l.left()+9,a=x+89,w=l.right()-a-8;
        bandArt();
        type(r.shortName+config.tr(L" / 30s"),x,243,81,11,ink(Skin::Paper),Skin::Title);
        type(r.digits+L" "+r.unit,x,260,81,15,hot,Skin::Digits);
        double scale=r.percent?100:values.empty()?1:std::max(1.,*std::max_element(values.begin(),values.end())*1.05);
        for(int j=0;j<30;++j){
            int i=int(values.size())-30+j;
            int count=i<0?0:int(std::ceil(std::clamp(values[i]/scale,0.,1.)*10));
            ampColumn(a+j*w/30,265,w/30-1.3f,count);
        }
    }
    void ampClock(const wstring& title,const wstring& text,float x,float w,int slot,bool clock){
        if(!slot)bandArt();
        else stroke(x,237,x,267,faded(ice,108),1);
        float tw=std::min(w-16,textWidth(title,9,skin->fonts[Skin::Title].c_str(),FontStyleBold)+4);
        deck::rail(g,x+7,242,(w-tw)/2-9);deck::rail(g,x+(w+tw)/2+2,242,(w-tw)/2-9);
        type(title,x+7,242,w-14,9,ink(Skin::Paper),Skin::Title,1);
        if(clock && text.size()>=8){
            bool zulu=text.back()==L'Z';
            float width=w-14-(zulu?9:0);
            deck::lcd(g,text.substr(0,8),x+7,259,width,15,hot);
            if(zulu)type(L"Z",x+w/2+std::min(37.f,width/2)-3,259,10,11,hot,Skin::Digits);
        }else type(text,x+6,259,w-12,13.7f,hot,Skin::Digits,1);
    }
