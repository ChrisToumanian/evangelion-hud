    // The equidistant atlas ends at the antipode. Mask the unused ocean
    // beyond that circle, keeping all geographic positions on the same scale.
    void space(){
        const float fade=view.globeActive?1:view.worldFade();
        const float rim=view.globeActive?view.globe.atlas.width*.5f:float(worldEdge*scale);
        if(fade<=0 || rim>std::hypot(cx,cy)+24*u)return;
        auto ink=[&](Color color,float alpha){return dim(color,BYTE(alpha*fade+.5f));};
        const RectF disc(cx-rim,cy-rim,2*rim,2*rim);
        GraphicsPath backdrop(FillModeAlternate);
        backdrop.AddRectangle(RectF(-1,-1,width+2,height+2));
        backdrop.AddEllipse(disc);
        SolidBrush night(ink(Color(2,5,12),255));
        g.FillPath(&night,&backdrop);

        // Nested translucent strokes keep the glow narrow at every scale.
        if(view.moving)circle(cx,cy,rim,ink(ice,42),6*u);
        else for(int i=8;i>=1;--i)circle(cx,cy,rim,ink(ice,37.f/i),2.7f*i*u);
        circle(cx,cy,rim,ink(ice,158),1.1f*u);
        const auto& sky=view.skyChart;
        if(!c.on(StarChart) || !view.chartAt)return;
        auto screen=[&](WorldSky::Dot p){return PointF(cx+cx*p.x,cy+cy*p.y);};
        auto outside=[&](PointF p,float gap){
            float x=p.X-cx,y=p.Y-cy;
            return x*x+y*y>(rim+gap)*(rim+gap);
        };

        // Split at the panorama seam in worldSky(). Omit links that
        // would cross Earth's limb, including chords with both ends outside.
        GraphicsPath links;
        vector<std::pair<PointF,const wstring*>> names;
        for(const auto& figure:sky.figures){
            int count=0;PointF mean(0,0);
            for(auto& pair:figure.lines){
                PointF a=screen(pair.first),b=screen(pair.second);
                float x=b.X-a.X,y=b.Y-a.Y,d=x*x+y*y;
                if(d<1 || std::abs(x)>width*.17f)continue;
                float t=std::clamp(((cx-a.X)*x+(cy-a.Y)*y)/d,0.f,1.f);
                if(!outside({a.X+t*x,a.Y+t*y},3*u))continue;
                links.StartFigure();links.AddLine(a,b);
                if(a.X<0 || a.X>width || b.X<0 || b.X>width)continue;
                mean.X+=a.X+b.X;mean.Y+=a.Y+b.Y;count+=2;
            }
            if(count>=6)names.push_back({{mean.X/count,mean.Y/count},&figure.name});
        }
        Pen faint(ink(ice,53),std::max(.75f,.52f*u));
        g.DrawPath(&faint,&links);
        auto dot=[&](PointF p,float r,Color color){
            SolidBrush brush(color);
            g.FillEllipse(&brush,p.X-r,p.Y-r,r*2,r*2);
        };
        for(auto star:sky.stars){
            if(view.moving && star.mag>2.75f)continue;
            PointF p=screen(star);
            if(!outside(p,3*u))continue;
            float light=std::clamp((5.5f-star.mag)/6.f,0.f,1.f);
            float r=std::max(.83f,(.58f+.92f*light)*u);
            if(star.mag<1.5f)dot(p,r*2.25f,ink(ice,30));
            dot(p,r,ink(Color(212,233,255),117+137*light));
        }

        // Reserve type separately from geographic labels. Keep only the
        // brightest objects and a handful of constellation names on small maps.
        auto caption=[&](PointF p,const wstring& text,float offset,float size,Color color){
            float w=(text.size()*.60f+1.4f)*size,h=size*1.65f;
            for(int row:{0,-1,1})for(int side:{1,-1}){
                RectF rect(p.X+(side>0?offset:-offset-w),p.Y+h*(row-.5f),w,h);
                if(rect.Y<10*u || rect.GetBottom()>height-25*u || !room(rect))continue;
                if(rect.Y<27*u && (rect.X<90*u || rect.GetRight()>width-160*u))continue;
                PointF closest(std::clamp(cx,rect.X,rect.GetRight()),std::clamp(cy,rect.Y,rect.GetBottom()));
                if(!outside(closest,6*u))continue;
                reserved.push_back(rect);
                label(upper(text),rect.X,rect.Y+h/2,w,size,color,side<0,true);
                return true;
            }
            return false;
        };
        for(auto& body:sky.bodies){
            PointF p=screen(body.point);
            bool sun=wcscmp(body.name,L"Sun")==0,moon=wcscmp(body.name,L"Moon")==0;
            float r=(sun?5.4f:moon?3.9f:1.8f)*u;
            Color color=sun?Color(255,183,83):moon?paper:Color(246,210,155);
            if(!outside(p,r+4*u))continue;
            if(sun){
                float a=float(std::atan2(p.Y-cy,p.X-cx)/deg);
                for(int i=1;i<=5;++i){
                    Pen glow(ink(color,18),(1.2f+i)*u);
                    g.DrawArc(&glow,disc,a-6*i,float(12*i));
                    dot(p,r*(1+i*.44f),ink(color,14));
                }
            }
            dot(p,1.8f*r,ink(color,45));
            dot(p,r,ink(sun?Color(255,244,192):color,250));
            circle(p.X,p.Y,r+2.5f*u,ink(color,132),.7f*u);
            reserved.emplace_back(p.X-r,p.Y-r,2*r,2*r);
            caption(p,body.name,r+4*u,(sun||moon?10.f:9.f)*u,ink(color,231));
        }
        if(width<520*u || view.moving)return;
        for(auto& star:sky.bright){
            PointF p=screen(star.point);
            if(outside(p,8*u))caption(p,star.name,4*u,8.1f*u,ink(paper,156));
        }
        int limit=std::clamp(int(width*height/(u*u*38000)),2,20);
        for(auto& name:names){
            PointF p=name.first;p.Y+=10*u;
            if(outside(p,12*u) && caption(p,*name.second,0,8.5f*u,ink(ice,116)) && !--limit)break;
        }
    }

    Color stationInk(unsigned id)const{return id==48274?signal:Color(255,207,119);}
    // Project the actual SGP4 subpoints. Clip each segment in camera
    // depth, so the ground track ends exactly on the horizon and never
    // connects through the hidden half of a pass, even at the antipode.
    void orbits(){
        const float rim=view.globe.atlas.width*.5f;
        for(const auto& pass:view.stations){
            const auto& path=pass.path;
            if(path.empty())continue;
            bool focused=view.current() &&
                         view.current()->item.trackId==pass.contact.trackId;
            float alpha=focused?1.f:.55f;
            auto color=stationInk(pass.contact.trackId);
            auto project=[&](Satellite::Offset p){
                return view.globe.project(p.east,p.north);
            };
            auto pt=[&](Globe::Vector p){
                return PointF(cx+float(p.x)*rim,cy-float(p.y)*rim);
            };
            for(int future:{0,1}){
                size_t mid=path.size()/2;
                GraphicsPath track;
                PointF tip{},dir{};
                bool arrow=false;
                auto b=project(path[mid*future]);
                for(size_t i=mid*future+1;i<=mid*(future+1);++i){
                    auto a=b;b=project(path[i]);
                    if(a.z<0 && b.z<0)continue;
                    PointF p=pt(a),q=pt(b);
                    if((a.z<0)!=(b.z<0)){
                        double k=a.z/(a.z-b.z);
                        double x=a.x+k*(b.x-a.x),y=a.y+k*(b.y-a.y);
                        double m=1./std::max(1.e-9,std::hypot(x,y));
                        (a.z<0?p:q)=pt({x*m,y*m,0});
                    }
                    if(a.z<0)track.StartFigure();
                    track.AddLine(p,q);
                    if(!future || arrow || i<mid+3)continue;
                    float dx=q.X-p.X,dy=q.Y-p.Y,len=std::hypot(dx,dy);
                    if(len<.1f || q.X<8*u || q.Y<8*u || q.X>width-8*u || q.Y>height-24*u)continue;
                    auto origin=pt(project(path[mid]));
                    if(std::hypot(q.X-origin.X,q.Y-origin.Y)>34*u){
                        tip=q;dir={dx/len,dy/len};arrow=true;
                    }
                }
                Pen pen(dim(color,BYTE((future?232:160)*alpha)),std::max(1.f,(focused?1.35f:.96f)*u));
                if(future)pen.SetDashStyle(DashStyleDash);
                if(track.GetPointCount())g.DrawPath(&pen,&track);
                if(arrow)for(int side:{-1,1}){
                    line(tip.X,tip.Y,tip.X-(dir.X*6+side*dir.Y*3)*u,
                         tip.Y-(dir.Y*6-side*dir.X*3)*u,dim(color,BYTE(255*alpha)),1.55f*u);
                }
            }
        }
    }

    void globeContacts(){
        auto& camera=view.globe;
        float r=camera.atlas.width*.5f;
        reserved.emplace_back(width-150*u,0,150*u,24*u);
        reserved.emplace_back(0,height-24*u,width,24*u);
        const auto home=camera.project(0,0);
        if(home.z>0){
            float x=cx+float(home.x)*r,y=cy-float(home.y)*r;
            brackets(x-5*u,y-5*u,10*u,10*u,4*u,1.2f*u,signal);
            tag(x,y,upper(c.place.name),signal,1);
        }
        // Keep the other enabled feeds as dim points on the near side.
        for(const auto& t:view.targets){
            if(t.orbital())continue;
            auto p=camera.project(t.plotted.east,t.plotted.north);
            if(p.z<0)continue;
            auto ink=tint(t.type,hot);
            float d=(t.type==Wildfires?2:1)*u;
            int alpha=t.type==Wildfires?176:t.type==Fires?99:73;
            box(cx+float(p.x)*r-d,cy-float(p.y)*r-d,2*d,2*d,dim(ink,alpha));
        }
        size_t anchors=reserved.size();
        int limit=height/u<180?0:std::clamp(int(r/u/18),4,26);
        for(auto& city:camera.atlas.cities){
            if(!limit)break;
            float x=cx+city.x,y=cy+city.y;
            auto text=upper(city.name);
            if(text==upper(c.place.name) || !room({x-2*u,y-2*u,4*u,4*u}))continue;
            if(tag(x,y,text,Color(144,175,195),0)){
                box(x-u,y-u,2*u,2*u,ice);
                reserved.emplace_back(x-2*u,y-2*u,4*u,4*u);--limit;
            }
        }
        geography::regions(g,camera.atlas,cx,cy,1,u,r,std::clamp(int(r/u/38),1,10),
                           reserved,[&](const RectF& rect){return room(rect);},true);
        orbits();
        reserved.resize(anchors);
        for(int pass:{0,1})for(size_t i=0;i<view.orbitals.size();++i){
            const auto& t=view.orbitals[i];
            if((i+1==view.position)!=bool(pass))continue;
            auto p=camera.project(t.plotted.east,t.plotted.north);
            if(p.z<0)continue;
            float x=cx+float(p.x)*r,y=cy-float(p.y)*r;
            auto color=stationInk(t.item.trackId);
            circle(x,y,13*u,color,(pass?1.5f:1.f)*u);
            if(pass)brackets(x-16*u,y-16*u,32*u,32*u,6*u,u,signal);
            symbol(CrewStations,x,y,-1,pass?paper:color,(pass?1.25f:1.f)*u);
            tag(x,y,t.item.name,color,pass?2:1,pass?0:6*u);
        }
    }

    // Both diagrams use screen-size type and independent leader lanes. Anchors
    // stay at the projected positions, even during conjunctions and transits.
    struct Callout {float x,y,r;wstring name;Color ink;wstring detail;};
    void captions(const vector<Callout>& names){
        for(int dir:{-1,1}){
            vector<const Callout*> lane;
            for(auto& a:names)if((a.x<cx)==(dir<0))lane.push_back(&a);
            if(lane.empty())continue;
            std::stable_sort(lane.begin(),lane.end(),[](auto a,auto b){return a->y<b->y;});
            float gap=std::min(38*u,(height-14*u)/lane.size());
            float fs=std::min(12*u,gap*.73f);
            bool detail=gap>=28*u;
            float w=std::min(91*u,.25f*width);
            float end=dir<0?w+7*u:width-w-7*u;
            float edge=gap*.5f+6*u;
            for(size_t i=0;i<lane.size();++i){
                auto& a=*lane[i];
                float y=std::clamp(a.y,edge,height-6*u-gap*(lane.size()-i-.5f));
                edge=y+gap;
                float bend=end-7*u*dir;
                float d=std::max(1.f,std::hypot(bend-a.x,y-a.y));
                float f=std::min(1.f,(a.r+2*u)/d);
                auto hair=dim(a.ink,113);
                line(a.x+(bend-a.x)*f,a.y+(y-a.y)*f,bend,y,hair,u*.75f);
                line(bend,y,end,y,hair,u*.75f);
                box(end-u,y-u,2*u,2*u,a.ink);
                float x=dir<0?end-w-2*u:end+2*u;
                bool extra=detail && !a.detail.empty();
                float size=std::min(fs,w/(1.f+.69f*a.name.size()));
                label(a.name,x,y-(extra?5*u:0),w,size,a.ink,dir<0);
                if(extra)label(a.detail,x,y+8*u,w,10*u,dim(ice,190),dir<0,true);
            }
        }
    }
    void disc(float x,float y,float r,Color ink){
        SolidBrush brush(ink);g.FillEllipse(&brush,x-r,y-r,2*r,2*r);
    }
    void dial(float r){
        box(0,0,width,height,Color(2,7,14));
        for(int i=0;i<360;i+=5){
            float a=float(i*deg),dx=cosf(a),dy=sinf(a);
            float d=r+(i%30?2:5)*u;
            line(cx+dx*r,cy+dy*r,cx+dx*d,cy+dy*d,dim(ice,i%30?88:180),u);
            if(i%90==0)line(cx,cy,cx+dx*r,cy+dy*r,dim(ice,55),.7f*u);
        }
    }
    void solarSystem(){
        const float r=std::min(cy-11*u,cx-std::min(91*u,.25f*width)-16*u);
        if(r<=0)return;
        dial(r);
        vector<Callout> names;
        // Heliocentric longitudes are live. Orbit spacing and radii are schematic.
        float step=r/9.5f;
        for(unsigned i=0;i<view.planets.size();++i){
            bool active=i+1==view.position;
            circle(cx,cy,(i+1.8f)*step,dim(active?hot:ice,active?184:68),u*(active?1.25f:.65f));
        }
        float sun=std::min(14*u,step*.75f);
        for(int k=5;k>=1;--k)disc(cx,cy,sun*(1+k*.17f),dim(hot,16));
        disc(cx,cy,sun,hot);disc(cx,cy,sun*.77f,Color(255,228,148));
        if(aero)hud::aero::bead(g,cx,cy,sun,Color(255,211,76));
        const float sizes[]={3,4.5f,5,4,9,8,6,6};
        for(unsigned i=0;i<view.planets.size();++i){
            auto& p=view.planets[i].item;
            float a=float(p.lon*deg),d=(i+1.8f)*step;
            float x=cx+d*cosf(a),y=cy-d*sinf(a);
            bool active=i+1==view.position;
            float b=std::min(sizes[i]*u,step*.37f);
            auto color=active?hot:i==2?signal:i==4 || i==5?Color(253,207,143):ice;
            disc(x,y,b+u,Color(4,14,24));disc(x,y,b,color);
            if(aero)hud::aero::bead(g,x,y,b,i==3?Color(255,147,131):color);
            if(i==5){
                auto s=g.Save();g.TranslateTransform(x,y);g.RotateTransform(-22.f);
                Pen ring(color,.85f*u);g.DrawEllipse(&ring,-1.8f*b,-.5f*b,3.6f*b,b);g.Restore(s);
            }
            if(active){
                float h=b+4*u;
                brackets(x-h,y-h,2*h,2*h,h*.55f,u,hot);
            }
            names.push_back({x,y,b,upper(c.tr(p.name)),color,p.subtitle});
        }
        captions(names);
    }
    void jupiterView(){
        if(!view.jovian)return;
        const auto& m=*view.jovian;
        float spaceX=cx-std::min(91*u,.25f*width)-17*u,spaceY=cy-15*u;
        if(spaceX<=0 || spaceY<=0)return;
        // Refit the four projections to the actual aspect ratio. A tall
        // alignment in a narrow widget need not leave the plot half empty.
        float mx=m.radius*3,my=mx;
        for(auto p:m.moons){mx=std::max(mx,std::abs(p.x));my=std::max(my,std::abs(p.y));}
        float zoom=.92f*std::min(spaceX/mx,spaceY/my);
        const float projected=m.radius*zoom;
        // Keep the planet legible on a one-cell widget. As with the moon
        // symbols, the minimum glyph size never changes projected positions.
        const float r=std::max(4.5f*u,projected);
        const Color sky(2,7,14);
        box(0,0,width,height,sky);
        // Preserve distance information without drawing paths through the moons.
        // The ruler uses their projection scale, in Jupiter radii.
        int units=5*projected<=spaceX?5:1;
        float half=units*projected*.5f,y=height-10*u;
        if(half>=8*u && height>90*u){
            auto ink=dim(ice,144);
            line(cx-half,y,cx+half,y,ink,.8f*u);
            for(int side:{-1,1})line(cx+side*half,y-2*u,cx+side*half,y+2*u,ink,u);
            label(format(L"%d Rj",units),cx+half+4*u,y,35*u,9*u,ink,false,true);
        }
        auto saved=g.Save();
        g.TranslateTransform(cx,cy);g.RotateTransform(m.northAngle);
        // One schematic equatorial guide, hidden behind the oblate disc.
        // Its opening is exaggerated slightly so it reads at widget sizes.
        float a=2.05f*r,b=.28f*r;
        Pen equator(dim(ice,148),std::max(.72f,u*.88f));
        g.DrawEllipse(&equator,-a,-b,2*a,2*b);
        SolidBrush mask(sky);
        g.FillEllipse(&mask,-r,-.93f*r,2*r,1.86f*r);
        SolidBrush fill(dim(hot,103));Pen rim(hot,u);
        g.FillEllipse(&fill,-r,-.93f*r,2*r,1.86f*r);
        for(float h:{-.65f,-.28f,.25f,.6f}){
            float x=r*sqrtf(1-h*h);
            line(-x,h*r*.93f,x,h*r*.93f,hot,std::max(u,r*(std::abs(h)<.4f?.13f:.05f)));
        }
        g.DrawEllipse(&rim,-r,-.93f*r,2*r,1.86f*r);g.Restore(saved);
        vector<Callout> names;
        const wchar_t* moons[]={L"Io",L"Europa",L"Ganymede",L"Callisto"};
        for(int i=0;i<4;++i){
            auto p=m.moons[i];
            float x=cx+p.x*zoom,y=cy+p.y*zoom;
            float b=std::min((i==2?4:3)*u,r*(i==2?.33f:.27f));
            if(!p.hidden){
                disc(x,y,b+std::min(u,b*.42f),sky);disc(x,y,b,ice);
            }
            names.push_back({x,y,p.hidden?r:b,upper(c.tr(moons[i])),p.hidden?dim(ice,130):ice,
                             p.hidden?L"":format(L"%.2f Rj",std::hypot(p.x,p.y)/m.radius)});
        }
        if(m.tracked){
            float edge=std::max(std::abs(m.craft.x)*zoom/spaceX,std::abs(m.craft.y)*zoom/spaceY);
            bool offscreen=m.outside || edge>1;
            float factor=offscreen && edge>0?zoom/edge:zoom;
            float x=cx+m.craft.x*factor,y=cy+m.craft.y*factor;
            auto ink=m.craft.hidden?dim(signal,132):signal;
            if(offscreen){
                float a=atan2f(y-cy,x-cx);
                for(int sign:{-1,1})line(x,y,x-9*u*cosf(a+sign*.5f),y-9*u*sinf(a+sign*.5f),ink,2*u);
                line(x,y,x-16*u*cosf(a),y-16*u*sinf(a),ink,1.5f*u);
            }else for(int k=0;k<3;++k){
                float a=float((90+120*k)*deg);
                line(x,y,x+8*u*cosf(a),y+8*u*sinf(a),ink,2.6f*u);
            }
            names.push_back({x,y,9*u,L"JUNO",ink,L""});
        }
        captions(names);
    }
