#pragma once
#include "core.hpp"
namespace whisper {
// Pack measured glyph clusters. Offsets are UTF-16 offsets on Windows.
struct Glyph{
    std::wstring text;
    float advance=0;
    int index=0;
};
struct Run{
    std::vector<Glyph> glyphs;
    std::wstring face;
    float width=0,height=0,size=0,tracking=0;
    int zone=0;
    void append(Glyph c){
        if(!glyphs.empty())width+=tracking;
        width+=c.advance;glyphs.push_back(std::move(c));
    }
};
inline bool boundary(const Glyph &g){
    wchar_t c=g.text.front();
    return c==L' '||c==L'-'||c==L'｜'||c>=0x2e80;
}
inline std::vector<Run> wrap(const Run&r,float width){
    std::vector<Run> lines;
    for(int a=0;a<(int)r.glyphs.size();){
        int b=a,cut=a;float used=0;
        for(;b<(int)r.glyphs.size();++b){
            float next=used+r.glyphs[b].advance+(b==a?0:r.tracking);
            if(next>width&&b>a)break;
            used=next;
            if(boundary(r.glyphs[b]))cut=b+1;
        }
        if(b<int(r.glyphs.size())&&cut>a)b=cut;
        Run line{{},r.face,0,r.height,r.size,r.tracking,r.zone};
        for(;a<b;++a)line.append(r.glyphs[a]);
        lines.push_back(std::move(line));
    }
    return lines;
}
struct Line {
    struct Piece{Run run;float x,top;bool temporary;};
    std::vector<Piece> pieces;
    float width=0,height=0;
    void add(Run r,float before=0,float offset=0,float slot=0,bool temporary=false){
        float w=std::max(slot,r.width);
        height=std::max(height,offset+r.height);
        float start=width+before+(w-r.width)*.5f;
        pieces.push_back({std::move(r),start,offset,temporary});width+=before+w;
    }
};
struct Layout {
    std::vector<Line> lines;
    float width=0,height=0;
    bool multipage=false;
    void add(Line row){
        height+=row.height;width=std::max(width,row.width);lines.push_back(std::move(row));
    }
    // Only very long auxiliary text paginates. Main word, caret and footer stay in place.
    void details(std::vector<Line> &body,float room,uint64_t page){
        if(body.empty())return;
        std::vector<size_t> starts{0};float maxPage=0,h=0;
        for(size_t i=0;i<body.size();++i){
            if(h&&h+body[i].height>room){
                starts.push_back(i);maxPage=std::max(h,maxPage);h=0;
            }
            h+=body[i].height;width=std::max(width,body[i].width);
        }
        maxPage=std::max(maxPage,h);multipage=starts.size()>1;
        size_t n=page%starts.size();starts.push_back(body.size());
        float target=height+maxPage;
        for(size_t i=starts[n];i<starts[n+1];++i)add(std::move(body[i]));
        lines.back().height+=std::max(0.f,target-height);
        height=target;
    }
};
}
