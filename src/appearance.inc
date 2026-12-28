    void inkControl(float x,float y,W name,U&ink){
        text(name,x,y,64,34,14);
        box(x+65,y,129,34,7,white,16,white,43);
        box(x+72,y+6,23,22,5,ink,255,white,120);
        wchar_t code[12]{};swprintf(code,12,L"#%06X",unsigned(ink&0xffffff));
        text(code,x+96,y,95,34,13.5,white,1,true,latinFont);
        hit(x+65,y,34,34,[&ink]{pickColor(ink);});
        hit(x+99,y,95,34,[&ink,name,hex=W(code)]{
            W value=hex;
            while(askText(name+L"颜色",L"输入 #RRGGBB，例如 #9DF9B9。也可点击色块打开色板。",value)){
                if(parseHex(utf8(value),ink)){apply();break;}
                MessageBoxW(panel,L"请输入 # 和六位十六进制颜色值。原颜色已保留。",L"颜色格式有误",MB_ICONWARNING);
            }
        });
    }
    void adjust(float x,float y,W title,int &value,int lo,int hi){
        text(title,x,y,62,34,14);
        stepper(x+62,y,136,value,lo,hi);
        hit(x+94,y,72,34,[&value,lo,hi,title]{
            W s=num(value);
            if(!askText(title,L"输入 "+num(lo)+L" 到 "+num(hi)+L" 的整数，单位为逻辑像素。",s))return;
            if(s.empty()||s.size()>3||s.find_first_not_of(L"0123456789")!=W::npos||stoi(s)<lo||stoi(s)>hi){
                MessageBoxW(panel,L"数值不在允许范围，已保留原设置。",L"Whisper",MB_ICONWARNING);return;
            }
            value=stoi(s);apply();
        });
    }
    void appearance(){
        btn(L"恢复默认",829,23,103,resetAppearance);
        btn(demoError?L"预览正确输入":L"预览错误输入",674,23,142,[]{demoError=!demoError;redraw();});
        preview();
        static const W names[]={L"英文主行",L"音标与词性",L"中文释义",L"例句与短语",L"底部提示",L"连击"};
        for(int i=0;i<ZoneCount;i++)btn(names[i],254+114*i,259,108,[i]{styleZone=i;selected=hover=-1;redraw();},styleZone==i);
        card(303,153);auto &t=prefs.styles[styleZone];
        adjust(274,316,L"字号",t.size,minSize(styleZone),maxSize(styleZone));
        adjust(494,316,L"字间距",t.tracking,0,20);
        adjust(714,316,styleZone==MainText?L"下间距":L"上间距",t.gap,0,40);
        inkControl(274,365,styleZone==MainText?L"待输入":L"文字色",t.ink);
        if(styleZone==MainText){
            inkControl(494,365,L"正确",prefs.good);
            inkControl(714,365,L"错误",prefs.bad);
        }else{
            text(styleZone==SoundText||styleZone==Definition?L"音标与释义上间距一致时，空间足够就会同行显示。":
                 styleZone==Notice?L"同时调整词库名、练习类型和收录提示。":
                 styleZone==Streak?L"独立设置连击文字，不会改变正确字符的颜色。":L"单词模式短语和例句共用此样式。句子翻译用中文释义样式。",
                 495,363,418,38,13.5,muted);
        }
        text(L"点击色块打开色板，点击色值输入 #RRGGBB。点击数值可直接输入。",274,408,544,36,13,muted);
        btn(L"重置本区",813,410,99,[]{
            Preferences v;prefs.styles[styleZone]=v.styles[styleZone];
            if(styleZone==MainText){prefs.good=v.good;prefs.bad=v.bad;}apply();
        },false,mint,30);
        card(468,175);
        text(L"英文字体",274,469,82,57);dropdown(wide(prefs.font),354,481,190,pickFont);
        text(L"不透明度",572,469,82,57);slider(657,481,254,prefs.opacity,25);
        rule(526);
        text(L"音标",274,527,68,56);toggleSwitch(357,544,prefs.showIPA);
        text(L"词性",431,527,69,56);toggleSwitch(505,544,prefs.showPos);
        text(L"中文释义",585,527,96,56);toggleSwitch(682,544,prefs.showDef);
        text(L"连击",793,527,72,56);toggleSwitch(872,544,engine.state.showStreak);rule(583);
        text(L"上下文",274,584,80,58);
        const vector<W> labels={L"仅单词",L"常用短语",L"简短例句"};
        dropdown(labels[prefs.mode],354,596,190,[labels]{
            int i=choose(labels,prefs.mode);if(i>=0){prefs.mode=i;apply();}
        });
        text(L"位置",572,584,65,58);
        W current=prefs.monitor.empty()?(prefs.y<.3?L"顶部居中":prefs.y<.65?L"屏幕中央":L"底部居中"):L"已拖动定位";
        dropdown(current,629,596,177,[]{
            vector<W>a={L"主屏 · 底部居中",L"主屏 · 屏幕中央",L"主屏 · 顶部居中"};
            int i=choose(a,-1);if(i>=0){prefs.monitor="";prefs.x=.5;prefs.y=i==0?.82:i==1?.5:.18;apply();}
        });
        btn(L"重置位置",815,596,96,resetPosition);
    }
