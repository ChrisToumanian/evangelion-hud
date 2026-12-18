    // Storage-tube terminal. Vectors use the same logical pitch in a tile
    // and on the wide screen. The trace and pointer belong to the data.
    void terminalFrame(float w,float h){
        Pen pen(faded(hot,160),.68f);
        GraphicsPath path;
        constexpr float d=10;
        path.AddArc(1.f,1.f,d,d,180,90);path.AddArc(w-1-d,1.f,d,d,270,90);
        path.AddArc(w-1-d,h-1-d,d,d,0,90);path.AddArc(1.f,h-1-d,d,d,90,90);
        path.CloseFigure();
        g.DrawPath(&pen,&path);
        if(l.focus!=SystemInfo)stroke(2,24,w-2,24,faded(hot,151),.6f);
    }
    void terminalHeader(const wstring& title,const wstring& tag,Color tagColor){
        float end=181+moreX;
        auto head=skin->title;
        float width=end-head.x;
        float badge=tag.empty()?0.f:std::min(width*.37f,textWidth(tag,10.5f,skin->fonts[Skin::Digits].c_str())+2);
        bool stacked=textWidth(title,9,skin->fonts[head.font].c_str(),faceStyle(head.font))+badge+5>width;
        if(stacked){head.y=7;head.size=10.5f;badge=width;}
        head.width=stacked?width:width-badge-4;
        field(head,title,end);
        if(moreY){
            float center=94+moreX/2;
            type(format(L"[ %03u ]",unsigned(l.focus)+1),center-32,13,64,11,ice,Skin::Digits,1);
            for(int i=-1;i<=1;i+=2)for(int j=0;j<9;j++){
                float x=center+i*(36+4*j);
                stroke(x,12,x+1,12,hot,.7f);
            }
        }
        type(tag,end-badge,stacked?17.f:13.f,badge,10.5f,tagColor,Skin::Digits,2);
    }
    void terminalScope(float cx,float cy,float radius){
        auto save=g.Save();
        float x=8,w=172+moreX,t=cy-radius-2,h=2*radius+4;
        g.SetClip(RectF(x,t,w,h),CombineModeIntersect);
        art(Skin::PlotArt,x,t,w,h);
        const float step=radius/(moreY?6:3);
        for(int i=-int(w/step/2);i<=int(w/step/2);i++){
            float px=cx+step*i;
            stroke(px,t,px,t+h,faded(mint,i?112:216),.55f);
            stroke(px,t+h-3,px,t+h,hot,.8f);
        }
        for(int i=-int(radius/step+.1f);i<=int(radius/step+.1f);i++){
            float py=cy+step*i;
            stroke(x,py,x+w,py,faded(mint,i?112:216),.55f);
            stroke(x,py,x+3,py,hot,.8f);
        }
        // Degree graduations on the polar plot, with a long index at north.
        Pen circle(faded(hot,166),.6f);
        g.DrawEllipse(&circle,cx-radius,cy-radius,radius*2,radius*2);
        for(int i=0;i<360;i+=moreY?3:10){
            float a=i*.017453293f,dx=sinf(a),dy=-cosf(a),r=radius-(i%30?1.7f:4);
            stroke(cx+dx*r,cy+dy*r,cx+dx*radius,cy+dy*radius,i?hot:red,.7f);
        }
        g.Restore(save);
    }
    // Perspective mesh in the weather tile, inspired by the 4054 fly-by demo.
    void terrainMesh(float x,float y,float w,float h){
        auto save=g.Save();
        g.SetClip(RectF(x,y,w,h),CombineModeIntersect);
        PointF previous[25];
        for(int j=0;j<=11;++j){
            float z=1.f/(1+.24f*(11-j));
            PointF row[25];
            for(int i=0;i<=24;++i){
                float a=(i-12)/12.f;
                float peak=std::max(0.f,1-std::abs(a-.45f+.028f*j)*2.6f)*std::max(0.f,1-std::abs(j-5)*.18f);
                row[i]={x+w*(.40f+a*z*1.34f),y+h*(z-.43f*peak*(1+.17f*sinf(i*1.5f)))};
            }
            Pen pen(faded(mint,BYTE(128+10*j)),.60f);
            g.DrawLines(&pen,row,25);
            for(int i=0;i<=24;i++){
                if(j)g.DrawLine(&pen,previous[i],row[i]);
                previous[i]=row[i];
            }
        }
        g.Restore(save);
    }
    void terminalReadout(const Reading& r,bool weather){
        if(weather)type(config.place.name,8,38,171,12,mint,Skin::Digits,2);
        art(Skin::ReadoutArt,0,0,188,165);
        auto number=skin->number;
        if(r.unit.empty()&&!r.percent)number.width=176;
        field(number,r.digits,180);
        field(skin->unit,r.percent?L"%":r.unit,180);
        if(weather)terrainMesh(7,94,174,39);
        else{
            stroke(9,120,179,120,mint,.7f);
            for(int i=0;i<=40;i++)stroke(9+i*4.25f,120,9+i*4.25f,i%5?116:112,hot,.65f);
            if(r.percent){
                float p=9+1.7f*float(std::clamp(r.value,0.,100.));
                polygon({{p-3,124},{p+3,124},{p,120}},red);
            }
        }
        stroke(6,136,182,136,mint,.6f);
        type(r.detail,8,149,65,11,hot,Skin::Body);
        type(r.note,74,149,106,12,ink(Skin::Paper),Skin::Digits,2);
    }
    void terminalCell(float x,float y,float w,int i,Card d){
        auto state=g.Save();
        g.TranslateTransform(x,y);g.SetClip(RectF(0,0,w,41),CombineModeIntersect);
        art(Skin::SideArt,0,0,w,41);
        Color key=d.alert?red:hot;
        Color value=d.alert?red:ink(Skin::Paper);
        if(i)stroke(7,0,7,4,mint,.6f);
        if(i+1<l.sideCount())stroke(7,14,7,41,faded(mint,148),.6f);
        Pen pen(key,.65f);
        if(i%2)g.DrawEllipse(&pen,2.f,4.f,10.f,10.f);
        else g.DrawRectangle(&pen,2.f,4.f,10.f,10.f);
        type(std::to_wstring(i+1),2,9,10,8.5f,key,Skin::Digits,1);
        type(d.title,16,9,w-17,10.3f,key,Skin::Body);
        float units=d.unit.empty()?0.f:std::min(w*.36f,5+float(d.unit.size())*5.7f);
        type(d.value,15,26,w-16-units,17,value,Skin::Digits);
        type(d.unit,w-units-1,28,units,10.5f,key,Skin::Digits,2);
        if(d.percent>=0){
            float p=float(std::clamp(d.percent/100,0.,1.));
            for(int k=0;k<24;k++){
                float a=16+k*(w-17)/24;
                stroke(a,37,a,k<p*24?33:36,key,.92f);
            }
        }
        g.Restore(state);
    }
    void terminalMeter(const Reading& r,bool secondary){
        float x=l.left(),end=l.right(),a=x+93,b=end-62;
        bandArt(8);
        type(secondary?r.title:config.tr(L"SYSTEM STATUS"),x+2,22,87,11,hot,Skin::Title);
        type(!r.volumeName.empty()?r.volumeName:r.shortName,x+2,39,87,12,mint,Skin::Digits);
        stroke(a,35,b,35,hot,.7f);
        for(int i=0;i<=50;i++){
            float pos=a+(b-a)*i/50;
            stroke(pos,35,pos,i%5?38:41,mint,.6f);
            if(i*2<r.value)stroke(pos,19,pos,32,hot,1);
        }
        type(r.digits+L"%",b+3,30,57,17,ink(Skin::Paper),Skin::Digits,2);
    }
    void terminalTrace(Metric id){
        const auto& r=model.sample[id];
        const auto& values=model.history[id];
        float x=l.left()+3,a=x+86,b=l.right()-4;
        bandArt();
        type(r.shortName+config.tr(L" / 30s"),x,243,81,11,hot,Skin::Body);
        type(r.digits+L" "+r.unit,x,261,82,15,ink(Skin::Paper),Skin::Digits);
        for(int j=0;j<=4;j++)stroke(a,236+j*8,b,236+j*8,faded(mint,90),.55f);
        for(int i=0;i<=30;i++){
            float p=a+i*(b-a)/30;
            stroke(p,i%5?250:236,p,i%5?254:268,faded(mint,135),.55f);
        }
        double high=r.percent?100:values.empty()?1:std::max(1.,*std::max_element(values.begin(),values.end())*1.1);
        PointF pts[30];
        int count=int(std::min<size_t>(30,values.size()));
        for(int i=0;i<count;i++){
            float level=float(std::clamp(values[values.size()-count+i]/high,0.,1.));
            pts[i]={b-(b-a)*(count-1-i)/29,268-32*level};
        }
        Pen pen(ink(Skin::Paper),.95f);
        if(count>1)g.DrawLines(&pen,pts,count);
        if(count)box(b-1.4f,pts[count-1].Y-1.4f,2.8f,2.8f,red);
    }
