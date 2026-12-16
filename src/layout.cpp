#include "hud.hpp"
#include <shellscalingapi.h>
#include <numeric>

namespace hud {
static bool contains(const vector<Metric>& v,Metric id) {
    return std::find(v.begin(),v.end(),id)!=v.end();
}
bool Layout::shows(Metric id) const {
    auto has=[&](const Panel& p){return p.focus==id || p.graph==id || p.meter==id || contains(p.side,id);};
    return panels.empty()?has(*this):std::any_of(strips.begin(),strips.end(),has) ||
                                     std::any_of(panels.begin(),panels.end(),has);
}

// Only use the current sample, cached feeds and existing 30-sample history.
// The detail column moves with the primary reading and takes no slots if empty.
void Model::details(Panel& p,const Config& c) const {
    if(p.sideCount()>=2 || p.focus==Count)return;
    auto add=[&](const wstring& title,wstring value,wstring unit=L""){
        if(!value.empty() && p.sideCount()<4)p.details.push_back({c.tr(title),std::move(value),std::move(unit)});
    };
    const auto id=p.focus;
    const auto& r=sample[id];
    if(id==Weekly || id==Weather){
        if(sample.week.empty())return;
        auto day=sample.week.front();
        if(id==Weekly)for(const auto& d:sample.week){
            day.high=std::max(day.high,d.high);
            day.low=std::min(day.low,d.low);
            day.rain=std::max(day.rain,d.rain);
        }
        auto unit=c.fahrenheit?L"°F":L"°C";
        add(id==Weekly?L"7d HIGH":L"HIGH",std::to_wstring(c.degrees(day.high)),unit);
        add(id==Weekly?L"7d LOW":L"LOW",std::to_wstring(c.degrees(day.low)),unit);
        if(day.rain>=0)add(id==Weekly?L"7d RAIN":L"RAIN",std::to_wstring(day.rain),L"%");
    }else if(id==Aircraft){
        if(!air.feed.ok || air.status(GetTickCount64()))return;
        for(size_t i=0;i<air.feed.planes.size() && p.details.size()<3;i++){
            const auto& plane=air.feed.planes[i];
            if(i!=air.index && !plane.call.empty())add(plane.call,format(L"%.1f",plane.miles),c.tr(L"MI"));
        }
    }else if(id==SystemInfo){
        for(const auto& row:sample.info.rows)
            if(row.key==L"BLD" || row.key==L"THR" || row.key==L"RATE")add(row.key,row.value);
    }else if((id==Disk || id==Ram) && r.capacityGiB>0){
        auto size=[&](const wchar_t* key,double gib){
            if(gib>=1024)add(key,format(L"%.2f",gib/1024),L"TiB");
            else add(key,format(gib>=100?L"%.0f":L"%.1f",gib),L"GiB");
        };
        size(L"TOTAL",r.capacityGiB);
        size(L"USED",r.capacityGiB*r.value/100);
        size(L"FREE",r.capacityGiB*(1-r.value/100));
    }else if(history[id].size()>=2 && (id==Cpu||id==Gpu||id==Rx||id==Tx||id==Processes||id==Audio)){
        const auto& values=history[id];
        auto stat=[&](const wchar_t* title,double value){
            if(id==Rx || id==Tx){
                Reading rate;
                traffic(rate,value,id==Rx);
                add(title,rate.digits,rate.unit);
            }else add(title,format(L"%.0f",value),r.unit);
        };
        auto limits=std::minmax_element(values.begin(),values.end());
        if(id!=Cpu)stat(L"30s PEAK",*limits.second);
        stat(L"30s AVG",std::accumulate(values.begin(),values.end(),0.)/values.size());
        stat(L"30s MIN",*limits.first);
    }
}

void Model::arrange(const Config& c){
    auto& cells=layout.panels;
    auto& bars=layout.strips;
    const auto grid=layout.grid;
    cells.clear();bars.clear();
    if(grid.capacity()<=1){layout.order.clear();return;}
    unsigned used=0;
    auto available=[&](Metric id){
        if(id==Count || !c.on(id) || (used&bit(id)))return false;
        if(id==SystemInfo)return !sample.info.rows.empty();
        if(id==Weekly)return !sample.week.empty();
        return id==Aircraft || !sample[id].digits.empty();
    };
    auto promote=[&](Metric id){
        if(int(cells.size())==grid.capacity() || !available(id))return;
        cells.emplace_back().focus=id;
        used|=bit(id);
    };
    promote(layout.focus);
    for(auto id:{Aircraft,SystemInfo,Weekly,Weather})promote(id);
    constexpr Metric compact[]{Ram,Disk,Rx,Tx,Cpu,Gpu,Battery,Audio,Processes,Idle};
    for(auto id:compact)promote(id);
    if(cells.empty())cells.emplace_back();
    if(layout.order.size()!=cells.size() || !c.shuffle){
        layout.order.resize(cells.size());
        std::iota(layout.order.begin(),layout.order.end(),0);
        layout.stripOffset=0;
    }
    // Claim sources only once across all bar positions. A second graph can
    // show another signal without duplicating any primary or side reading.
    auto pick=[&](Metric preferred,bool percent){
        auto eligible=[&](Metric id){return available(id) && (percent?sample[id].percent:id!=Disk);};
        if(eligible(preferred)){used|=bit(preferred);return preferred;}
        for(auto id:compact)if(eligible(id)){used|=bit(id);return id;}
        return Count;
    };
    auto addBar=[&](bool meter){
        if(meter?!c.meter:!c.graph)return false;
        auto source=pick(meter?layout.meter:layout.graph,meter);
        if(source==Count)return false;
        auto& bar=bars.emplace_back();
        if(meter)bar.meter=source;
        else bar.graph=source;
        return true;
    };
    addBar(true);
    addBar(false);
    if(c.launches && strip.visible())bars.emplace_back().launch=true;
    if(c.nowPlaying && sample.song.available())bars.emplace_back().music=true;
    while(grid.rows>1 && int(bars.size())<grid.columns){
        bool preferMeter=(bars.size()%2)==0;
        if(!addBar(preferMeter) && !addBar(!preferMeter))break;
    }
    if(!bars.empty()){
        std::rotate(bars.begin(),bars.begin()+layout.stripOffset%bars.size(),bars.end());
        for(size_t i=0;i<bars.size();++i){
            int col=int(i)%grid.columns;
            bars[i].innerLeft=col>0;
            bars[i].innerRight=col<grid.columns-1;
        }
    }
    // Compact data uses the remaining narrow slots. If a column would
    // otherwise be bare, draw context for its own instrument instead.
    size_t n=0;
    auto add=[&](Metric id){
        if(n>=cells.size()*4 || !available(id))return;
        cells[n++%cells.size()].side.push_back(id);
        used|=bit(id);
    };
    for(auto id:layout.side)add(id);
    for(auto id:compact)add(id);
    vector<Panel> ordered(cells.size());
    for(size_t i=0;i<cells.size();++i){
        auto& p=cells[layout.order[i]];
        p.compact=true;
        if(grid.capacity()>2)details(p,c);
        p.flip=layout.flip!=bool(i%2);
        int x=int(i)%grid.columns;
        if(grid.corner&1)x=grid.columns-1-x;
        p.innerLeft=x>0;
        p.innerRight=x<grid.columns-1;
        ordered[i]=std::move(p);
    }
    cells.swap(ordered);
    // Pack a frame with no side readings at its natural width. Keep the
    // same 13-unit gutter and anchor any unused area at the far edge.
    for(int first=0;first<int(cells.size());first+=grid.columns){
        float offset=0;
        for(int i=first;i<std::min(first+grid.columns,int(cells.size()));++i){
            auto& p=cells[i];
            bool reverse=grid.corner&1;
            float saved=p.sideCount()?0:p.right()-p.left()-Panel::instrument;
            p.shift=reverse?offset+saved:-offset;
            offset+=saved;
        }
    }
}
Metric Layout::choose(const vector<Metric>& pool,Metric old){
    if(pool.empty()) return Count;
    if(pool.size()==1) return pool.front();
    auto n=pool[random(int(pool.size()))];
    if(n==old) {
        auto i=std::find(pool.begin(),pool.end(),old)-pool.begin();
        n=pool[(i+1+random(int(pool.size())-1))%pool.size()];
    }
    return n;
}
void Layout::settle(Tick now) {
    moveAt=now+delay(grid.capacity()>1?2:3);focusAt=now+delay(5);
    graphAt=now+delay(10);meterAt=now+delay(8);
}
bool Layout::update(const Config& c,const Sample& sample,Tick now,bool next) {
    vector<Metric> pool,percent,live,small;
    // The text summary belongs only in the full instrument, never a graph or side cell.
    if(c.on(SystemInfo)&&!sample.info.rows.empty())pool.push_back(SystemInfo);
    if(c.on(Weekly)&&!sample.week.empty())pool.push_back(Weekly);
    for(Metric id:{Cpu,Ram,Disk,Rx,Tx,Gpu,Battery,Processes,Audio,Idle,Weather}){
        if(!c.on(id)||sample[id].digits.empty()) continue;
        pool.push_back(id);
        if(sample[id].percent) percent.push_back(id);
        if(id!=Weather) {
            small.push_back(id);
            if(id!=Disk) live.push_back(id);
        }
    }
    if(c.on(Aircraft))pool.push_back(Aircraft);
    if(!c.graph) live.clear();
    if(!c.meter) percent.clear();
    if(!contains(pool,focus)) {
        focus=pool.empty()?Count:pool.front();
        queue.clear();
    }
    if(!contains(percent,meter))meter=percent.empty()?Count:percent.front();
    if(!contains(live,graph))graph=live.empty()?Count:live.front();
    if(!c.shuffle) {flip=bands=false;side.clear();}
    side.erase(std::remove_if(side.begin(),side.end(),[&](Metric id){return !contains(small,id);}),side.end());
    for(Metric id:{Ram,Disk,Rx,Tx,Cpu,Gpu,Battery,Audio,Processes,Idle})
        if(side.size()<4 && contains(small,id) && !contains(side,id))side.push_back(id);
    if(intervalSeconds!=c.switchSeconds){
        intervalSeconds=c.switchSeconds;
        settle(now);
    }
    if(held && !next) return false;
    if(next || now>=focusAt) {
        focusAt=now+delay(5+random(3));
        if(pool.size()<2)return false;
        while(!queue.empty() && (!contains(pool,queue.back())||queue.back()==focus))queue.pop_back();
        if(queue.empty()){
            queue=pool;
            std::shuffle(queue.begin(),queue.end(),rng);
            if(queue.back()==focus)std::swap(queue.front(),queue.back());
        }
        focus=queue.back();queue.pop_back();
        return true;
    }
    if(c.shuffle && now>=moveAt){
        if(order.size()>1 && grid.capacity()>1){
            moveAt=now+delay(2+random(2));
            int count=int(order.size()),a=random(count);
            int b=(a+1+random(count-1))%count;
            std::swap(order[a],order[b]);
            if(random(3)==0)flip=!flip;
            if(random(2))++stripOffset;
            return true;
        }
        moveAt=now+delay(3+random(3));
        vector<int> choices;
        if(side.size()>1)choices.push_back(0);
        if(!side.empty())choices.push_back(1);
        if(graph!=Count && meter!=Count)choices.push_back(2);
        if(small.size()>side.size())choices.push_back(3);
        if(choices.size()>1)choices.erase(std::remove(choices.begin(),choices.end(),lastMove),choices.end());
        if(choices.empty())return false;
        lastMove=choices[random(int(choices.size()))];
        if(lastMove==0) {
            int i=random(int(side.size())),j=(i+1+random(int(side.size())-1))%side.size();
            std::swap(side[i],side[j]);
        }else if(lastMove==1)flip=!flip;
        else if(lastMove==2)bands=!bands;
        else{
            vector<Metric> waiting;
            for(auto id:small)if(!contains(side,id))waiting.push_back(id);
            side[random(int(side.size()))]=choose(waiting,Count);
        }
        return true;
    }
    if(now>=meterAt) {
        meterAt=now+delay(8+random(5));
        auto old=meter;meter=choose(percent,meter);
        return old!=meter;
    }
    if(now>=graphAt) {
        graphAt=now+delay(9+random(5));
        auto old=graph;graph=choose(live,graph);
        return old!=graph;
    }
    return false;
}
void Model::showSystemInfo(Tick now){
    if(sample.info.rows.empty())return;
    layout.focus=SystemInfo;
    layout.focusAt=now+layout.delay(6);
    firstRow=0;
    nextRowAt=now+4000;
}

void Model::showWeekly(Tick now){
    if(sample.week.empty())return;
    layout.focus=Weekly;
    layout.focusAt=now+layout.delay(6);
}

void Model::showAircraft(Tick now){
    layout.focus=Aircraft;
    layout.focusAt=now+layout.delay(6);
    air.advance(now,true);
}

bool Model::update(const Config& c,Sample input,Tick now,bool record,bool next) {
    const bool wasAircraft=layout.shows(Aircraft);
    air.select(c.aircraftPlace);
    bool driveChanged=false;
    if(c.on(Disk) && !input.drives.empty()){
        auto& drives=input.drives;
        auto selected=std::find_if(drives.begin(),drives.end(),[&](auto& d){return d.shortName==driveId;});
        bool visible=layout.shows(Disk);
        if(selected==drives.end()){
            selected=drives.begin();
            driveAt=now+driveInterval;
        }else if(visible && !layout.held && now>=driveAt){
            if(++selected==drives.end())selected=drives.begin();
            driveAt=now+driveInterval;
        }
        driveChanged=visible && !driveId.empty() && driveId!=selected->shortName;
        if(driveId!=selected->shortName)history[Disk].clear();
        driveId=selected->shortName;
        input[Disk]=*selected;
    }else driveId.clear();
    for(int i=0;i<Count;i++){
        auto id=Metric(i);
        if(!c.on(id))input[i]={};
        if(input[i].digits.empty()){history[i].clear();continue;}
        if(record){
            history[i].push_back(input[i].value);
            if(history[i].size()>30)history[i].pop_front();
        }
    }
    if(!history[Cpu].empty())input[Cpu].note=format(L"%.0f%%",*std::max_element(history[Cpu].begin(),history[Cpu].end()));
    // Translate the display copy only. Cached samples, hardware identifiers
    // and user-assigned drive labels stay intact across language changes.
    for(int i=0;i<Count;i++){
        auto& r=input[i];
        if(r.digits.empty())continue;
        if(!c.decorativeJapanese)r.decoration.clear();
        if(c.language==Language::English)continue;
        r.title=c.tr(r.title);
        if(i==Disk){
            if(r.unnamedDrive)r.volumeName=c.tr(L"Local disk");
            r.sideTitle=r.shortName+L" "+r.volumeName;
            r.detail=r.shortName+L" "+c.tr(L"FREE");
        }else{
            r.shortName=c.tr(r.shortName);
            r.sideTitle=c.tr(r.sideTitle);
            r.detail=c.tr(r.detail);
            r.note=c.tr(r.note);
            if(i==Idle)r.unit=r.sideUnit=c.tr(r.unit);
        }
    }
    if(!c.nowPlaying)input.song={};
    if(!input.song.available() || sample.song.title!=input.song.title || sample.song.artist!=input.song.artist){
        levels.clear();songSince=now;
    }
    if(record && input.song.available()){
        levels.push_back(input.song.peak);
        if(levels.size()>12)levels.pop_front();
    }
    if(!c.on(SystemInfo))input.info={};
    if(!c.on(Weekly))input.week.clear();
    const bool entering=!layout.shows(SystemInfo)||input.info.rows.size()!=sample.info.rows.size();
    const bool enabled=sample.info.rows.empty()&&!input.info.rows.empty();
    sample=std::move(input);
    bool moved=layout.update(c,sample,now,next);
    if(enabled && !layout.held && !next && layout.focus!=SystemInfo && layout.focus!=Aircraft){
        showSystemInfo(now);
        moved=true;
    }
    arrange(c);
    if(layout.shows(Aircraft)){
        auto index=air.index;
        air.advance(now,!wasAircraft);
        if(index!=air.index && layout.grid.capacity()>2)arrange(c);
    }
    if(!layout.shows(SystemInfo) || entering || sample.info.rows.size()<=SystemSummary::visible){
        firstRow=0;
        nextRowAt=now+4000;
    }else if(record && !moved && !driveChanged && now>=nextRowAt){
        firstRow=(firstRow+1)%sample.info.rows.size();
        nextRowAt=now+3000;
    }
    return moved||driveChanged;
}

Grid fitGrid(const Screen& screen,const Config& c){
    const auto& a=screen.work;
    int w=a.right-a.left,h=a.bottom-a.top;
    int cell=std::min({MulDiv(320*c.scale,screen.dpi,9600),w,h});
    if(cell<=0)return {};
    Grid grid{cell,std::clamp(c.columns,1,std::min(maxGrid,w/cell)),
                   std::clamp(c.rows,1,maxGrid),c.corner};
    while(grid.rows>1 && grid.height()>h)--grid.rows;
    return grid;
}
RECT anchor(RECT work,int width,int height,int corner,int margin){
    int mx=std::clamp(margin,0,std::max(0,int(work.right-work.left-width)/2));
    int my=std::clamp(margin,0,std::max(0,int(work.bottom-work.top-height)/2));
    int x=(corner&1)?work.right-mx-width:work.left+mx;
    int y=(corner&2)?work.bottom-my-height:work.top+my;
    return {x,y,x+width,y+height};
}
static BOOL CALLBACK monitorCallback(HMONITOR m,HDC,LPRECT,LPARAM ptr){
    MONITORINFOEXW info{};
    info.cbSize=sizeof(info);
    UINT x=96,y=96;
    if(GetMonitorInfoW(m,&info)){
        GetDpiForMonitor(m,MDT_EFFECTIVE_DPI,&x,&y);
        reinterpret_cast<vector<Screen>*>(ptr)->push_back({info.szDevice,info.rcWork,x,(info.dwFlags&MONITORINFOF_PRIMARY)!=0});
    }
    return TRUE;
}
vector<Screen> screens(){
    vector<Screen> list;
    EnumDisplayMonitors(nullptr,nullptr,monitorCallback,reinterpret_cast<LPARAM>(&list));
    std::stable_partition(list.begin(),list.end(),[](auto& m){return m.primary;});
    return list;
}
}
