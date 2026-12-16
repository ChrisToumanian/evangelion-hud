#include "hud.hpp"
#include <roapi.h>
#include <winstring.h>
#include <asyncinfo.h>
#include <wrl/client.h>

namespace hud {
using Microsoft::WRL::ComPtr;

// MinGW provides WinRT's base interfaces but not Windows.Media.Control.
// These are the read-only prefixes of the SDK interfaces, in ABI order
// (windows.media.control.idl, Windows.Foundation.UniversalApiContract v7).
namespace media {
template<class T> struct Operation : IInspectable {
    virtual HRESULT STDMETHODCALLTYPE put_Completed(IUnknown*)=0;
    virtual HRESULT STDMETHODCALLTYPE get_Completed(IUnknown**)=0;
    virtual HRESULT STDMETHODCALLTYPE GetResults(T**)=0;
};
template<class T> struct Reference : IInspectable {
    virtual HRESULT STDMETHODCALLTYPE get_Value(T*)=0;
};
struct Properties : IInspectable {
    virtual HRESULT STDMETHODCALLTYPE get_Title(HSTRING*)=0;
    virtual HRESULT STDMETHODCALLTYPE get_Subtitle(HSTRING*)=0;
    virtual HRESULT STDMETHODCALLTYPE get_AlbumArtist(HSTRING*)=0;
    virtual HRESULT STDMETHODCALLTYPE get_Artist(HSTRING*)=0;
};
struct Timeline : IInspectable {
    virtual HRESULT STDMETHODCALLTYPE get_StartTime(INT64*)=0;
    virtual HRESULT STDMETHODCALLTYPE get_EndTime(INT64*)=0;
    virtual HRESULT STDMETHODCALLTYPE get_MinSeekTime(INT64*)=0;
    virtual HRESULT STDMETHODCALLTYPE get_MaxSeekTime(INT64*)=0;
    virtual HRESULT STDMETHODCALLTYPE get_Position(INT64*)=0;
    virtual HRESULT STDMETHODCALLTYPE get_LastUpdatedTime(INT64*)=0;
};
struct Playback : IInspectable {
    virtual HRESULT STDMETHODCALLTYPE get_Controls(IInspectable**)=0;
    virtual HRESULT STDMETHODCALLTYPE get_PlaybackStatus(INT32*)=0;
    virtual HRESULT STDMETHODCALLTYPE get_PlaybackType(IInspectable**)=0;
    virtual HRESULT STDMETHODCALLTYPE get_AutoRepeatMode(IInspectable**)=0;
    virtual HRESULT STDMETHODCALLTYPE get_PlaybackRate(Reference<double>**)=0;
};
struct Session : IInspectable {
    virtual HRESULT STDMETHODCALLTYPE get_SourceAppUserModelId(HSTRING*)=0;
    virtual HRESULT STDMETHODCALLTYPE TryGetMediaPropertiesAsync(Operation<Properties>**)=0;
    virtual HRESULT STDMETHODCALLTYPE GetTimelineProperties(Timeline**)=0;
    virtual HRESULT STDMETHODCALLTYPE GetPlaybackInfo(Playback**)=0;
};
struct Manager : IInspectable {
    virtual HRESULT STDMETHODCALLTYPE GetCurrentSession(Session**)=0;
};
struct Factory : IInspectable {
    virtual HRESULT STDMETHODCALLTYPE RequestAsync(Operation<Manager>**)=0;
};
constexpr IID factoryId{0x2050c4ee,0x11a0,0x57de,{0xae,0xd7,0xc9,0x7c,0x70,0x33,0x82,0x45}};
constexpr wchar_t managerName[]=L"Windows.Media.Control.GlobalSystemMediaTransportControlsSessionManager";

template<class T> wstring read(T* obj,HRESULT (STDMETHODCALLTYPE T::*getter)(HSTRING*)){
    HSTRING h=nullptr;
    if(FAILED((obj->*getter)(&h))||!h)return {};
    UINT32 n=0;
    auto p=WindowsGetStringRawBuffer(h,&n);
    wstring value(p,std::min<UINT32>(n,512));
    WindowsDeleteString(h);
    for(auto& ch:value)if(ch<32)ch=L' ';
    const auto first=value.find_first_not_of(L' ');
    if(first==wstring::npos)return {};
    return value.substr(first,value.find_last_not_of(L' ')-first+1);
}

// Check completion on the existing sensor tick. Do not wait for a player,
// block the overlay, or install callbacks which can outlive the worker.
template<class T> struct Pending {
    ComPtr<Operation<T>> task;
    Tick started=0;
    Operation<T>** begin(Tick now){started=now;return task.ReleaseAndGetAddressOf();}
    void clear(){
        ComPtr<IAsyncInfo> info;
        if(task && SUCCEEDED(task.As(&info)))info->Cancel();
        task.Reset();
    }
    HRESULT finish(ComPtr<T>& out,Tick now){
        ComPtr<IAsyncInfo> info;
        AsyncStatus state=Error;
        if(task && SUCCEEDED(task.As(&info)) && SUCCEEDED(info->get_Status(&state))){
            if(state==Started && now-started<5000)return E_PENDING;
            if(state==Started)info->Cancel();
        }
        auto hr=state==Completed?task->GetResults(out.ReleaseAndGetAddressOf()):E_FAIL;
        task.Reset();
        return SUCCEEDED(hr)&&out?S_OK:E_FAIL;
    }
};

void readTime(Session* session,Playback* playback,Song& song){
    ComPtr<Timeline> time;
    if(FAILED(session->GetTimelineProperties(&time))||!time)return;
    INT64 start=0,end=0,pos=0,updated=0;
    if(FAILED(time->get_StartTime(&start))||FAILED(time->get_EndTime(&end))||
       FAILED(time->get_Position(&pos))||end<=start||pos<start||pos>end)return;
    constexpr double second=10000000.;
    const double length=(double(end)-double(start))/second;
    if(length<1||length>7*86400)return;
    double elapsed=(double(pos)-double(start))/second;
    if(SUCCEEDED(time->get_LastUpdatedTime(&updated)) && updated>0){
        FILETIME ft{};GetSystemTimeAsFileTime(&ft);
        auto utc=(Tick(ft.dwHighDateTime)<<32)|ft.dwLowDateTime;
        double rate=1;
        ComPtr<Reference<double>> value;
        if(SUCCEEDED(playback->get_PlaybackRate(&value))&&value)value->get_Value(&rate);
        if(utc>Tick(updated)&&rate>0&&rate<=16)elapsed+=double(utc-Tick(updated))*rate/second;
    }
    song.position=std::clamp(elapsed,0.,length);
    song.duration=length;
}
}

struct MediaReader::Impl {
    HRESULT apartment=RoInitialize(RO_INIT_MULTITHREADED);
    ComPtr<media::Manager> manager;
    media::Pending<media::Manager> connection;
    media::Pending<media::Properties> metadata;
    Tick retryAt=0,refreshAt=0;
    wstring source,title,artist;
    void forget(){
        metadata.clear();
        source.clear();title.clear();artist.clear();refreshAt=0;
    }
    ~Impl(){
        forget();connection.clear();manager.Reset();
        if(SUCCEEDED(apartment))RoUninitialize();
    }
    bool connect(Tick now){
        if(manager)return true;
        if(FAILED(apartment)||now<retryAt)return false;
        if(!connection.task){
            HSTRING name=nullptr;
            ComPtr<media::Factory> factory;
            HRESULT hr=WindowsCreateString(media::managerName,UINT32(std::size(media::managerName)-1),&name);
            if(SUCCEEDED(hr))hr=RoGetActivationFactory(name,media::factoryId,reinterpret_cast<void**>(factory.GetAddressOf()));
            WindowsDeleteString(name);
            if(FAILED(hr)||!factory||FAILED(factory->RequestAsync(connection.begin(now)))){
                retryAt=now+60000;return false;
            }
        }
        const auto hr=connection.finish(manager,now);
        if(hr!=S_OK&&hr!=E_PENDING)retryAt=now+60000;
        return hr==S_OK;
    }
    Song poll(Tick now){
        if(!connect(now))return {};
        ComPtr<media::Session> session;
        if(FAILED(manager->GetCurrentSession(&session))){
            forget();manager.Reset();retryAt=now+5000;return {};
        }
        ComPtr<media::Playback> playback;
        constexpr INT32 playing=4;
        INT32 state=0;
        if(!session||FAILED(session->GetPlaybackInfo(&playback))||!playback||
           FAILED(playback->get_PlaybackStatus(&state))||state!=playing){
            forget();return {};
        }
        auto app=media::read(session.Get(),&media::Session::get_SourceAppUserModelId);
        if(source!=app){forget();source=std::move(app);}
        if(!metadata.task&&now>=refreshAt){
            if(FAILED(session->TryGetMediaPropertiesAsync(metadata.begin(now)))){
                forget();return {};
            }
            refreshAt=now+3000;
        }
        if(metadata.task){
            ComPtr<media::Properties> properties;
            const auto hr=metadata.finish(properties,now);
            if(hr==S_OK){
                title=media::read(properties.Get(),&media::Properties::get_Title);
                artist=media::read(properties.Get(),&media::Properties::get_Artist);
                if(artist.empty())artist=media::read(properties.Get(),&media::Properties::get_AlbumArtist);
            }else if(hr!=E_PENDING){forget();return {};}
        }
        if(title.empty())return {};
        Song song{title,artist};
        media::readTime(session.Get(),playback.Get(),song);
        return song;
    }
};
MediaReader::MediaReader():impl(new Impl){}
MediaReader::~MediaReader()=default;
Song MediaReader::poll(Tick now){return impl->poll(now);}

wstring playbackTime(double seconds){
    if(!std::isfinite(seconds)||seconds<0||seconds>7*86400)return L"";
    int s=int(seconds);
    return s>=3600?format(L"%d:%02d:%02d",s/3600,s/60%60,s%60):format(L"%02d:%02d",s/60,s%60);
}
}
