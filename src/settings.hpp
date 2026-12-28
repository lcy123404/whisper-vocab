#pragma once
#include "render.hpp"
namespace app {
constexpr int pw=964,ph=710;
float zoom=1;
Browser browser;
int pendingRemoval=-1,detailRow=-1;
int recording=-1;void stopCapture();
bool fitting=false,voicesChecked=false;
bool demoError=false;int styleZone=0;
int page=0,hover=-1,selected=-1,pressed=-1;
W bindingError;
IStream *previewStream=nullptr;
Bitmap *landscape=nullptr;
void loadPreview(){
    Asset a(210);
    if(SUCCEEDED(CreateStreamOnHGlobal(nullptr,TRUE,&previewStream))){
        previewStream->Write(a.ptr,a.length,nullptr);LARGE_INTEGER z{};previewStream->Seek(z,0,nullptr);
        landscape=Bitmap::FromStream(previewStream);
    }
}
void releasePreview(){delete landscape;if(previewStream)previewStream->Release();}
void fitPanel(HMONITOR display=nullptr){
    if(fitting)return;
    fitting=true;
    POINT pt{};GetCursorPos(&pt);auto screen=monitor(display?display:MonitorFromPoint(pt,MONITOR_DEFAULTTOPRIMARY));
    auto a=screen.rect;int aw=a.right-a.left,ah=a.bottom-a.top;
    zoom=min({screen.scale,(aw-12.f)/pw,(ah-12.f)/ph});
    int w=lround(pw*zoom),h=lround(ph*zoom);
    SetWindowPos(panel,nullptr,a.left+(aw-w)/2,a.top+(ah-h)/2,w,h,SWP_NOACTIVATE|SWP_NOZORDER);
    SetWindowRgn(panel,CreateRoundRectRgn(0,0,w+1,h+1,int(32*zoom),int(32*zoom)),TRUE);
    fitting=false;
}
void redraw(){InvalidateRect(panel,nullptr,FALSE);}
void apply(){save();redraw();}
void closeSettings(){pendingRemoval=-1;stopCapture();speech.stop();ShowWindow(panel,SW_HIDE);save();}
void navigate(int index){
    stopCapture();pendingRemoval=detailRow=-1;browser.close();tick();page=index;hover=selected=pressed=-1;bindingError.clear();speech.stop();
    if(page==3&&!voicesChecked){speech.scan();voicesChecked=true;}
    redraw();
}
bool confirm(W question){
    return MessageBoxW(panel,question.c_str(),L"Whisper",MB_YESNO|MB_DEFBUTTON2|MB_ICONQUESTION)==IDYES;
}
struct Hit{RectF bounds;function<void()> fn;function<void(float)> slide;};
vector<Hit> hits;
int at(LPARAM lp){
    float x=GET_X_LPARAM(lp)/zoom,y=GET_Y_LPARAM(lp)/zoom;
    for(int i=int(hits.size())-1;i>=0;--i)if(hits[i].bounds.Contains(x,y))return i;
    return -1;
}
int choose(const vector<W>&labels,int current){
    HMENU menu=CreatePopupMenu();
    for(size_t i=0;i<labels.size();i++){
        W text=labels[i];
        for(size_t j=0;(j=text.find(L'&',j))!=W::npos;j+=2)text.insert(j,1,L'&');
        AppendMenuW(menu,MF_STRING|(int(i)==current?MF_CHECKED:0),UINT_PTR(i+1),text.c_str());
    }
    POINT p{};GetCursorPos(&p);
    int result=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_RIGHTBUTTON,p.x,p.y,0,panel,nullptr);
    DestroyMenu(menu);return result?result-1:-1;
}
void pickFont(){
    LOGFONTW lf{};lstrcpynW(lf.lfFaceName,wide(prefs.font).c_str(),LF_FACESIZE);lf.lfHeight=-prefs.styles[MainText].size;
    CHOOSEFONTW dlg{};dlg.lStructSize=sizeof dlg;dlg.hwndOwner=panel;dlg.lpLogFont=&lf;
    dlg.Flags=CF_SCREENFONTS|CF_TTONLY|CF_INITTOLOGFONTSTRUCT|CF_NOVERTFONTS|CF_NOSIZESEL|CF_NOSTYLESEL|CF_FORCEFONTEXIST;
    if(ChooseFontW(&dlg)){
        if(installed(lf.lfFaceName))prefs.font=utf8(lf.lfFaceName);
        else MessageBoxW(panel,L"请选择具有常规字重的字体。",L"Whisper",MB_ICONINFORMATION);
        apply();
    }
}
void pickColor(U&ink){
    static COLORREF values[16]={RGB(157,249,185),RGB(255,255,255),RGB(255,119,127),RGB(235,244,255)};
    CHOOSECOLORW dlg{};dlg.lStructSize=sizeof dlg;dlg.hwndOwner=panel;
    dlg.rgbResult=RGB((ink>>16)&255,(ink>>8)&255,ink&255);dlg.lpCustColors=values;
    dlg.Flags=CC_RGBINIT|CC_FULLOPEN;
    if(ChooseColorW(&dlg)){ink=(GetRValue(dlg.rgbResult)<<16)|(GetGValue(dlg.rgbResult)<<8)|GetBValue(dlg.rgbResult);apply();}
}
void resetPosition(){prefs.monitor="";prefs.x=.5;prefs.y=.82;apply();}
void resetAppearance(){
    Preferences def;
    prefs.font=installed(wide(def.font))?def.font:utf8(latinFont);
    prefs.styles=def.styles;prefs.size=def.size;prefs.good=def.good;prefs.normal=def.normal;prefs.bad=def.bad;prefs.sub=def.sub;
    engine.state.showStreak=true;prefs.opacity=def.opacity;prefs.showIPA=prefs.showPos=prefs.showDef=true;prefs.mode=1;resetPosition();
}
#include "actions.inc"
struct Settings:Paint{
    Settings(Graphics&graphics):Paint(graphics){}
    void text(W s,float x,float y,float w,float h,float size=15,U c=white,int align=0,bool bold=false,W family=L"",float outline=0,float alpha=1.f){
        Paint::text(move(s),x,y,w,h,size+.25f,c,align,true,move(family),outline,alpha);
    }
    void hit(float x,float y,float w,float h,function<void()>fn,function<void(float)>slider={}){
        int i=int(hits.size());hits.push_back({RectF(x,y,w,h),move(fn),move(slider)});
        if(i==hover||i==selected)box(x,y,w,h,min(8.f,h/3),white,pressed==i?31:15,mint,i==selected?230:30);
    }
    void btn(W label,float x,float y,float w,function<void()>fn,bool primary=false,U ink=white,float h=34){
        box(x,y,w,h,8,primary?mint:white,primary?255:17,white,46);
        text(label,x+3,y-1,w-6,h,14,primary?0x113A32:ink,1,primary);
        hit(x,y,w,h,move(fn));
    }
    void dropdown(W label,float x,float y,float w,function<void()>fn){
        box(x,y,w,34,7,white,17,white,46);text(label,x+9,y-1,w-35,34,14.5);
        line(x+w-23,y+15,x+w-18,y+20,muted,1.6);line(x+w-18,y+20,x+w-13,y+15,muted,1.6);
        hit(x,y,w,34,move(fn));
    }
    void toggleSwitch(float x,float y,bool &flag,function<void()> change={}){
        box(x,y,39,22,11,flag?0x73DFA8:0x536C80);dot(x+(flag?28:11),y+11,9,white);
        hit(x-4,y-6,47,34,[&flag,change]{if(change){change();return;}flag=!flag;speech.stop();apply();});
    }
    void stepper(float x,float y,float w,int &v,int low,int high,W suffix=L""){
        box(x,y,w,34,7,white,17,white,46);
        line(x+32,y,x+32,y+34,white,1,50);line(x+w-32,y,x+w-32,y+34,white,1,50);
        text(num(v)+suffix,x+32,y-1,w-64,34,15,white,1);
        line(x+11,y+17,x+21,y+17,white,1.5);line(x+w-21,y+17,x+w-11,y+17,white,1.5);
        line(x+w-16,y+12,x+w-16,y+22,white,1.5);
        hit(x,y,32,34,[&v,low]{v=max(low,v-1);apply();});
        hit(x+w-32,y,32,34,[&v,high]{v=min(high,v+1);apply();});
    }
    void slider(float x,float y,float w,int &v,int minValue){
        float span=w-84;
        float length=(v-minValue)*span/(100-minValue);
        box(x,y+15,span,4,2,white,60);box(x,y+15,length,4,2,mint);dot(x+length,y+17,9,white);
        box(x+w-62,y,62,34,7,white,17,white,46);text(num(v)+L"%",x+w-62,y-1,62,34,14,white,1);
        hit(x-6,y,span+12,34,[&v,minValue]{v=v>=100?minValue:min(100,v+5);apply();},
            [x,span,&v,minValue](float pt){v=clamp(int(lround((pt-x)*(100-minValue)/span))+minValue,minValue,100);later();redraw();});
    }
    void section(W s,float y){text(s,254,y,670,30,16,white,0,true);}
    void card(float y,float h){box(254,y,678,h,12,white,15,white,39);}
    void rule(float y){line(274,y,912,y,white,.9,35);}
    void row(float y,W name,W detail=L""){
        if(detail.empty())text(name,274,y,355,60,15.5);
        else{text(name,274,y+9,385,24,15.5);text(detail,274,y+33,535,23,13,muted);}
    }
    void icon(int idx,float x,float y,U c){
        auto seg=[&](float a,float b,float d,float e){line(x+a,y+b,x+d,y+e,c,1.65f);};
        if(idx==0){
            Pen pen(color(c),1.6f);g.DrawEllipse(&pen,x,y,19.f,19.f);
            dot(x+5,y+10,1.5,c);dot(x+9,y+5,1.5,c);dot(x+14,y+8,1.5,c);seg(12,16,16,12);
        }else if(idx==1){
            for(float a:{0.f,9.5f}){seg(a,3,a,18);seg(a,3,a+9.5f,3);seg(a,18,a+9.5f,18);}
            seg(19,3,19,18);seg(9.5,18,9.5,19.5);
        }else if(idx==2){
            seg(4,4,19,10);seg(4,4,10,19);seg(19,10,12,12);seg(12,12,10,19);seg(1,1,2,2);
        }else if(idx==3){
            seg(1,7,5,7);seg(1,7,1,13);seg(1,13,5,13);seg(5,7,10,3);seg(5,13,10,17);seg(10,3,10,17);
            Pen pen(color(c),1.6);g.DrawArc(&pen,x+6,y+5,9.f,10.f,-50.f,100.f);g.DrawArc(&pen,x+3,y+1,16.f,18.f,-50.f,100.f);
        }else{
            if(idx==5){for(int u:{1,6,11})seg(u,2,u,18);seg(15,3,19,18);return;}
            if(idx==6){seg(3,2,16,2);seg(3,2,3,18);seg(16,2,16,18);seg(3,18,9.5,13);seg(9.5,13,16,18);return;}
            if(idx>=7){Pen p(color(c),1.65);g.DrawEllipse(&p,x,y,19.f,19.f);
                if(idx==7){seg(9.5,5,9.5,10);dot(x+9.5,y+14,1,c);}
                else{seg(9.5,4,9.5,10);seg(9.5,10,14,12);}return;}
            box(x-1,y+3,22,15,3,c,0,c,230);
            for(int i=0;i<4;i++){dot(x+4+i*4,y+7,.95,c);dot(x+4+i*4,y+10.5,.95,c);}
            seg(7,14,13,14);
        }
    }
    void preview(){
        auto checkpoint=g.Save();
        GraphicsPath clip;roundPath(clip,254,75,678,170,13);g.SetClip(&clip);
        box(254,75,678,170,0,0x173A56);
        if(landscape&&landscape->GetLastStatus()==Ok){
            g.SetInterpolationMode(InterpolationModeHighQualityBilinear);
            g.DrawImage(landscape,Rect(254,-6,678,268));
        }
        box(254,75,678,170,0,0x0A1C30,50);
        dot(275,96,3.5,mint);text(L"实时预览",286,82,110,26,13);
        auto c=prefs;
        Word w{"maintain","meɪnˈteɪn","meɪnˈteɪn","v.","维持；维护","maintain equipment｜维护设备","We maintain the pumps.｜我们负责维护水泵。"};
        Bitmap measure(4,4);Graphics probe(&measure);
        string typed=demoError?"maix":"main";
        if(engine.state.sentenceMode){
            w=Word{"Please verify the dimensions.","ˈverɪfaɪ","ˈverɪfaɪ","v.","请核实尺寸。","",""};
            w.sentence=true;w.targetWord="verify";w.targetMeaning="核实；验证";typed=demoError?"Pleasx":"Please ";
        }
        auto ly=layout(probe,w,typed,c,780,640,1,true);
        float ratio=min({1.f,140.f/ly.height,612.f/ly.width});
        // Composite only the lettering at the requested opacity, leaving the background intact.
        float z=max(1.f,zoom);
        Bitmap layer(int(620*z),int(158*z),PixelFormat32bppPARGB);
        {
            Graphics lg(&layer);lg.Clear(Color(0,0,0,0));Paint brush(lg);
            lg.TranslateTransform(310*z,79*z);lg.ScaleTransform(z*ratio,z*ratio);
            drawLyric(brush,ly,w,typed,c,0,-ly.height*.5f,1,true);
        }
        ColorMatrix alpha{};for(int i=0;i<5;i++)alpha.m[i][i]=1;
        alpha.m[3][3]=prefs.opacity/100.f;
        ImageAttributes attr;attr.SetColorMatrix(&alpha);
        g.DrawImage(&layer,Rect(283,87,620,158),0,0,layer.GetWidth(),layer.GetHeight(),UnitPixel,&attr);
        g.Restore(checkpoint);
        box(254,75,678,170,13,0,0,0xDEEFFF,55);
    }
#include "appearance.inc"
#include "pages.inc"
    void interaction(){
        section(L"桌面歌词",77);card(115,204);
        row(118,L"保持置顶",L"激活时显示在普通应用上方。");toggleSwitch(872,139,prefs.top);rule(183);
        row(186,L"允许拖动",L"按住歌词移动，可跨屏拖动，松开后保存位置。");toggleSwitch(872,207,prefs.drag);rule(251);
        row(254,L"失焦立即隐藏",L"切换窗口或点击其他应用时，暂停练习、停止发音并保留输入。");
        text(L"始终开启",800,254,111,66,14,mint,2);
        section(L"输入与焦点",344);card(382,187);
        row(384,L"显示与隐藏",L"只在你主动使用全局快捷键时激活。再次按下或按 "+nameOf(engine.state.bindings[Pause])+L" 隐藏。");
        btn(L"更改快捷键",788,402,123,[]{navigate(4);});rule(449);
        row(458,L"只处理练习窗口中的按键",L"鼠标可直接拖动文字。隐藏后不接收拼写输入。");
        text(L"激活失败时保持隐藏，不自动重试。",274,516,585,36,14,muted);
        btn(L"找回浮窗位置",254,603,150,resetPosition);
        text(L"下次激活会回到主屏底部。",424,602,460,35,14,muted);
    }
    void voice(){
        btn(L"重新检测",820,23,112,[]{speech.scan();redraw();});
        section(L"本机发音",77);card(115,251);
        row(115,L"静音",L"关闭静音后可用 "+nameOf(engine.state.bindings[Speak])+L" 手动朗读当前单词。");toggleSwitch(872,136,prefs.mute);rule(178);
        row(178,L"自动发音",L"显示浮窗和进入下一词时朗读，静音时不播放。");toggleSwitch(872,199,prefs.autoSpeak);rule(241);
        row(241,L"口音");dropdown(prefs.british?L"英式英语":L"美式英语",695,254,216,[]{
            int n=choose({L"英式英语",L"美式英语"},prefs.british?0:1);
            if(n>=0){speech.stop();prefs.british=n==0;speech.warned=false;apply();}
        });rule(303);text(L"音量",274,303,100,62);slider(399,317,512,prefs.volume,1);
        section(L"Windows 本地语音",393);card(430,128);
        for(int i:{0,1}){
            text(i?L"英式英语":L"美式英语",274,430+64*i,127,64,15);
            text(speech.tokens[i]?speech.names[i]:L"未检测到可用的桌面语音",409,430+64*i,500,64,14,speech.tokens[i]?mint:muted,2);
        }
        rule(494);
        if(engine.available()&&!prefs.mute&&speech.tokens[prefs.british])btn(L"试听当前词",254,595,140,[]{speech.say(true,true);});
        text(prefs.mute?L"当前已静音。语音包缺失时仍可正常拼写。":!speech.tokens[prefs.british]?
             L"请切换到可用口音，或自行在 Windows 安装兼容 SAPI 的英语语音。":L"仅朗读本地词库中的当前词。",!prefs.mute&&speech.tokens[prefs.british]?415:254,594,652,38,14,muted);
    }
    void paint(){
        hits.clear();g.Clear(color(0x12263B));g.ScaleTransform(zoom,zoom);
        LinearGradientBrush left(Point(0,0),Point(0,710),color(0x425D78),color(0x0E2841));
        LinearGradientBrush right(Point(220,0),Point(220,710),color(0x213952),color(0x0D2135));
        g.FillRectangle(&left,0,0,222,710);g.FillRectangle(&right,222,0,742,710);
        line(222,0,222,710,white,1,44);
        text(L"设置",24,31,125,45,24,white,0,true);
        line(176,47,187,58,white,1.65f);line(187,47,176,58,white,1.65f);
        hit(165,36,34,34,closeSettings);
        text(L"1.5",92,32,60,45,14,muted);
        for(int n=0;n<9;n++){
            int i=navOrder[n];float y=83+n*54;
            U c=i==page?mint:white;
            if(i==page)box(13,y,196,49,11,0x82FBC6,44,mint,31);
            icon(i,31,y+14,c);text(sections[i],65,y,132,49,16,c,0,i==page);
            hit(13,y,196,49,[i]{navigate(i);});
        }
        line(23,583,197,583,white,1,40);
        dot(29,615,4,globalId?mint:0xFF777F);
        text(globalId?L"全局快捷键已启用":L"快捷键未注册",41,600,163,30,13.5);
        btn(globalId?keyLabel(prefs.modifiers,prefs.key):L"重新设置",23,640,176,[]{navigate(4);});
        text(page==5&&browser.index>=0?(detailRow>=0?L"单词详情":L"词表预览"):sections[page],254,16,388,45,23,white,0,true);
        line(222,659,964,659,white,1,40);
        text(ioError?L"本地保存失败，请检查数据目录":L"设置自动保存到本机",254,660,380,49,13.5,ioError?0xFF8588:muted);
        btn(L"完成",843,668,89,[]{closeSettings();},true);
        switch(page){case 0:appearance();break;case 1:learning();break;case 2:interaction();break;case 3:voice();break;case 4:shortcuts();break;
        case 5:library();break;case 6:notebook(0);break;case 7:notebook(1);break;case 8:plan();break;}
        box(0,0,pw-1,ph-1,16,0,0,0xE0F2FF,88);
    }
};
void fire(int index){
    if(index<0||index>=int(hits.size()))return;
    auto fn=hits[index].fn;fn();
}
LRESULT CALLBACK panelProc(HWND h,UINT m,WPARAM w,LPARAM l){
    switch(m){
    case WM_PAINT:{
        PAINTSTRUCT ps;auto dc=BeginPaint(h,&ps);RECT r{};GetClientRect(h,&r);
        Surface canvas(max(1L,r.right),max(1L,r.bottom));
        {Graphics g(canvas.bitmap.get());Settings view(g);view.paint();}
        BitBlt(dc,0,0,r.right,r.bottom,canvas.dc,0,0,SRCCOPY);EndPaint(h,&ps);return 0;
    }
    case WM_ERASEBKGND:return 1;
    case WM_DPICHANGED:if(!fitting&&IsWindowVisible(h))fitPanel(MonitorFromRect((RECT*)l,MONITOR_DEFAULTTONEAREST));return 0;
    case WM_NCHITTEST:{
        POINT p{GET_X_LPARAM(l),GET_Y_LPARAM(l)};ScreenToClient(h,&p);
        if(p.y<72*zoom&&p.x<790*zoom&&at(MAKELPARAM(p.x,p.y))<0)return HTCAPTION;return HTCLIENT;
    }
    case WM_CLOSE:closeSettings();return 0;
    case WM_TIMER:if(w==44){stopCapture();bindingError=L"录入超时。全局组合若被占用，可用手动选择检测。";redraw();}return 0;
    case WM_ACTIVATE:if(LOWORD(w)==WA_INACTIVE){stopCapture();speech.stop();redraw();}break;
    case WM_MOUSEWHEEL:
        if(page==5&&browser.index>=0&&detailRow<0){
            browser.go(browser.page()+(GET_WHEEL_DELTA_WPARAM(w)>0?-1:1));redraw();return 0;
        }
        break;
    case WM_MOUSEMOVE:{
        int pos=at(l);
        if(pressed>=0&&pressed<int(hits.size())&&hits[pressed].slide&&GetCapture()==h){
            auto fn=hits[pressed].slide;fn(GET_X_LPARAM(l)/zoom);
        }
        if(pos!=hover){hover=pos;redraw();}
        SetCursor(LoadCursorW(nullptr,hover<0?IDC_ARROW:IDC_HAND));return 0;
    }
    case WM_LBUTTONDOWN:
        selected=-1;pressed=at(l);
        if(pressed>=0){SetCapture(h);auto slide=hits[pressed].slide;if(slide)slide(GET_X_LPARAM(l)/zoom);}
        redraw();return 0;
    case WM_LBUTTONUP:{
        int i=pressed;pressed=-1;if(GetCapture()==h)ReleaseCapture();
        if(i>=0&&i<int(hits.size())){
            if(hits[i].slide)apply();else if(i==at(l))fire(i);
        }
        redraw();return 0;
    }
    case WM_CAPTURECHANGED:pressed=-1;break;
    case WM_KEYDOWN:case WM_SYSKEYDOWN:
        
        if(recording>=0){
            if(w==VK_F4&&GetKeyState(VK_MENU)<0)break;
            if(!(l&(1L<<30)))capture(pressedChord(int(w)));return 0;
        }
        if(m==WM_SYSKEYDOWN)break;
        if(page==5&&pendingRemoval>=0&&w==VK_ESCAPE){pendingRemoval=-1;redraw();return 0;}
        if(page==5&&browser.index>=0&&detailRow>=0){
            if(w==VK_ESCAPE){closeDetail();return 0;}
            if(w==VK_LEFT||w==VK_RIGHT){openDetail(detailRow+(w==VK_LEFT?-1:1));return 0;}
        }else if(page==5&&browser.index>=0){
            if(w==VK_ESCAPE){cancelPreview();return 0;}
            if(w==VK_PRIOR||w==VK_NEXT||w==VK_HOME||w==VK_END){
                browser.go(w==VK_HOME?1:w==VK_END?browser.pages():browser.page()+(w==VK_NEXT?1:-1));redraw();return 0;
            }
        }
        if(w==VK_ESCAPE){closeSettings();return 0;}
        if(w==VK_TAB&&!hits.empty()){
            int n=int(hits.size());selected=(selected+n+(GetKeyState(VK_SHIFT)<0?-1:1))%n;redraw();return 0;
        }
        if(w==VK_SPACE||w==VK_RETURN){fire(selected);return 0;}
        break;
    }
    return DefWindowProcW(h,m,w,l);
}
}
