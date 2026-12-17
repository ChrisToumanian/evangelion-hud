#include "hud.hpp"
#include <shlobj.h>

namespace hud {
namespace {
constexpr wchar_t argument[]=L"--startup";
constexpr wchar_t description[]=L"NORAD@home";
enum class State { Missing, Current, Moved, Conflict };

// Resolve the shortcut itself rather than storing a second flag in the
// portable JSON file. Only links made by the HUD may be changed or removed.
struct Link {
    HRESULT apartment=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    IShellLinkW* shell=nullptr;
    IPersistFile* file=nullptr;
    Link(){
        if(FAILED(apartment) && apartment!=RPC_E_CHANGED_MODE)return;
        if(SUCCEEDED(CoCreateInstance(CLSID_ShellLink,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&shell))))
            shell->QueryInterface(IID_PPV_ARGS(&file));
    }
    Link(const Link&)=delete;
    Link& operator=(const Link&)=delete;
    ~Link(){
        if(file)file->Release();
        if(shell)shell->Release();
        if(SUCCEEDED(apartment))CoUninitialize();
    }
    State inspect(const StartupShortcut& item,const wchar_t* expected=description){
        if(!file || item.path.empty() || item.executable.empty())return State::Conflict;
        auto attributes=GetFileAttributesW(item.path.c_str());
        if(attributes==INVALID_FILE_ATTRIBUTES)
            return GetLastError()==ERROR_FILE_NOT_FOUND?State::Missing:State::Conflict;
        if(attributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))return State::Conflict;
        wchar_t args[128]{},label[128]{},target[MAX_PATH]{};
        if(FAILED(file->Load(item.path.c_str(),STGM_READ)) ||
           FAILED(shell->GetArguments(args,int(std::size(args)))) || wcscmp(args,argument) ||
           FAILED(shell->GetDescription(label,int(std::size(label)))) || wcscmp(label,expected) ||
           FAILED(shell->GetPath(target,MAX_PATH,nullptr,SLGP_RAWPATH)) || !*target)return State::Conflict;
        return _wcsicmp(target,item.executable.c_str())==0?State::Current:State::Moved;
    }
};
}

StartupShortcut StartupShortcut::currentUser(){
    wchar_t exe[MAX_PATH]{};
    auto n=GetModuleFileNameW(nullptr,exe,MAX_PATH);
    if(!n || n>=MAX_PATH)return {};
    PWSTR folder=nullptr;
    if(FAILED(SHGetKnownFolderPath(FOLDERID_Startup,KF_FLAG_DEFAULT,nullptr,&folder)))return {};
    StartupShortcut result{wstring(folder)+L"\\NORAD@home.lnk",exe};
    StartupShortcut old{wstring(folder)+L"\\Evangelion HUD.lnk",wstring(exe)};
    CoTaskMemFree(folder);
    old.executable=old.executable.substr(0,old.executable.find_last_of(L"\\/")+1)+L"EvangelionHUD.exe";
    if(GetFileAttributesW(old.path.c_str())!=INVALID_FILE_ATTRIBUTES)result.upgradeLegacyLink(old);
    return result;
}

// Carry forward only a HUD-managed shortcut for the previous EXE in this
// same folder. A missing shortcut means startup was off and stays off.
bool StartupShortcut::upgradeLegacyLink(const StartupShortcut& previous) const {
    Link old;
    if(old.inspect(previous,L"Evangelion HUD")!=State::Current ||
       Link{}.inspect(*this)!=State::Missing || !setEnabled(true))return false;
    if(DeleteFileW(previous.path.c_str()))return true;
    setEnabled(false);
    return false;
}

bool StartupShortcut::enabled() const {
    return !path.empty() && Link{}.inspect(*this)==State::Current;
}

bool StartupShortcut::setEnabled(bool enable) const {
    const auto state=Link{}.inspect(*this);
    if(state==State::Conflict)return false;
    if(!enable){
        if(state==State::Missing)return true;
        return state==State::Current && DeleteFileW(path.c_str());
    }
    if(state==State::Current)return true;

    Link link;
    auto folder=executable.substr(0,executable.find_last_of(L"\\/"));
    return link.file &&
        SUCCEEDED(link.shell->SetPath(executable.c_str())) &&
        SUCCEEDED(link.shell->SetWorkingDirectory(folder.c_str())) &&
        SUCCEEDED(link.shell->SetArguments(argument)) &&
        SUCCEEDED(link.shell->SetDescription(description)) &&
        SUCCEEDED(link.file->Save(path.c_str(),TRUE));
}
}
