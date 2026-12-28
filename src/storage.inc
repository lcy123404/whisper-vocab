// Included by platform.hpp inside app. Old profiles are always read-only.
int brokenBooks=0;
bool migrated=false;
void tick(){engine.clockAt(int64_t(time(nullptr)),today());}
void loadWords(Deck&d){
    if(!d.words.empty())return;
    string raw=readFile(fs::path(wide(d.path)));
    if(!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,raw.data(),int(raw.size()),nullptr,0))throw runtime_error("utf8");
    if(d.imported)d.words=readDeck(raw,d.id,d.title).words;
    else d.words=loadPack(raw);
    d.total=int(d.words.size());
}
bool prepareDeck(Deck &d){
    try{
        loadWords(d);d.broken=false;
        if(d.imported)engine.state.counts[d.id]=d.total;
        return true;
    }catch(...){d.broken=true;return false;}
}
void fallback(){
    tick();ensureActive(engine,decks,prepareDeck);
}
void chooseActive(Deck&d,bool restoring=false){
    loadWords(d);tick();engine.select(d,restoring);
}
void load(){
    wchar_t buf[MAX_PATH];
    if(FAILED(SHGetFolderPathW(nullptr,CSIDL_LOCAL_APPDATA|CSIDL_FLAG_CREATE,nullptr,SHGFP_TYPE_CURRENT,buf)))
        throw runtime_error("profile");
    fs::path old=fs::path(buf)/L"WhisperPublic";
    base=old/L"1.5";fs::create_directories(base/L"decks");
    auto hasState=[](const fs::path &dir){
        return fs::exists(dir/L"state.json")||fs::exists(dir/L"previous.json");
    };
    if(hasState(base)){
        unreadable=true;
        for(auto name:{L"state.json",L"previous.json"}){
            try{
                auto j=J::parse(readFile(base/name,256*1024*1024));
                if(!j.is_object()||!j.contains("prefs")||j.value("schema",0)!=15)continue;
                engine.state=j.get<State>();engine.state.validate(false);
                backupRecovered=wstring(name)!=L"state.json";unreadable=false;break;
            }catch(...){}
        }
        if(unreadable)throw runtime_error("state");
    }else{
        // Never migrate deck IDs, indices, memories, notes or counters into a new lexicon.
        for(auto folder:{old/L"1.4"}){
            if(!hasState(folder))continue;
            J previous;
            for(auto name:{L"state.json",L"previous.json"}){
                try{
                    auto j=J::parse(readFile(folder/name,256*1024*1024));
                    engine.state=preferencesOnly(j);previous=move(j);migrated=true;break;
                }catch(...){}
            }
            if(!migrated)continue;
            // 1.5 intentionally does not copy old custom decks or progress.
            break;
        }
        migrated=true;
    }
    tick();
    decks.emplace_back(make_unique<Deck>(demoDeck()));
    auto registerDeck=[](string id,string title,int count,fs::path path,bool custom){
        if(engine.state.titles.count(id))title=engine.state.titles[id];
        auto d=make_unique<Deck>();d->id=id;d->title=title;d->total=count;
        d->path=utf8(path.wstring());d->imported=custom;
        if(custom){
            auto it=engine.state.counts.find(id);
            if(it!=engine.state.counts.end()&&it->second>0)d->total=it->second;
            else if(prepareDeck(*d))vector<Word>().swap(d->words);
            else ++brokenBooks;
        }
        decks.emplace_back(move(d));
    };
    for(auto&entry:fs::directory_iterator(base/L"decks")){
        auto f=entry.path();if(f.extension()!=L".json"||!entry.is_regular_file())continue;
        auto s=utf8(f.stem().wstring());
        if(s.rfind("user_",0)!=0)continue;
        registerDeck(s,s.substr(s.find('_')+1),0,f,true);
    }
    fallback();
}
extern W uiFont;
struct FieldDialog{
    W title,label,value;bool multi=false,detail=false;
    HFONT font=nullptr;
    ~FieldDialog(){if(font)DeleteObject(font);}
};
INT_PTR CALLBACK editProc(HWND h,UINT m,WPARAM w,LPARAM l){
    if(m==WM_INITDIALOG){
        auto data=(FieldDialog*)l;SetWindowLongPtrW(h,DWLP_USER,l);
        // Match the installed Chinese UI font even in a non-Chinese system locale.
        auto dc=GetDC(h);int dpi=GetDeviceCaps(dc,LOGPIXELSY);ReleaseDC(h,dc);
        data->font=CreateFontW(-MulDiv(11,dpi,72),0,0,0,FW_SEMIBOLD,0,0,0,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,
            CLIP_DEFAULT_PRECIS,DEFAULT_QUALITY,DEFAULT_PITCH,uiFont.c_str());
        if(data->font)for(int child:{110,111,IDOK,IDCANCEL})SendDlgItemMessageW(h,child,WM_SETFONT,WPARAM(data->font),TRUE);
        SetWindowTextW(h,data->title.c_str());SetDlgItemTextW(h,110,data->label.c_str());
        SendDlgItemMessageW(h,111,EM_LIMITTEXT,data->multi?65535:100,0);
        if(data->detail){
            SendDlgItemMessageW(h,111,EM_SETREADONLY,TRUE,0);
            ShowWindow(GetDlgItem(h,IDCANCEL),SW_HIDE);
        }
        SetDlgItemTextW(h,111,data->value.c_str());
        SetFocus(GetDlgItem(h,111));SendDlgItemMessageW(h,111,EM_SETSEL,0,data->detail?0:-1);return FALSE;
    }
    if(m==WM_COMMAND&&LOWORD(w)==IDOK){
        auto data=(FieldDialog*)GetWindowLongPtrW(h,DWLP_USER);
        if(!data->detail){
            W b(GetWindowTextLengthW(GetDlgItem(h,111))+1,0);
            b.resize(GetDlgItemTextW(h,111,b.data(),int(b.size())));
            data->value=data->multi?move(b):wide(clean(utf8(b)));
        }
        EndDialog(h,IDOK);return TRUE;
    }
    if(m==WM_COMMAND&&LOWORD(w)==IDCANCEL){EndDialog(h,IDCANCEL);return TRUE;}
    return FALSE;
}
bool askText(W title,W label,W &value){
    FieldDialog d{move(title),move(label),value};
    if(DialogBoxParamW(mod,MAKEINTRESOURCEW(220),panel,editProc,LPARAM(&d))!=IDOK)return false;
    value=d.value;return true;
}
W fileDialog(bool saving,W name=L"",bool json=false){
    wchar_t file[32768]{};lstrcpynW(file,name.c_str(),32768);
    OPENFILENAMEW o{};o.lStructSize=sizeof o;o.hwndOwner=panel;
    o.lpstrFilter=saving?(json?L"JSON (*.json)\0*.json\0\0":L"Excel CSV (*.csv)\0*.csv\0\0"):
        L"本地词表 (*.csv;*.json;*.tsv;*.txt)\0*.csv;*.json;*.tsv;*.txt\0\0";
    o.lpstrFile=file;o.nMaxFile=32768;o.lpstrDefExt=saving?(json?L"json":L"csv"):nullptr;
    o.Flags=OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR|OFN_DONTADDTORECENT|(saving?OFN_OVERWRITEPROMPT:OFN_FILEMUSTEXIST);
    return (saving?GetSaveFileNameW(&o):GetOpenFileNameW(&o))?file:L"";
}
void exportWords(const vector<Word>&items,W title,bool json=false){
    W path=fileDialog(true,title+(json?L".json":L".csv"),json);
    if(path.empty())return;
    try{
        fs::path file(path);if(folded(utf8(file.extension().wstring()))!=(json?".json":".csv"))throw runtime_error("extension");
        auto text=json?writeJSON(items):writeCSV(items);writeAtomic(file,text);
        MessageBoxW(panel,L"已保存。",L"Whisper",MB_OK);
    }catch(...){MessageBoxW(panel,L"保存失败。请检查扩展名、目录权限和文件占用情况。",L"Whisper",MB_ICONWARNING);}
}
void importFile(int kind=-1,bool create=false){
    fs::path f;
    try{
        string raw;
        if(create){
            FieldDialog edit{L"新建词库",L"每行输入一个英文单词，可用竖线添加中文释义。例如  maintain | 维持；维护。也可粘贴两列表格。",L"",true};
            if(DialogBoxParamW(mod,MAKEINTRESOURCEW(221),panel,editProc,LPARAM(&edit))!=IDOK||edit.value.empty())return;
            raw=utf8(edit.value);
        }else{
            f=fileDialog(false);if(f.empty())return;raw=readFile(f);
        }
        if(!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,raw.data(),int(raw.size()),nullptr,0))throw runtime_error("utf8");
        set<string> existing;
        if(kind>=0)for(auto &pair:engine.state.notes[kind])existing.insert(pair.first);
        auto info=create?parseNewWords(move(raw)):parseInput(move(raw),folded(utf8(f.extension().wstring())),existing);
        W report=L"数据行 "+num(info.total)+L"   可新增 "+num(info.words.size())+L"   重复 "+num(info.duplicate)+
            L"   空行 "+num(info.blank)+L"   无效 "+num(info.invalid)+L"\n新词中缺释义 "+num(info.noMeaning)+
            L"   缺词性 "+num(info.noPos)+L"   缺音标 "+num(info.noIPA);
        for(int i=0;i<min(3,int(info.words.size()));i++){
            auto &w=info.words[i];report+=L"\n"+wide(w.name)+L"   "+wide(w.pos+" "+w.meaning).substr(0,36);
        }
        if(info.words.empty()){MessageBoxW(panel,report.c_str(),L"没有可以新增的词条",MB_ICONINFORMATION);return;}
        report+=L"\n\n请确认你有权使用数据。继续导入？";
        if(MessageBoxW(panel,report.c_str(),L"导入预览 · UTF-8",MB_OKCANCEL|MB_ICONINFORMATION)!=IDOK)return;
        W title=create?L"我的词库":f.stem().wstring().substr(0,52);
        if(kind<0&&(!askText(L"新词库",L"给词库起一个名字",title)||title.empty()))return;
        FILETIME t{};GetSystemTimeAsFileTime(&t);
        string id="user_"+to_string((uint64_t(t.dwHighDateTime)<<32)|t.dwLowDateTime);
        tick();
        if(kind<0){
            auto out=base/L"decks"/(wide(id)+L".json");
            auto bytes=writeJSON(info.words);
            if(bytes.size()>32*1024*1024||fs::exists(out))throw runtime_error("size");
            writeAtomic(out,bytes);
            auto d=make_unique<Deck>(Deck{id,utf8(title),move(info.words)});
            d->total=int(d->words.size());d->imported=true;d->path=utf8(out.wstring());
            engine.state.counts[id]=d->total;engine.state.titles[id]=d->title;decks.emplace_back(move(d));
        }else{
            auto &book=engine.state.notes[kind];int idx=0;
            if(book.size()+info.words.size()>60000)throw runtime_error("limit");
            for(auto &w:info.words){
                auto key=Engine::memoryKey(w);book.emplace(key,Card{move(w),utf8(title),id,idx++,0,0,0,true,engine.now});
            }
        }
        save();
    }catch(...){
        MessageBoxW(panel,L"未导入。请检查编码、文件格式或大小。使用 UTF-8，最多 32 MiB、6 万行，至少一条有效英文词头。",L"Whisper",MB_ICONWARNING);
    }
}
