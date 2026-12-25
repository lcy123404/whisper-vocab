    void confirmRemoval(){
        int idx=pendingRemoval;
        auto &d=*decks.at(idx);
        W action=d.imported?L"删除":L"移除";
        section(L"确认"+action+L"词库",101);
        card(145,312);
        text(wide(d.title),278,161,628,49,21,white,0,true);
        text(W(d.imported?L"用户词库":L"内置词库")+L"     /     "+(d.total?num(d.total)+L" 词":W(L"文件不可读，词数未知")),278,211,630,32,15,mint);
        rule(262);
        text(L"词库会移至回收站，随时可以恢复。",278,274,630,34,16);
        text(L"原文件、学习进度、生词本和错题本都会保留。",278,311,630,30,14.5,muted);
        text(engine.deck==&d?L"当前学习库将切换到可用词库。若没有可用库，词库练习将暂停。":
            L"当前学习库和其他词库的进度不受影响。",278,348,630,30,14.5,muted);
        if(d.title.size()>38)btn(L"查看库名",276,395,115,[idx]{MessageBoxW(panel,wide(decks.at(idx)->title).c_str(),L"Whisper",MB_OK);});
        btn(L"取消",659,395,107,[]{pendingRemoval=-1;selected=hover=pressed=-1;redraw();});
        btn(L"确认"+action,779,395,130,[idx]{changeVisibility(idx,false);},false,0xFFB7B5);
    }
    void detailPage(){
        const int idx=browser.index,n=browser.matches.at(detailRow);
        const auto &d=*decks.at(idx);const auto &w=d.words.at(n);
        btn(L"返回预览",809,23,123,closeDetail);
        text(wide(d.title)+L"   /   第 "+num(n+1)+L" 词",254,78,665,28,15,muted);
        card(124,173);
        text(wide(w.name),278,138,523,56,26,white,0,true);
        text(present(w.pos),812,138,93,56,18,mint,2,true);
        rule(201);
        text(L"英音",278,211,70,36,14,muted);
        text(phonetic(w.uk),353,211,548,36,16,white,0,false,ipaFont);
        text(L"美音",278,248,70,36,14,muted);
        text(phonetic(w.us),353,248,548,36,16,white,0,false,ipaFont);
        card(317,260);
        auto fieldLine=[&](float y,W title,const string &s){
            text(title,278,y,92,86,14,muted);
            text(present(s),386,y,522,86,16);
        };
        fieldLine(317,L"中文释义",w.meaning);rule(403);
        fieldLine(403,L"常用短语",w.phrase);rule(489);
        fieldLine(489,L"简短例句",w.example);
        btn(L"查看完整文本",254,604,133,[idx,n]{wordDetails(idx,n);});
        text(num(detailRow+1)+L" / "+num(browser.matches.size()),526,603,180,36,14,muted,2);
        if(detailRow>0)btn(L"上一个",742,605,90,[]{openDetail(detailRow-1);});
        if(detailRow+1<int(browser.matches.size()))btn(L"下一个",842,605,90,[]{openDetail(detailRow+1);});
    }
    void previewWords(){
        int idx=browser.index;
        const auto &d=*decks.at(idx);
        if(!trashOpen&&(&d!=engine.deck||engine.state.drill))
            btn(L"开始学习",665,23,131,[idx]{selectDeck(idx);cancelPreview();},true);
        btn(L"返回列表",809,23,123,cancelPreview);
        text(wide(d.title),254,69,413,34,17,white,0,true);
        text(L"共 "+num(d.words.size())+L" 词",689,69,243,34,15,mint,2);
        btn(browser.query.empty()?L"搜索英文或中文释义":L"搜索  ·  "+wide(browser.query),254,111,270,searchWords);
        if(!browser.query.empty()){
            btn(L"清除",535,111,70,[idx]{inspectDeck(idx);});
            text(L"匹配 "+num(browser.matches.size())+L" 词",620,111,301,34,14,mint,2);
        }else text(L"点击任意一行查看详情，缺失字段以 — 表示",535,111,397,34,13,muted,2);
        card(163,425);
        text(L"序号",266,164,51,39,13,muted,1);
        text(L"英文",331,164,144,39,13,muted);
        text(L"词性",494,164,59,39,13,muted);
        text(L"音标",563,164,149,39,13,muted);
        text(L"中文释义",730,164,178,39,13,muted);
        if(browser.matches.empty())text(L"没有匹配的词条，请更换关键词",268,327,650,48,16,muted,1);
        for(int j=browser.first;j<min(int(browser.matches.size()),browser.first+Browser::pageSize);++j){
            int n=browser.matches[j];const auto &w=d.words[n];
            float y=203+48*(j-browser.first);rule(y);
            text(num(n+1),265,y,53,48,12.5,muted,1);
            text(wide(w.name),331,y,154,48,15.5,white,0,true);
            text(present(w.pos),494,y,62,48,14,mint);
            text(phonetic(w.phone(prefs.british)),563,y,156,48,14.5,muted,0,false,ipaFont);
            text(present(w.meaning),730,y,183,48,14.5,white);
            hit(263,y+2,659,44,[j]{openDetail(j);});
        }
        text(L"预览不会切换词库或记录学习进度",255,603,300,42,13.5,muted);
        if(browser.pages()>1){
            btn(num(browser.page())+L" / "+num(browser.pages())+L" 页",577,606,148,jumpWords);
            if(browser.page()>1)btn(L"上一页",742,606,90,[]{browser.go(browser.page()-1);redraw();});
            if(browser.page()<browser.pages())btn(L"下一页",842,606,90,[]{browser.go(browser.page()+1);redraw();});
        }
    }
    void library(){
        if(pendingRemoval>=0){confirmRemoval();return;}
        if(browser.index>=0){if(detailRow>=0)detailPage();else previewWords();return;}
        btn(L"模板与示例",560,23,124,showTemplates);
        btn(L"新建词库",694,23,105,[]{addLibrary(true);});
        btn(L"导入词库",809,21,123,[]{addLibrary(false);},true,white,38);
        text(trashOpen?L"回收站   /   恢复后可继续原来的进度":L"当前学习   /   "+(engine.deck?wide(engine.deck->title):W(L"暂无可用词库")),254,69,676,34,15,trashOpen?muted:mint);
        searchBar(2,115);
        int removed=0;vector<int> indices;
        for(int i=0;i<int(decks.size());i++){
            const auto &d=*decks[i];int f=filterId[2];
            bool trash=engine.state.deleted.count(d.id);removed+=trash;
            if(trashOpen==trash&&(!f||f==1+int(d.imported))&&folded(d.title).find(findText[2])!=string::npos)indices.push_back(i);
        }
        btn(trashOpen?L"返回词库":L"回收站  "+num(removed),798,115,134,[]{viewTrash(!trashOpen);},false,trashOpen?mint:white);
        int first=paginate(2,indices.size(),libraryRows);card(168,422);
        if(indices.empty()){
            W msg=(filterId[2]||!findText[2].empty())?L"没有匹配的词库":trashOpen?L"回收站为空":L"还没有可用词库";
            text(msg,258,305,670,54,17,muted,1);
            if(!trashOpen&&removed)btn(L"从回收站恢复",511,378,163,[]{viewTrash(true);});
        }
        for(int j=first;j<min(first+libraryRows,int(indices.size()));++j){
            int i=indices[j];auto &d=*decks[i];float y=169+60*(j-first);
            bool current=&d==engine.deck;
            if(j!=first)rule(y);
            text(wide(d.title),274,y+4,306,28,15.5,current?mint:white,0,true);
            W tag=d.imported?L"用户词库":L"内置 · 原创示例";
            text(tag+L"     "+(d.broken?W(L"文件不可读"):num(d.total)+L" 词"),274,y+31,306,24,13,muted);
            btn(L"预览",592,y+13,68,[i]{inspectDeck(i);},false,mint);
            if(trashOpen){
                btn(L"恢复",825,y+13,86,[i]{changeVisibility(i,true);},true);
                continue;
            }
            if(d.imported)btn(L"改名",668,y+13,68,[i]{
                auto &d=*decks.at(i);W v=wide(d.title);
                if(askText(L"修改词库名",L"输入新名称",v)&&!v.empty()){d.title=engine.state.titles[d.id]=utf8(v);apply();}
            });
            if(current&&!engine.state.drill)text(L"学习中",744,y,81,60,14,mint,1,true);
            else btn(L"开始学习",744,y+13,81,[i]{selectDeck(i);},true);
            btn(d.imported?L"删除":L"移除",833,y+13,78,[i]{pendingRemoval=i;selected=hover=pressed=-1;redraw();},false,0xFFB7B5);
        }
    }
