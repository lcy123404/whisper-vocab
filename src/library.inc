// Library actions run only from the settings panel. Previews load word data,
// never select a deck and never touch practice state.
constexpr int libraryRows=7;
bool trashOpen=false;
void cancelPreview(){detailRow=-1;browser.close();hover=selected=pressed=-1;redraw();}
void viewTrash(bool trash){
    trashOpen=trash;listOffset[2]=filterId[2]=0;findText[2].clear();cancelPreview();
}
void inspectDeck(int i){
    auto &d=*decks.at(i);
    if(!prepareDeck(d)){MessageBoxW(panel,L"无法读取词库，请检查原文件。",L"Whisper",MB_ICONWARNING);return;}
    browser.search(i,d,"");hover=selected=pressed=-1;redraw();
}
void searchWords(){
    W s=wide(browser.query);
    if(askText(L"搜索词表",L"输入英文单词或中文释义的一部分，留空显示全部。",s)){
        browser.search(browser.index,*decks.at(browser.index),utf8(s));redraw();
    }
}
void jumpWords(){
    W value=num(browser.page());
    if(!askText(L"跳到指定页",L"输入页码，范围 1 至 "+num(browser.pages())+L"。",value))return;
    if(value.empty()||value.size()>6||value.find_first_not_of(L"0123456789")!=W::npos||stoi(value)<1||stoi(value)>browser.pages()){
        MessageBoxW(panel,L"请输入有效页码。",L"Whisper",MB_ICONWARNING);return;
    }
    browser.go(stoi(value));redraw();
}
W present(const string &v){return v.empty()?L"—":wide(v);}
W phonetic(const string &v){return v.empty()?L"—":L"/"+wide(v)+L"/";}
void openDetail(int row){
    if(row<0||row>=int(browser.matches.size()))return;
    detailRow=row;browser.go(row/Browser::pageSize+1);selected=hover=pressed=-1;redraw();
}
void closeDetail(){detailRow=-1;selected=hover=pressed=-1;redraw();}
void wordDetails(int index,int pos){
    const auto &d=*decks.at(index);const auto &w=d.words.at(pos);
    W body=L"单词    "+wide(w.name)+L"\r\n词性    "+present(w.pos)+L"\r\n英音    "+phonetic(w.uk)+L"\r\n美音    "+phonetic(w.us)
          +L"\r\n\r\n释义    "+present(w.meaning)+L"\r\n\r\n短语    "+present(w.phrase)+L"\r\n\r\n例句    "+present(w.example);
    FieldDialog edit{L"单词详情",wide(d.title)+L"    /    第 "+num(pos+1)+L" 词",body,true,true};
    DialogBoxParamW(mod,MAKEINTRESOURCEW(221),panel,editProc,LPARAM(&edit));
}
void changeVisibility(int idx,bool restore){
    Deck &d=*decks.at(idx);auto &deleted=engine.state.deleted;
    if(restore){
        if(!prepareDeck(d)){
            MessageBoxW(panel,L"原文件无法读取，暂时不能恢复。",L"Whisper",MB_ICONWARNING);return;
        }
        deleted.erase(d.id);
        if(!engine.deck)fallback();
    }else{
        if(pendingRemoval!=idx)return;
        pendingRemoval=-1;
        deleted.insert(d.id);
        if(engine.deck==&d)fallback();
    }
    hover=selected=pressed=-1;apply();
}
void addLibrary(bool create){
    size_t before=decks.size();importFile(-1,create);
    if(before!=decks.size()){
        viewTrash(false);
        int count=0;
        for(auto &d:decks)if(!engine.state.deleted.count(d->id))++count;
        listOffset[2]=((count-1)/libraryRows)*libraryRows;
    }
}
void showTemplates(){
    int n=choose({L"保存空白模板",L"保存示例"},-1);
    if(n>=0)templateFile(n==0);
}
