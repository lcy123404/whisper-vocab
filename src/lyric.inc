BookNotice toast;
uint64_t textPage=0,pageSince=0;
bool multipage=false;
const Word *shown=nullptr;
// The app paints exclusively on its UI thread. Reuse metrics and fonts across keystrokes.
struct GlyphFont{
    Font face;
    StringFormat format;
    map<W,float> widths;
    GlyphFont(const W&name,float size):face(name.c_str(),size,FontStyleRegular,UnitPixel),format(StringFormat::GenericTypographic()){
        format.SetFormatFlags(format.GetFormatFlags()|StringFormatFlagsMeasureTrailingSpaces|StringFormatFlagsNoWrap|StringFormatFlagsNoClip);
    }
};
map<pair<W,float>,unique_ptr<GlyphFont>> glyphFonts;
GlyphFont &useFont(const W&name,float size){
    if(glyphFonts.size()>48)glyphFonts.clear();
    auto &ptr=glyphFonts[{name,size}];
    if(!ptr)ptr=make_unique<GlyphFont>(name,size);
    return *ptr;
}

W deckLabel(){
    if(engine.state.drill)return engine.state.drill==1?L"生词本":L"错题本";
    return engine.deck?wide(engine.deck->title):L"基础通用";
}
Layout layout(Graphics &g,const Word&w,const string &typed,const Preferences&c,float limit,
              float maxHeight=550,unsigned notice=0,bool preview=false,uint64_t page=0){
    Layout l;
    const auto &styles=c.styles;
    const float content=max(200.f,limit-32.f);
    auto measure=[&](Zone zone,const W&face,W text){
        const auto&t=styles[zone];float size=float(t.size);if(zone==MainText&&w.sentence&&t.size==48)size=38.f;
        auto& font=useFont(face,size);auto &f=font.face;auto &fmt=font.format;
        Run run{{},face,0,max(f.GetHeight(&g)+2,size*1.31f+2),size,float(t.tracking),zone};
        auto &cache=font.widths;if(cache.size()>4096)cache.clear();
        for(int i=0;i<int(text.size());){
            int a=i++;if(text[a]>=0xd800&&text[a]<=0xdbff&&i<int(text.size())&&text[i]>=0xdc00&&text[i]<=0xdfff)++i;
            while(i<int(text.size())&&((text[i]>=0x300&&text[i]<=0x36f)||(text[i]>=0xfe00&&text[i]<=0xfe0f)))++i;
            auto key=text.substr(a,i-a);
            auto [it,fresh]=cache.try_emplace(key);
            if(fresh){
                RectF bounds{};g.MeasureString(key.c_str(),int(key.size()),&f,PointF(0,0),&fmt,&bounds);
                it->second=max(bounds.Width,(key[0]>=0x2e80?1.f:.21f)*size);

            }
            run.append({move(key),zone==MainText&&c.dictation?max(it->second,.54f*size):it->second,a});
        }
        return run;
    };
    W letters=wide(w.name);
    for(int i=0;i<int(letters.size());i++){
        if(i<int(typed.size())){if(c.dictation||!hit(w,i,typed[i]))letters[i]=typed[i];}
        else if(c.dictation&&letters[i]!=L' ')letters[i]=L'·';
    }
    auto main=measure(MainText,wide(c.font),letters);
    // Limit the number of main lines even at 96 px on a small high-DPI monitor.
    float ratio=min(1.f,sqrtf((maxHeight*.56f*content)/max(1.f,main.width*main.height)));
    if(ratio<1){
        for(auto &g:main.glyphs)g.advance*=ratio;
        main.size*=ratio;main.width*=ratio;main.height*=ratio;main.tracking*=ratio;
    }
    for(auto &run:wrap(main,content)){Line row;row.add(move(run));l.add(move(row));}
    l.lines.back().height+=styles[MainText].gap;l.height+=styles[MainText].gap;
    vector<Line> body,footer;
    auto block=[&](const Run&r,vector<Line>&to,bool temp=false){
        bool first=true;
        for(auto&part:wrap(r,content)){
            Line row;row.add(move(part),0,first?styles[r.zone].gap:0,0,temp);
            to.push_back(move(row));first=false;
        }
    };
    W phon;
    if(c.showIPA&&!w.phone(c.british).empty())phon=wide("/"+w.phone(c.british)+"/");
    if(c.showPos&&!w.pos.empty())phon+=(phon.empty()?W():L"   ")+wide(w.pos);
    auto ipa=measure(SoundText,ipaFont,phon);
    auto def=measure(Definition,uiFont,(c.showDef||w.sentence)?wide(w.meaning):L"");
    if(w.sentence){
        // A: unobtrusive desktop lyrics. Sentence translation gets its own line.
        block(def,body);
        auto target=measure(SoundText,wide(c.font),wide(w.targetWord));
        // Keep the most relevant first senses within a compact hint; full dictionary in word mode.
        W gloss=wide(w.targetMeaning);
        auto stop=gloss.find(L"  ·  ");if(stop!=W::npos)gloss.resize(stop);
        if(gloss.size()>30){auto cut=gloss.find_last_of(L"；，",28);gloss.resize(cut!=W::npos&&cut>4?cut:27);gloss+=L"…";}
        auto meaning=measure(Definition,uiFont,c.showDef?gloss:L"");
        float total=target.width+ipa.width+meaning.width+40;
        if(total<=content){
            Line row;if(target.width)row.add(move(target),0,styles[SoundText].gap);
            if(ipa.width)row.add(move(ipa),row.pieces.empty()?0:20,styles[SoundText].gap);
            if(meaning.width)row.add(move(meaning),row.pieces.empty()?0:20,styles[Definition].gap);
            if(!row.pieces.empty())body.push_back(move(row));
        }else{block(target,body);block(ipa,body);block(meaning,body);}
    }else{
        if(ipa.width&&def.width&&ipa.width+def.width+12<=content&&styles[SoundText].gap==styles[Definition].gap){
            Line row;float top=styles[SoundText].gap,h=max(ipa.height,def.height);
            float dy1=(h-ipa.height)/2,dy2=(h-def.height)/2;
            row.add(move(ipa),0,top+dy1);row.add(move(def),12,top+dy2);body.push_back(move(row));
        }else{block(ipa,body);block(def,body);}
        block(measure(Context,uiFont,wide(contextLine(w,c))),body);
    }
    auto label=measure(Notice,uiFont,deckLabel()+L" · "+(w.sentence?(c.dictation?L"句子默写 · ":L"句子跟打 · "):L"")+
        (preview||!engine.available()||engine.limit||!engine.isReview()?(w.sentence?L"新句":L"新词"):L"复习"));
    auto streak=measure(Streak,uiFont,engine.state.showStreak?
        L"连续正确 "+num(preview?12:engine.state.streak)+(w.sentence?L" 句":L" 词"):W());
    auto hint=measure(Notice,uiFont,notice==3?L"已收入两本":notice==1?L"已收入生词本":L"已收入错题本");
    auto reserve=measure(Notice,uiFont,L"已收入生词本").width;
    if(label.width+streak.width+reserve+36<=content){
        Line row;
        row.add(move(label),0,styles[Notice].gap);
        if(engine.state.showStreak)row.add(move(streak),18,styles[Streak].gap);
        row.add(move(hint),18,styles[Notice].gap,reserve,true);
        footer.push_back(move(row));
    }else{
        block(label,footer);
        if(streak.width+reserve+18<content){
            Line row;if(streak.width)row.add(move(streak),0,styles[Streak].gap);
            row.add(move(hint),18,styles[Notice].gap,reserve,true);
            footer.push_back(move(row));
        }else{block(streak,footer);block(hint,footer,true);}
    }
    float bottom=0;for(auto &r:footer)bottom+=r.height;
    l.details(body,max(80.f,maxHeight-l.height-bottom-12),page);
    for(auto &r:footer)l.add(move(r));
    l.width=min(limit,max(330.f,l.width+32));l.height+=10;
    return l;
}
void drawLyric(Paint&d,const Layout&l,const Word&w,const string&typed,const Preferences&c,
               float center,float y,unsigned notice=0,bool preview=false){
    y+=4;bool caret=false;
    for(const auto &row:l.lines){
        for(const auto &p:row.pieces){
            if(p.temporary&&!notice)continue;
            const Run&r=p.run;
            float x=center-row.width/2+p.x,top=y+p.top;
            float opacity=p.temporary&&!preview?toast.alpha(GetTickCount64()):1.f;
            U base=c.styles[r.zone].ink;
            auto &font=useFont(r.face,r.size);
            float startY=top+(r.height-font.face.GetHeight(&d.g))*.5f;
            auto paintSpan=[&](float left,const W &text,U ink){
                float edge=r.zone==MainText?1.22f:.92f;
                bool light=(((ink>>16)&255)*30+((ink>>8)&255)*59+(ink&255)*11)>13000;
                SolidBrush outline(color(light?0x031325:0xffffff,int(136*opacity)));
                SolidBrush fill(color(ink,int(255*opacity)));
                auto draw=[&](float dx,float dy,Brush&brush){
                    d.g.DrawString(text.c_str(),int(text.size()),&font.face,PointF(left+dx,startY+dy),&font.format,&brush);
                };
                draw(-edge,0,outline);draw(edge,0,outline);draw(0,-edge,outline);draw(0,edge,outline);
                draw(0,edge+1,outline);draw(0,0,fill);
            };
            // Runs without extra tracking can be drawn in a single call with the same
            // typographic metrics used by the line breaker. Preserve per-letter feedback.
            if(r.zone!=MainText&&r.tracking==0){
                W text;for(const auto &cell:r.glyphs)text+=cell.text;
                RectF bounds{};d.g.MeasureString(text.c_str(),int(text.size()),&font.face,PointF(0,0),&font.format,&bounds);
                if(bounds.Width<=r.width+1){
                    paintSpan(x+(r.width-bounds.Width)*.5f,text,base);continue;
                }
            }
            auto mark=[&](float at){
                float mid=top+(r.height-r.size)*.5f;
                d.box(at-1.7f,mid,3.4f,r.size,1.65f,0x001A25,130);
                d.box(at-.85f,mid,1.7f,r.size,.8f,c.good);caret=true;
            };
            for(auto &cell:r.glyphs){
                bool main=r.zone==MainText,done=main&&cell.index<int(typed.size());
                bool bad=done&&!hit(w,cell.index,typed[cell.index]);
                if(main&&!caret&&!done)mark(x-(cell.index?r.tracking/2:1));
                U ink=done?(bad?c.bad:c.good):base;
                if(cell.text!=L" "){
                    auto it=font.widths.find(cell.text);
                    float extra=it==font.widths.end()?0:max(0.f,cell.advance-it->second)*.5f;
                    paintSpan(x+extra,cell.text,ink);
                }
                if(bad)d.line(x,top+r.height*.88f,x+cell.advance,top+r.height*.88f,c.bad,2);
                x+=cell.advance+r.tracking;
            }
            if(r.zone==MainText&&!caret&&r.glyphs.back().index+1==int(w.name.size()))mark(x-r.tracking*.5f);
        }
        y+=row.height;
    }
}
