#include "hud.hpp"

namespace hud {
void FlightGrid::select(const Place& p){
    if(!matches(p)){
        feed={};stamp={};upcoming.clear();
        refreshAt=rotateAt=index=0;
    }
    center=p;
}
bool FlightGrid::due(Tick now,bool visible)const{
    return visible && center.valid() && now>=refreshAt && now>=blockedUntil;
}
void FlightGrid::accept(AircraftFeed result,const Place& request,Tick now){
    // Rate limits apply to the connection even if the user changed cities.
    if(result.retrySeconds)
        blockedUntil=now+std::max(interval,Tick(result.retrySeconds)*1000);
    if(!matches(request))return;
    if(result.planes.size()>limit)result.planes.resize(limit);
    feed=std::move(result);
    upcoming.clear();
    // Start with the nearest report, then visit each remaining rank once.
    for(size_t i=1;i<feed.planes.size();++i)upcoming.push_back(i);
    std::shuffle(upcoming.begin(),upcoming.end(),rng);
    refreshAt=now+interval;
    index=0;rotateAt=now+highlight;
    if(feed.ok)GetLocalTime(&stamp);
}
void FlightGrid::advance(Tick now,bool entering){
    if(entering || !rotateAt || index>=feed.planes.size()){
        if(index>=feed.planes.size())index=0;
        rotateAt=now+highlight;
    }else if(now>=rotateAt && feed.planes.size()>1){
        // Shuffle ranks only, keeping the feed sorted for range and distance.
        if(upcoming.empty()){
            for(size_t i=0;i<feed.planes.size();++i)upcoming.push_back(i);
            std::shuffle(upcoming.begin(),upcoming.end(),rng);
            if(upcoming.back()==index)std::swap(upcoming.front(),upcoming.back());
        }
        index=upcoming.back();
        upcoming.pop_back();
        rotateAt=(now-rotateAt<highlight?rotateAt:now)+highlight;
    }
}
const wchar_t* FlightGrid::status(Tick now)const{
    if(now<blockedUntil)return L"Flight data rate limited";
    if(now>=refreshAt)return L"Checking air traffic…";
    if(!feed.ok)return L"Flight data unavailable";
    if(feed.planes.empty())return L"No aircraft reported";
    return nullptr;
}
}
