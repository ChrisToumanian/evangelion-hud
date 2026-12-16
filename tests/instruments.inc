// Deterministic tests use small provider-shaped records, never live services.
static string recordedFeed(const wchar_t* host,const wstring& path){
    if(!wcscmp(host,L"earthquake.usgs.gov"))
        return R"({"features":[{"geometry":{"coordinates":[-118.24,34.05,7.5]},"properties":{"mag":4.9,"time":1797433951000,"type":"earthquake","place":"Test"}},{"geometry":{"coordinates":[140,35,2]},"properties":{"mag":2.1,"time":1797433500000,"type":"earthquake"}},{"properties":{"time":0,"mag":7}}]})";
    if(!wcscmp(host,L"api.wxalerts.org"))return R"({"flashes":[[1797433951000,34.06,-118.245,2e-12],[1,34.06,-118.245,0],[]]})";
    if(!wcscmp(host,L"www.adsb.lol"))return "aircraft tracked and aircraft on the ground right now\"><dd>12400 · 900</dd>";
    if(!wcscmp(host,L"api.rainviewer.com"))return R"({"radar":{"past":[{"time":1797433951,"path":"//untrusted"},{"time":1797433951,"path":"/v2/radar/abc"}]}})";
    if(!wcscmp(host,L"tilecache.rainviewer.com"))return "corrupt";
    if(!wcscmp(host,L"api-v3.amtraker.com"))return R"({"5":[{"lat":34.05,"lon":-118.24,"trainNum":"5","routeName":"Western","trainState":"Active","updatedAt":"2026-12-16T07:10:00-08:00","velocity":18}]})";
    if(path.find(L"fuelsource.csv")!=wstring::npos)return "01:00,100,50,50,0,0,0,0,300,0,0,10,30,0\n02:00,,,,,,,,,,,,,\n";
    if(path.find(L"demand.csv")!=wstring::npos)return "01:00,1,2,600,\n02:00,700,700,,\n";
    if(path.find(L"weather")!=wstring::npos)return "{}";
    return "not json";
}
static int testInstruments(){
    Config c;c.place={L"Los Angeles",34.052,-118.243};
    Tick time=unixBase+1797433951;
    CHECK(!c.tones && c.priority && !c.on(Spectrum) && !c.on(Latency) && !c.on(Aprs) && !c.on(TopApps));
    CHECK(c.on(Radar)&&c.on(Moon)&&c.on(Health));
    for(auto& spec:channels){
        CHECK(&channel(spec.id)==&spec && extra(spec.feed) && spec.seconds>=1 && !bit(spec.id));
        CHECK(inMode(AllMode,spec.id));
        for(unsigned i=0;i<std::size(locales);i++){
            c.language=Language(i);CHECK(*c.tr(spec.name));
        }
    }
    c.language=Language::English;
    c.mode=SystemMode;CHECK(c.active().on(DiskIO)&&!c.active().on(Moon)&&!c.active().launches);
    c.mode=OrbitMode;CHECK(c.active().on(Moon)&&c.active().on(Satellites)&&!c.active().on(Rail));
    c.mode=EnvironmentMode;CHECK(c.active().on(Weather)&&c.active().on(Quakes)&&!c.active().on(Cpu));
    c.mode=RegionMode;CHECK(c.active().on(Rail)&&c.active().on(Marine)&&c.active().on(Repeater));
    c.mode=MarineMode;CHECK(c.active().on(Marine)&&c.active().on(Tides)&&c.active().on(Ocean)&&!c.active().on(Aircraft));
    c.mode=TrafficMode;CHECK(c.active().on(Marine)&&c.active().on(Aircraft)&&c.active().on(Rail)&&c.active().on(Road)&&!c.active().on(Weather));
    c.mode=RadioMode;CHECK(c.active().on(Repeater)&&c.active().on(HF)&&c.active().on(HamPass)&&!c.active().on(Marine)&&!c.active().on(Aprs));
    c.mode=AviationMode;CHECK(c.active().on(Aircraft)&&c.active().on(Metar)&&!c.active().on(Marine));
    c.mode=WeatherMode;CHECK(c.active().on(Weekly)&&c.active().on(Weather)&&c.active().on(Radar)&&!c.active().on(Quakes));
    c.mode=AstronomyMode;CHECK(c.active().on(Moon)&&c.active().on(Sidereal)&&!c.active().on(Satellites));
    c.mode=NetworkMode;CHECK(c.active().on(Rx)&&c.active().on(Adapter)&&!c.active().on(Gpu));
    c.mode=PowerMode;CHECK(c.active().on(GpuWatts)&&c.active().on(PowerGrid)&&!c.active().on(Ram));
    c.mode=GlobalMode;CHECK(c.active().on(TotalSats)&&c.active().on(WorldTime)&&!c.active().on(Road));
    c.mode=TimeMode;CHECK(c.active().on(Zulu)&&c.active().on(Position)&&!c.active().on(Weather));
    for(int i=0;i<ModeCount;++i){
        c.mode=Mode(i);
        auto selected=c.active();
        CHECK(selected.on(Clock)&&selected.on(LocalDate)&&selected.on(Uptime)&&selected.on(EventLog));
        CHECK(selected.launches==(i==AllMode||i==OrbitMode));
        CHECK(selected.nowPlaying==(i==AllMode||i==SystemMode));
        CHECK(selected.enabled.any() && (selected.enabled & ~c.enabled).none());
    }
    c.mode=AllMode;
    auto quakes=getViews(Quakes,c,time,recordedFeed);
    CHECK(quakes.size()==2 && quakes.at(TotalQuakes).headline==L"2" && quakes.at(Quakes).points.size()==1);
    CHECK(quakes.at(Quakes).warning && quakes.at(Quakes).alertUntil==time+900);
    auto light=getViews(Lightning,c,time,recordedFeed);
    CHECK(light.size()==1 && light.at(Lightning).points.size()==1 && light.at(Lightning).warning);
    CHECK(getViews(Lightning,c,time+1801,recordedFeed).empty());
    CHECK(getViews(Radar,c,time,recordedFeed).empty());
    CHECK(getViews(Rail,c,time,recordedFeed).at(Rail).points.size()==1);
    CHECK(getViews(TotalPlanes,c,time,recordedFeed).at(TotalPlanes).headline==L"12400");
    auto grid=getViews(PowerGrid,c,time,recordedFeed);
    CHECK(grid.at(PowerGrid).headline==L"600" && grid.at(Renewables).headline==L"40.0");
    auto aprs=aprsPositions("# comment\nTEST1>APRS:!3403.10N/11814.84W>270/023\n"
        "TEST2>APRS:@161514z3403.00N/11713.00W_090/008g010t068\n"
        "TEST3>APRS:=9960.00N/11814.84W>\nTEST4>APRS:!bad\n",c,time);
    CHECK(aprs.points.size()==2 && aprs.points.front().subtitle==L"MOBILE" && aprs.points.back().fields.size()==3);
    CHECK(aprs.points.back().fields.back().value==L"20");
    CHECK(columns("a,\"b,c\",7\r").at(1)=="b,c");
    for(auto id:{Repeater,Airfields,Peaks,RadioWx}){
        auto group=stationViews(id,c,time);
        CHECK(group.count(id)&&!group.at(id).points.empty());
        auto& all=group.at(id).points;
        CHECK(all.size()<=10 && std::is_sorted(all.begin(),all.end(),[](auto& a,auto& b){return a.miles<b.miles;}));
    }
    CHECK(!tile('t',c.place).empty()&&!continents().empty());
    Model model;auto& views=model.instruments;
    clocks(views,c.place,parseLaunchTime(L"2000-01-01T12:00:00Z"));CHECK(views[Julian].headline==L"2451545.00000");
    clocks(views,c.place,time);ephemeris(views,c.place,time);
    CHECK(views[Locator].headline==L"DM04vb" && views[GpsWeek].fields.back().value==L"18");
    CHECK(views[Moon].phase>78&&views[Moon].phase<90 && views[Moon].fields.size()==4);
    CHECK(views[Sun].phase>1&&views[Sun].phase<8 && views[Planets].points.size()>=2);
    CHECK(views[Meteors].deadline>time && views[Declination].headline.find(L"E")!=wstring::npos);
    CHECK(views[Daylight].phase< -22);
    OrbitCatalog catalog;
    CHECK(catalog.load("OBJECT_NAME,OBJECT_ID,EPOCH,MEAN_MOTION,ECCENTRICITY,INCLINATION,RA_OF_ASC_NODE,ARG_OF_PERICENTER,MEAN_ANOMALY,EPHEMERIS_TYPE,CLASSIFICATION_TYPE,NORAD_CAT_ID,ELEMENT_SET_NO,REV_AT_EPOCH,BSTAR,MEAN_MOTION_DOT,MEAN_MOTION_DDOT\n"
        "ISS (ZARYA),1998-067A,2026-12-16T05:23:27.484224,15.49891222,.0007036,51.6313,119.1403,134.0570,226.0999,0,U,25544,999,59997,.96173365E-4,.5017E-4,0\n")==1);
    PassData passes;catalog.passes(c.place,time,passes);
    CHECK(passes.series.at(HamPass).deadline>time && !passes.series.at(TotalSats).empty());
    views.insert(quakes.begin(),quakes.end());views.insert(grid.begin(),grid.end());
    views.insert(light.begin(),light.end());
    views[Repeater]=stationViews(Repeater,c,time).at(Repeater);
    views[Vram]=views[Renewables];views[DiskIO]=views[PowerGrid];
    views[Radar].frames.emplace_back(65536,0);views[Radar].times.push_back(time);views[Radar].range=40;
    views[Radar].kind=Instrument::Precipitation;
    model.layout.grid=Grid{320,2,2,0,true};Surface surface;
    CHECK(surface.resize(model.layout.grid));
    for(auto& pair:views){
        model.layout.focus=pair.first;model.layout.focusAt=999999;
        model.update(c,{},3333,false,false);
        CHECK(model.layout.shows(pair.first));
        std::set<Metric> distinct;
        for(auto& p:model.layout.panels){
            CHECK(distinct.insert(p.focus).second && p.sideCount()<=4);
            for(auto side:p.side)CHECK(side<Count);
        }
        surface.render(model,c);
        CHECK(surface.pixels[0]==0);
    }
    Instruments board;Settings settings;Config filtered;
    filtered.enabled.reset();filtered.enabled.set(EventLog);filtered.enabled.set(Zulu);
    for(int i=0;i<50;i++)board.note(L"TITLE",std::to_wstring(i),time);
    board.update(model,filtered,settings,111,L"");
    CHECK(board.events.size()==36 && views.count(EventLog));
    CHECK(views.at(EventLog).points.size()==36);
    Config empty;
    empty.setAllReadings(false);
    for(int size:{1,2}){
        model.layout.grid=Grid{320,size,size,0,false};
        CHECK(surface.resize(model.layout.grid));
        model.update(empty,{},4000,false,true);
        CHECK(model.layout.focus==Count && !model.layout.shows(EventLog) && model.layout.strips.empty());
        surface.render(model,empty);
        CHECK(std::all_of(surface.pixels,surface.pixels+surface.pixelCount(),[](auto pixel){return pixel==0;}));
    }
    return 0;
}
