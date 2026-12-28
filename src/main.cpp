#include "settings.hpp"
namespace app {
bool persistPending=false,opening=false,framePending=false;
void hide(){
    if(!active&&!opening&&!IsWindowVisible(lyrics))return;
    active=false;opening=false;KillTimer(host,2);KillTimer(host,3);framePending=false;toast.clear();engine.consumeBooks();
    if(moving){moving=false;rememberPosition();}
    if(GetCapture()==lyrics)ReleaseCapture();
    engine.pause();ShowWindow(lyrics,SW_HIDE);
    speech.stop();
    if(!persistPending){persistPending=true;PostMessageW(host,WM_APP+10,0,0);}
}
bool ownsInput(){
    return active&&GetForegroundWindow()==lyrics&&GetFocus()==lyrics&&IsWindowVisible(lyrics);
}
void toggle(){
    if(active||opening||IsWindowVisible(lyrics)){hide();return;}
    if(!IsWindowEnabled(panel)){notify(L"请先结束设置窗口的当前操作。");return;}
    speech.stop();engine.pause();tick();engine.refresh();
    if(!engine.available()){notify(engine.deck&&engine.state.sentenceMode?L"当前词库没有可练习的双语句子，请切回单词模式或导入带例句的词库。":L"词库列表为空。请从托盘进入词库管理，恢复、新建或导入词库。");return;}
    if(engine.limit){notify(engine.state.examplesOnly?L"当前范围暂无可练词。可切换章节、调整目标或关闭仅练有例句。":L"暂无待练习的词。可在复习计划中提前练习或调整每日目标。");return;}
    if(!renderOverlay()){notify(L"显示悬浮窗失败，请尝试在外观中重置位置。",true);return;}
    opening=true;
    SetWindowPos(lyrics,prefs.top?HWND_TOPMOST:HWND_NOTOPMOST,0,0,0,0,
        SWP_NOSIZE|SWP_NOMOVE|SWP_NOACTIVATE);
    // Show as an activatable popup. Never retry activation after a deactivation event.
    ShowWindow(lyrics,SW_SHOW);
    if(opening&&GetForegroundWindow()!=lyrics)SetForegroundWindow(lyrics);
    if(!opening||GetForegroundWindow()!=lyrics||GetFocus()!=lyrics||!IsWindowVisible(lyrics)){
        hide();notify(L"未能获得输入焦点，练习已隐藏。请退出独占全屏后再按快捷键。",true);return;
    }
    active=true;opening=false;SetTimer(host,2,100,nullptr);
    if(prefs.autoSpeak)speech.say(false);
}
void afterInput(bool completed){
    toast.offer(engine.consumeBooks(),GetTickCount64());
    if(completed)speech.stop();
    if(engine.stopped||engine.limit){
        hide();notify(engine.stopped?L"词本练习已结束。下次唤起继续原词库。":L"本轮完成，暂无待练习的词。");return;
    }
    // Coalesce only paints, never input. A queued burst should not block focus changes.
    if(ownsInput()&&!framePending){
        framePending=SetTimer(host,3,12,nullptr)!=0;
        if(!framePending&&!renderOverlay())hide();
    }
    later();
    if(completed&&ownsInput()&&prefs.autoSpeak)speech.say(false);
}
void type(char c){
    if(!ownsInput())return;
    tick();bool done=engine.input(c,GetTickCount64(),engine.day);
    afterInput(done);
}
void command(int action){
    tick();
    switch(action){
    case Pause:hide();return;
    case Speak:speech.say(true);return;
    case Star:case Mistake:{
        engine.addCard(action==Star?0:1,true);break;
    }
    case Skip:engine.skip();afterInput(true);return;
    case Retry:engine.retry();break;
    case Undo:type('\b');return;
    }
    afterInput(false);
}
LRESULT CALLBACK lyricProc(HWND h,UINT msg,WPARAM w,LPARAM l){
    switch(msg){
    case WM_CREATE:ImmAssociateContextEx(h,nullptr,0);return 0;
    case WM_ACTIVATE:if(LOWORD(w)==WA_INACTIVE){hide();return 0;}break;
    case WM_ACTIVATEAPP:if(!w)hide();break;
    case WM_KILLFOCUS:case WM_CANCELMODE:case WM_CLOSE:hide();return 0;
    case WM_SYSCOMMAND:if((w&0xFFF0)==SC_MINIMIZE||(w&0xFFF0)==SC_CLOSE){hide();return 0;}break;
    case WM_SYSKEYDOWN:case WM_KEYDOWN:{
        if(!ownsInput())return 0;
        int code=pressedChord(int(w));
        for(int i=1;i<CommandCount;i++)if(engine.state.bindings[i]==code){
            if(!(l&(1L<<30))||i==Undo)command(i);
            return 0;
        }
        if(msg==WM_SYSKEYDOWN)break;
        return 0;
    }
    case WM_CHAR:
        if(w>=32&&w<=126&&!(l&(1L<<30))&&GetKeyState(VK_CONTROL)>=0&&GetKeyState(VK_MENU)>=0)
            type(char(w));
        return 0;
    case WM_SETCURSOR:SetCursor(LoadCursorW(nullptr,prefs.drag?IDC_SIZEALL:IDC_ARROW));return TRUE;
    case WM_LBUTTONDOWN:if(prefs.drag&&ownsInput()){
        offset={GET_X_LPARAM(l),GET_Y_LPARAM(l)};moving=true;SetCapture(h);
    }return 0;
    case WM_MOUSEMOVE:if(moving&&ownsInput()&&(w&MK_LBUTTON)){
        POINT p{};GetCursorPos(&p);
        SetWindowPos(h,nullptr,p.x-offset.x,p.y-offset.y,0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE);
    }return 0;
    case WM_LBUTTONUP:case WM_CAPTURECHANGED:
        if(moving){moving=false;rememberPosition();if(GetCapture()==h)ReleaseCapture();
            if(ownsInput())renderOverlay();later();}
        return 0;
    case WM_DPICHANGED:if(active&&!moving&&!renderBusy)PostMessageW(host,WM_APP+11,0,0);return 0;
    case WM_ERASEBKGND:return 1;
    }
    return DefWindowProcW(h,msg,w,l);
}
void settings(){
    if(active)hide();
    if(!IsWindowVisible(panel)||IsIconic(panel)){fitPanel();ShowWindow(panel,SW_RESTORE);}
    tick();SetForegroundWindow(panel);InvalidateRect(panel,nullptr,FALSE);
}
void closeApp(){
    if(quitting)return;
    quitting=true;hide();speech.release();save();
    if(globalId)UnregisterHotKey(host,globalId);
    Shell_NotifyIconW(NIM_DELETE,&tray);
    DestroyWindow(panel);DestroyWindow(lyrics);DestroyWindow(host);PostQuitMessage(0);
}
LRESULT CALLBACK hostProc(HWND h,UINT msg,WPARAM w,LPARAM l){
    if(taskbar&&msg==taskbar){Shell_NotifyIconW(NIM_ADD,&tray);return 0;}
    switch(msg){
    case WM_HOTKEY:if(globalId&&w==WPARAM(globalId)){if(recording>=0&&GetForegroundWindow()==panel)capture(engine.state.bindings[0]);else toggle();}return 0;
    case WM_TIMER:if(w==1||w==4)save();
        else if(w==3){
            KillTimer(host,3);framePending=false;
            if(ownsInput()&&!renderOverlay())hide();
        }else if(w==2&&active){
            if(!ownsInput())hide();
            else if(multipage&&!moving&&GetTickCount64()-pageSince>=5500){
                ++textPage;pageSince=GetTickCount64();renderOverlay();
            }else if(toast.mask){
                auto t=GetTickCount64();
                if(toast.expire(t)||toast.alpha(t)<1.f)renderOverlay();
            }
        }
        return 0;
    case WM_APP+10:persistPending=false;save();if(IsWindowVisible(panel))InvalidateRect(panel,nullptr,FALSE);return 0;
    case WM_APP+11:if(active&&!moving)renderOverlay();return 0;
    case WM_APP+12:settings();return 0;
    case WM_DISPLAYCHANGE:case WM_SETTINGCHANGE:
        if(active)renderOverlay();if(IsWindowVisible(panel))fitPanel();return 0;
    case WM_QUERYENDSESSION:hide();save();return TRUE;
    case WM_ENDSESSION:if(w)closeApp();return 0;
    case WM_CLOSE:closeApp();return 0;
    case trayMessage:
        if(l==WM_LBUTTONUP||l==NIN_KEYSELECT||l==NIN_SELECT||l==NIN_BALLOONUSERCLICK){settings();return 0;}
        if(l==WM_RBUTTONUP||l==WM_CONTEXTMENU){
            hide();POINT p{};GetCursorPos(&p);
            HMENU menu=CreatePopupMenu();
            W title=globalId?L"练习    "+keyLabel(prefs.modifiers,prefs.key):L"快捷键冲突";
            AppendMenuW(menu,MF_STRING|MF_GRAYED,0,title.c_str());
            AppendMenuW(menu,MF_STRING,1,L"设置…");AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
            AppendMenuW(menu,MF_STRING|(engine.state.sentenceMode?MF_UNCHECKED:MF_CHECKED),3,L"单词模式");
            AppendMenuW(menu,MF_STRING|(engine.state.sentenceMode?MF_CHECKED:MF_UNCHECKED),4,L"句子模式");
            AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
            AppendMenuW(menu,MF_STRING,2,L"退出 Whisper");
            SetForegroundWindow(h);
            int result=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_RIGHTBUTTON,p.x,p.y,0,h,nullptr);DestroyMenu(menu);
            PostMessageW(h,WM_NULL,0,0);
            if(result==1)settings();
            if(result==2)PostMessageW(h,WM_CLOSE,0,0);
            if(result==3||result==4){tick();engine.setSentenceMode(result==4);save();if(IsWindowVisible(panel))InvalidateRect(panel,nullptr,FALSE);
                notify(result==4?L"已切换句子模式，按唤出快捷键开始。":L"已切换单词模式，按唤出快捷键开始。");}
        }
        return 0;
    }
    return DefWindowProcW(h,msg,w,l);
}
HWND makeWindow(W cls,W name,WNDPROC proc,DWORD ex,DWORD style){
    WNDCLASSEXW wc{};wc.cbSize=sizeof wc;wc.hInstance=mod;wc.lpszClassName=cls.c_str();wc.lpfnWndProc=proc;
    wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);wc.hIcon=LoadIconW(mod,MAKEINTRESOURCEW(101));
    if(!RegisterClassExW(&wc))throw runtime_error("register");
    HWND h=CreateWindowExW(ex,cls.c_str(),name.c_str(),style,0,0,20,20,nullptr,nullptr,mod,nullptr);
    if(!h)throw runtime_error("create");return h;
}
int run(){
    load();initFonts();
    if(!prefs.mute){speech.scan();voicesChecked=true;}
    taskbar=RegisterWindowMessageW(L"TaskbarCreated");
    host=makeWindow(L"WhisperPublicTray1",L"Whisper",hostProc,WS_EX_TOOLWINDOW,WS_POPUP);
    lyrics=makeWindow(L"WhisperPublicLyric1",L"Whisper · 练习",lyricProc,WS_EX_LAYERED|WS_EX_TOOLWINDOW,WS_POPUP);
    SetWindowLongPtrW(lyrics,GWLP_HWNDPARENT,LONG_PTR(host));
    panel=makeWindow(L"WhisperPublicSettings1",L"Whisper 1.5 RC · 设置",panelProc,WS_EX_APPWINDOW,WS_POPUP|WS_SYSMENU|WS_MINIMIZEBOX);
    tray.cbSize=sizeof tray;tray.uID=1;tray.hWnd=host;tray.uFlags=NIF_ICON|NIF_MESSAGE|NIF_TIP;
    tray.uCallbackMessage=trayMessage;tray.hIcon=LoadIconW(mod,MAKEINTRESOURCEW(101));
    lstrcpyW(tray.szTip,L"Whisper");
    if(!Shell_NotifyIconW(NIM_ADD,&tray))throw runtime_error("tray");
    if(migrated)save();
    if(!bind(prefs.modifiers,prefs.key)){
        tooltip();notify(L"快捷键已被占用。请单击托盘图标，在「快捷键」中重新设置。",true);
    }else if(backupRecovered||brokenBooks)
        notify(L"已恢复有效进度。请检查本地词库和数据文件。",true);
    
    MSG message{};
    while(GetMessageW(&message,nullptr,0,0)>0){
        bool shortcut=false;
        if(message.hwnd==lyrics&&(message.message==WM_KEYDOWN||message.message==WM_SYSKEYDOWN)){
            auto &keys=engine.state.bindings;
            shortcut=find(keys.begin()+1,keys.end(),pressedChord(int(message.wParam)))!=keys.end();
        }
        if(!shortcut)TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    return 0;
}
}
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,LPWSTR,int){
    using namespace app;
    mod=instance;
    HANDLE guard=CreateMutexW(nullptr,FALSE,L"Local\\Whisper.Public.Desktop.1");
    if(GetLastError()==ERROR_ALREADY_EXISTS){
        HWND h=FindWindowW(L"WhisperPublicTray1",nullptr);if(h)PostMessageW(h,WM_APP+12,0,0);
        if(guard)CloseHandle(guard);return 0;
    }
    HRESULT co=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    Gdiplus::GdiplusStartupInput start;ULONG_PTR gd{};Gdiplus::GdiplusStartup(&gd,&start,nullptr);
    int result=1;
    try{result=run();}
    catch(...){
        MessageBoxW(nullptr,unreadable?L"进度文件和备份均无法读取，已保留原文件。请检查 %LOCALAPPDATA%\\WhisperPublic 下对应版本的数据目录。":
            L"启动失败。请检查本地数据目录、桌面环境与系统托盘。",L"Whisper",MB_ICONERROR);
    }
    glyphFonts.clear();Gdiplus::GdiplusShutdown(gd);
    if(SUCCEEDED(co))CoUninitialize();if(guard)CloseHandle(guard);
    return result;
}
