#pragma once
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <windowsx.h>
#include <objbase.h>
#include <shlobj.h>
#include <shellapi.h>
#include <shellscalingapi.h>
#include <commdlg.h>
#include <imm.h>
#include <sapi.h>
#include <gdiplus.h>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <functional>
#include <memory>
#include "catalog.hpp"
#include "demo.hpp"
namespace app {
using namespace whisper;
namespace fs=std::filesystem;
using W=std::wstring;
W wide(const string&s){
    int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),int(s.size()),nullptr,0);
    W v(n,0);if(n)MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),int(s.size()),v.data(),n);
    return v;
}
string utf8(const W&s){
    int n=WideCharToMultiByte(CP_UTF8,0,s.data(),int(s.size()),nullptr,0,nullptr,nullptr);
    string v(n,0);if(n)WideCharToMultiByte(CP_UTF8,0,s.data(),int(s.size()),v.data(),n,nullptr,nullptr);
    return v;
}
W num(int64_t n){return to_wstring(n);}
string today(){
    SYSTEMTIME t{};GetLocalTime(&t);char b[32];snprintf(b,sizeof b,"%04d-%02d-%02d",t.wYear,t.wMonth,t.wDay);return b;
}
HINSTANCE mod;
HWND host,lyrics,panel;
const UINT trayMessage=WM_APP+5;
NOTIFYICONDATAW tray{};
UINT taskbar;
Engine engine;
Preferences& prefs=engine.state.prefs;
vector<unique_ptr<Deck>> decks;
fs::path base;
bool quitting=false,active=false;
int globalId=0;
W keyLabel(int mods,int vk){
    W s;
    if(mods&MOD_CONTROL)s+=L"Ctrl + ";
    if(mods&MOD_ALT)s+=L"Alt + ";
    if(mods&MOD_SHIFT)s+=L"Shift + ";
    if(vk==27)return s+L"Esc";if(vk==8)return s+L"Backspace";
    if(vk>=VK_F1&&vk<=VK_F11)return s+L"F"+num(vk-VK_F1+1);
    return s+(vk==VK_SPACE?L"Space":W(1,wchar_t(vk)));
}
void notify(W msg,bool warn=false){
    NOTIFYICONDATAW n{};n.cbSize=sizeof n;n.hWnd=host;n.uID=1;n.uFlags=NIF_INFO;
    n.dwInfoFlags=(warn?NIIF_WARNING:NIIF_INFO)|NIIF_NOSOUND;
    lstrcpynW(n.szInfoTitle,L"Whisper",64);lstrcpynW(n.szInfo,msg.c_str(),256);
    Shell_NotifyIconW(NIM_MODIFY,&n);
}
void tooltip(){
    W tip=L"Whisper  ·  "+(globalId?keyLabel(prefs.modifiers,prefs.key):L"快捷键冲突，请打开设置");
    lstrcpynW(tray.szTip,tip.c_str(),128);Shell_NotifyIconW(NIM_MODIFY,&tray);
}
bool bind(int mods,int vk){
    if(globalId&&prefs.modifiers==mods&&prefs.key==vk)return true;
    int newId=globalId==11?12:11;
    if(!RegisterHotKey(host,newId,mods|MOD_NOREPEAT,vk))return false;
    if(globalId)UnregisterHotKey(host,globalId);
    globalId=newId;prefs.key=vk;prefs.modifiers=mods;tooltip();return true;
}
struct Asset{
    const char *ptr;DWORD length;
    Asset(int id){
        auto r=FindResourceW(mod,MAKEINTRESOURCEW(id),RT_RCDATA);
        if(!r)throw runtime_error("resource");
        length=SizeofResource(mod,r);ptr=(const char*)LockResource(LoadResource(mod,r));
        if(!ptr)throw runtime_error("resource");
    }
};
string readFile(const fs::path&p,size_t cap=32*1024*1024){
    auto bytes=fs::file_size(p);
    if(!bytes||bytes>cap)throw runtime_error("size");
    ifstream f(p,ios::binary);string raw(bytes,'\0');
    if(!f.read(raw.data(),bytes))throw runtime_error("read");return raw;
}
void writeAtomic(const fs::path&file,const string&data){
    fs::path tmp=file;tmp+=L".new";
    auto h=CreateFileW(tmp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(h==INVALID_HANDLE_VALUE)throw runtime_error("write");
    DWORD n=0;
    bool ok=WriteFile(h,data.data(),DWORD(data.size()),&n,nullptr)&&n==data.size()&&FlushFileBuffers(h);
    CloseHandle(h);
    if(!ok||!MoveFileExW(tmp.c_str(),file.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))
        throw runtime_error("save");
}
bool ioError=false,backupRecovered=false,unreadable=false,flushTimer=false;
bool save(){
    KillTimer(host,1);KillTimer(host,4);flushTimer=false;
    try{
        if(unreadable)throw runtime_error("preserve");
        auto file=base/L"state.json";
        string s=J(engine.state).dump();
        if(s.size()>256*1024*1024)throw runtime_error("state");
        if(!backupRecovered&&fs::exists(file))CopyFileW(file.c_str(),(base/L"previous.json").c_str(),FALSE);
        writeAtomic(file,s);backupRecovered=false;ioError=false;return true;
    }catch(...){
        if(!ioError)notify(L"本地进度未能保存。请检查 Whisper 数据目录权限及可用空间。",true);
        ioError=true;return false;
    }
}
void later(){
    SetTimer(host,1,300,nullptr);
    // The trailing debounce must not postpone saving indefinitely during fast typing.
    if(!flushTimer)flushTimer=SetTimer(host,4,2500,nullptr)!=0;
}
#include "storage.inc"
struct Speech {
    ISpVoice* voice=nullptr;
    ISpObjectToken* tokens[2]{};
    W names[2];
    bool warned=false,playing=false;
    void stop(){
        if(voice&&playing)voice->Speak(nullptr,SPF_ASYNC|SPF_PURGEBEFORESPEAK,nullptr);
        playing=false;
    }
    void release(){
        stop();
        if(voice)voice->Release();voice=nullptr;
        for(auto &t:tokens){if(t)t->Release();t=nullptr;}
    }
    void scan(){
        release();names[0]=names[1]=L"";warned=false;
        ISpObjectTokenCategory* cat=nullptr;
        if(FAILED(CoCreateInstance(CLSID_SpObjectTokenCategory,nullptr,CLSCTX_INPROC_SERVER,IID_ISpObjectTokenCategory,(void**)&cat)))return;
        if(SUCCEEDED(cat->SetId(SPCAT_VOICES,FALSE))){
            for(int i:{0,1}){
                IEnumSpObjectTokens* list=nullptr;
                if(FAILED(cat->EnumTokens(i?L"Language=809":L"Language=409",nullptr,&list)))continue;
                ISpObjectToken *t=nullptr;ULONG got=0;
                while(list->Next(1,&t,&got)==S_OK&&got){
                    wchar_t *id=nullptr,*desc=nullptr;
                    t->GetId(&id);t->GetStringValue(nullptr,&desc);
                    W label=desc?desc:L"",full=id?id:L"";
                    CoTaskMemFree(desc);CoTaskMemFree(id);
                    W key=full.substr(full.find_last_of(L'\\')+1);
                    // Only Microsoft's registered desktop voices, never URLs, arbitrary TTS engines or SSML.
                    if((key.find(L"TTS_MS_")==0||key.find(L"MSTTS_V")==0||key.find(L"MS-")==0)
                       &&label.find(L"Microsoft")!=W::npos&&label.find(L"Online")==W::npos){
                        names[i]=label;tokens[i]=t;break;
                    }
                    t->Release();
                }
                list->Release();
            }
        }
        cat->Release();
    }
    void say(bool manual,bool preview=false){
        stop();if(!engine.available())return;int i=prefs.british?1:0;
        if(prefs.mute){if(manual)notify(L"当前已静音，可在设置 → 发音中开启。");return;}
        if(!tokens[i]){
            if(manual||!warned)notify(L"未检测到对应的本地 Microsoft 英语桌面语音，仍可正常练习。");
            warned=true;return;
        }
        if(!voice)CoCreateInstance(CLSID_SpVoice,nullptr,CLSCTX_INPROC_SERVER,IID_ISpVoice,(void**)&voice);
        if(!voice||FAILED(voice->SetVoice(tokens[i]))||FAILED(voice->SetVolume(USHORT(prefs.volume)))){
            if(manual)notify(L"本地语音不可用。");return;
        }
        if(GetForegroundWindow()!=(preview?panel:lyrics)||(!preview&&!active))return;
        playing=true;
        if(FAILED(voice->Speak(wide(engine.word().name).c_str(),SPF_ASYNC|SPF_PURGEBEFORESPEAK|SPF_IS_NOT_XML,nullptr))){
            playing=false;if(manual)notify(L"语音播放失败，请检查本机音频设备和语音包。");
        }
    }
} speech;
struct Screen{RECT rect;float scale;string name;};
Screen monitor(HMONITOR m){
    MONITORINFOEXW info{};info.cbSize=sizeof info;GetMonitorInfoW(m,&info);
    UINT dx=96,dy=96;GetDpiForMonitor(m,MDT_EFFECTIVE_DPI,&dx,&dy);
    return {info.rcWork,dx/96.f,utf8(info.szDevice)};
}
Screen currentScreen(){
    HMONITOR m=MonitorFromPoint({0,0},MONITOR_DEFAULTTOPRIMARY);
    if(!prefs.monitor.empty())
        EnumDisplayMonitors(nullptr,nullptr,[](HMONITOR h,HDC,LPRECT,LPARAM ctx)->BOOL{
            if(monitor(h).name==prefs.monitor){*reinterpret_cast<HMONITOR*>(ctx)=h;return FALSE;}return TRUE;
        },LPARAM(&m));
    return monitor(m);
}
}

