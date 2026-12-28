#pragma once
#include "platform.hpp"
#include "flow.hpp"
namespace app {
using namespace Gdiplus;
using U=uint32_t;
constexpr U white=0xF4F9FF,muted=0xB0C7DC,mint=0x9DF9B9;
Color color(U value,int a=255){return Color(a,(value>>16)&255,(value>>8)&255,value&255);}
W uiFont,latinFont,ipaFont;
bool installed(const W&name){FontFamily f(name.c_str());return f.GetLastStatus()==Ok&&f.IsStyleAvailable(FontStyleRegular);}
void initFonts(){
    for(auto f:{L"Microsoft YaHei UI",L"Microsoft YaHei",L"Noto Sans CJK SC",L"Noto Sans CJK JP",L"SimHei",L"SimSun",L"Arial"})
        if(installed(f)){uiFont=f;break;}
    for(auto f:{L"Segoe UI",L"Noto Sans",L"Arial",L"Tahoma"})if(installed(f)){latinFont=f;break;}
    ipaFont=latinFont;for(auto f:{L"Segoe UI",L"DejaVu Sans",L"Lucida Sans Unicode",L"Arial"})if(installed(f)){ipaFont=f;break;}
    if(!installed(wide(prefs.font)))prefs.font=utf8(latinFont);
}
struct Surface{
    int w,h;HDC dc;HBITMAP dib;HGDIOBJ old;BYTE* pixels=nullptr;
    unique_ptr<Bitmap> bitmap;
    Surface(int width,int height):w(width),h(height){
        BITMAPINFO bi{};bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);bi.bmiHeader.biWidth=w;
        bi.bmiHeader.biHeight=-h; bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;bi.bmiHeader.biCompression=BI_RGB;
        dc=CreateCompatibleDC(nullptr);
        dib=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,(void**)&pixels,nullptr,0);
        old=SelectObject(dc,dib);
        bitmap=make_unique<Bitmap>(w,h,4*w,PixelFormat32bppPARGB,pixels);
    }
    ~Surface(){bitmap.reset();SelectObject(dc,old);DeleteObject(dib);DeleteDC(dc);}
};
struct Paint{
    Graphics &g;
    explicit Paint(Graphics &gx):g(gx){
        g.SetSmoothingMode(SmoothingModeAntiAlias);g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    }
    static void roundPath(GraphicsPath&p,float x,float y,float w,float h,float r){
        float d=min({r*2,w,h});if(d<1){p.AddRectangle(RectF(x,y,w,h));return;}
        p.AddArc(x,y,d,d,180,90);p.AddArc(x+w-d,y,d,d,270,90);p.AddArc(x+w-d,y+h-d,d,d,0,90);
        p.AddArc(x,y+h-d,d,d,90,90);p.CloseFigure();
    }
    void box(float x,float y,float w,float h,float r,U ink,int a=255,U edge=0,int ea=0){
        GraphicsPath path;roundPath(path,x,y,w,h,r);
        SolidBrush b(color(ink,a));g.FillPath(&b,&path);
        if(ea){Pen pen(color(edge,ea),1);g.DrawPath(&pen,&path);}
    }
    void dot(float x,float y,float r,U c,int a=255){SolidBrush b(color(c,a));g.FillEllipse(&b,x-r,y-r,2*r,2*r);}
    void line(float x,float y,float x2,float y2,U c=white,float width=1,int a=255){
        Pen pen(color(c,a),width);pen.SetLineCap(LineCapRound,LineCapRound,DashCapRound);g.DrawLine(&pen,x,y,x2,y2);
    }
    void text(W s,float x,float y,float w,float h,float size=15,U c=white,int align=0,bool bold=false,W family=L"",float outline=0,float opacity=1.f){
        if(s.empty()||w<=0)return;
        if(family.empty())family=uiFont;
        Font f(family.c_str(),size,bold?FontStyleBold:FontStyleRegular,UnitPixel);
        StringFormat fmt(StringFormatFlagsNoWrap);
        fmt.SetLineAlignment(StringAlignmentCenter);fmt.SetAlignment(StringAlignment(align));fmt.SetTrimming(StringTrimmingEllipsisCharacter);
        auto draw=[&](float dx,float dy,Color ink){
            SolidBrush brush(Color(BYTE(ink.GetA()*opacity),ink.GetR(),ink.GetG(),ink.GetB()));
            g.DrawString(s.c_str(),int(s.size()),&f,RectF(x+dx,y+dy,w,h),&fmt,&brush);
        };
        if(outline){
            int lum=int(((c>>16)&255)*.3+((c>>8)&255)*.59+(c&255)*.11);
            U contrast=lum>130?0x041329:0xFFFFFF;
            draw(0,outline+1,color(contrast,125));
            for(int j=0;j<8;j++)draw(cos(j*.785398)*outline,sin(j*.785398)*outline,color(contrast,103));
        }
        draw(0,0,color(c));
    }
};
#include "lyric.inc"
bool moving=false,renderBusy=false;
POINT offset;
bool renderOverlay(){
    if(!engine.available()||engine.limit)return false;
    if(renderBusy)return true;
    renderBusy=true;
    auto scr=currentScreen();
    int sw=scr.rect.right-scr.rect.left,sh=scr.rect.bottom-scr.rect.top;
    float scale=min({scr.scale,sw/400.f,sh/240.f});
    auto &word=engine.word();auto &typed=engine.p().typed;
    Bitmap blank(4,4);Graphics probe(&blank);
    if(shown!=&word){shown=&word;textPage=0;pageSince=GetTickCount64();}
    float extentH=sh/scale-12;
    auto l=layout(probe,word,typed,prefs,min(word.sentence?1280.f:780.f,sw/scale-20),extentH,toast.mask,false,textPage);
    multipage=l.multipage;
    scale=min(scale,min((sw-4)/l.width,(sh-4)/l.height));
    int width=min(sw,int(ceil(l.width*scale))),height=min(sh,int(ceil(l.height*scale)));
    Surface frame(width,height);
    {
        Graphics g(frame.bitmap.get());g.Clear(Color(1,0,0,0));
        g.ScaleTransform(scale,scale);Paint p(g);
        drawLyric(p,l,word,typed,prefs,width/(2*scale),0,toast.mask);
    }
    POINT pos{scr.rect.left+clamp(int(prefs.x*sw-width*.5),0,sw-width),
              scr.rect.top+clamp(int(prefs.y*sh-height*.5),0,sh-height)};
    SIZE extent{width,height};POINT from{};
    BLENDFUNCTION blend{AC_SRC_OVER,0,BYTE(prefs.opacity*255/100),AC_SRC_ALPHA};
    bool ok=UpdateLayeredWindow(lyrics,nullptr,&pos,&extent,frame.dc,&from,0,&blend,ULW_ALPHA);
    renderBusy=false;return ok;
}
void rememberPosition(){
    RECT r{};GetWindowRect(lyrics,&r);auto m=monitor(MonitorFromRect(&r,MONITOR_DEFAULTTONEAREST));
    prefs.monitor=m.name;
    prefs.x=clamp(((r.left+r.right)*.5-m.rect.left)/(m.rect.right-m.rect.left),0.,1.);
    prefs.y=clamp(((r.top+r.bottom)*.5-m.rect.top)/(m.rect.bottom-m.rect.top),0.,1.);
}
}

