int pressedChord(int vk){
    int modmask=(GetKeyState(VK_CONTROL)<0?2:0)|(GetKeyState(VK_MENU)<0?1:0)|(GetKeyState(VK_SHIFT)<0?4:0);
    return chord(modmask,vk);
}
W nameOf(int key){return keyLabel(key>>8,key&255);}
W actionName(int i){
    static const W labels[]={L"显示 / 隐藏",L"暂停并隐藏",L"朗读当前词",L"收入生词本",L"收入错题本",L"跳过并切换",L"重新拼写本词",L"退格纠错"};
    return labels[i];
}
void commitKeys(Keys k){
    if(!validKeys(k)){bindingError=L"请避开普通输入、系统保留键及重复的快捷键。";redraw();return;}
    if(!bind(k[0]>>8,k[0]&255)){
        bindingError=globalId?L"该全局组合已被占用，仍使用原快捷键。":L"注册失败，请换一个全局组合。";redraw();return;
    }
    engine.state.bindings=k;prefs.speakKey=k[Speak]&255;
    bindingError.clear();save();redraw();
}
void stopCapture(){
    recording=-1;KillTimer(panel,44);
}
void capture(int code){
    int idx=recording;if(idx<0)return;
    if((code&255)==VK_MENU||(code&255)==VK_CONTROL||(code&255)==VK_SHIFT)return;
    stopCapture();
    Keys k=engine.state.bindings;
    if(!safeBinding(idx,code)){
        bindingError=L"该按键可能干扰文字输入或系统操作，请换用功能键或组合键。";
        redraw();return;
    }
    for(int i=0;i<CommandCount;++i)if(i!=idx&&code==k[i]){
        bindingError=L"与「"+actionName(i)+L"」冲突，未修改。";redraw();return;
    }
    k[idx]=code;commitKeys(k);
}
void startCapture(int idx){
    bool same=recording==idx;stopCapture();bindingError.clear();
    if(!same){recording=idx;SetTimer(panel,44,8000,nullptr);}
    redraw();
}
void selectDeck(int idx){
    try{chooseActive(*decks.at(idx));apply();}
    catch(...){MessageBoxW(panel,L"词库缺失或损坏。请恢复原文件后再试。",L"Whisper",MB_ICONWARNING);}
}
void chooseChapter(){
    auto &b=engine.regular();
    int count=int(engine.items().size()),n=-1,chapters=(count+19)/20;if(!count){MessageBoxW(panel,L"当前词库没有可练习的句子。",L"Whisper",MB_OK);return;}
    if(chapters>30){
        W s=num(b.chapter);
        if(!askText(L"选择章节",L"输入 1 到 "+num(chapters)+L" 的章节号，每章 20 词。输入 0 选全部。",s))return;
        if(s.empty()||s.size()>6||s.find_first_not_of(L"0123456789")!=W::npos||stoi(s)>chapters){
            MessageBoxW(panel,L"请输入范围内的整数。",L"Whisper",MB_ICONWARNING);return;
        }
        n=stoi(s);
    }else{
        vector<W> items{L"全部章节"};
        for(int i=0;i<count;i+=chapterSize)items.push_back(L"第 "+num(i/20+1)+L" 章   "+num(i+1)+L"–"+num(min(count,i+20)));
        n=choose(items,b.chapter);
    }
    if(n>=0&&n!=b.chapter&&confirm(L"切换章节会重置本库的浏览位置与本次输入，保留记忆阶段、词本和日统计。继续？")){
        tick();engine.restart(n,engine.state.mode==2,false);apply();
    }
}
void chooseMode(){
    int n=choose({L"智能 · 每 5 词穿插复习",L"顺序 · 新词优先",L"乱序 · 新词优先",L"只复习生词本",L"只复习错题本"},engine.state.drill?engine.state.drill+2:engine.state.mode);
    if(n<0)return;
    if(n>=3){
        if(engine.state.notes[n-3].empty()){MessageBoxW(panel,L"请先收录词条。",L"Whisper",MB_OK);return;}
        engine.startBook(n-3);apply();return;
    }
    if(engine.state.mode!=n&& !confirm(L"调整学习顺序将重排本章剩余词，保留学习记录。继续？"))return;
    tick();engine.leaveBook();engine.state.mode=n;auto &b=engine.regular();
    if(b.shuffle!=(n==2)){
        b.shuffle=n==2;engine.orderForBook();
        b.cursor=int(find(engine.order.begin(),engine.order.end(),b.current)-engine.order.begin());
    }
    engine.refresh();apply();
}
void setIntervals(){
    auto &m=engine.state.minutes;W s;
    for(int n:m)s+=(s.empty()?L"":L",")+num(n);
    if(!askText(L"复习间隔",L"依次填写六个递增的分钟数，用英文逗号分隔。每段最长一年。",s))return;
    stringstream input(utf8(s));Intervals values{};char c;
    bool ok=true;
    for(int i=0;i<6;i++){
        if((i&&(!(input>>c)||c!=','))||!(input>>values[i])){ok=false;break;}
    }
    if(!ok||(input>>c)||!validIntervals(values)){
        MessageBoxW(panel,L"请输入六个严格递增的整数，范围 1 至 525600。",L"Whisper",MB_ICONWARNING);return;}
    m=values;apply();
}
W timeSpan(int minutes){
    if(minutes%1440==0)return num(minutes/1440)+L" 天";
    if(minutes%60==0)return num(minutes/60)+L" 小时";
    return num(minutes)+L" 分钟";
}
void templateFile(bool blank){
    int n=choose({L"Excel · UTF-8 CSV",L"Qwerty JSON"},-1);if(n<0)return;
    vector<Word> v;
    if(!blank){
        v.push_back({"maintain","meɪnˈteɪn","meɪnˈteɪn","vt.","维持；维护","maintain equipment｜维护设备","We maintain the pumps.｜我们负责维护水泵。"});
        v.push_back({"book","bʊk","bʊk","n.","书","read a book｜读书","I left my book on the train.｜我把书落在火车上了。"});
    }else if(n)v.push_back({});
    exportWords(v,blank?L"Whisper-template":L"Whisper-example",n==1);
}
int listOffset[3]{},filterId[3]{};
string findText[3];
void findItems(int group){
    W val=wide(findText[group]);
    if(askText(group==2?L"查找词库":L"搜索词条",group==2?L"输入词库名称，留空显示全部。":L"按单词、释义或来源搜索，留空显示全部。",val)){
        findText[group]=folded(utf8(val));listOffset[group]=0;redraw();
    }
}
void tuneRules(int kind,bool remove){
    auto &r=engine.state.rules[kind];int &v=remove?r.remove:r.threshold;W s=num(v);
    W label=remove?L"无错完成几次后移出？输入 0 永不自动移除。手动词最少两次。":
        kind?L"同一个词连续几个练习词次出错后收录？0 表示仅手动。":L"同一个词连续独立输错几次后收录？0 表示仅手动。";
    if(!askText(remove?L"掌握规则":L"收录规则",label,s))return;
    if(s.empty()||s.size()>2||s.find_first_not_of(L"0123456789")!=W::npos){
        MessageBoxW(panel,L"请输入 0 至 99 的整数。",L"Whisper",MB_ICONWARNING);return;}
    v=stoi(s);apply();
}
#include "library.inc"
void chooseNote(int k,const string&key,bool single){
    if(engine.state.notes[k].empty())return;
    engine.startBook(k,key,single);apply();
    MessageBoxW(panel,(L"已选择"+W(single?L"单词":L"词本")+L"练习。按 "+nameOf(engine.state.bindings[0])+L" 唤起，原词库输入已保留。").c_str(),L"Whisper",MB_OK);
}
void exportNotebook(int k){
    vector<Word> data;for(auto &item:engine.state.notes[k])data.push_back(item.second.word);
    if(data.empty()){MessageBoxW(panel,L"词本暂无内容。",L"Whisper",MB_OK);return;}
    if(any_of(data.begin(),data.end(),[](const Word&w){return w.sentence;})){
        // JSON preserves target word, IPA and full sentence metadata.
        exportWords(data,k?L"Whisper-errors":L"Whisper-words",true);return;
    }
    int n=choose({L"Excel · UTF-8 CSV",L"Qwerty JSON"},-1);
    if(n>=0)exportWords(data,k?L"Whisper-errors":L"Whisper-words",n==1);
}
const W sections[]={L"外观",L"学习",L"交互",L"发音",L"快捷键",L"词库管理",L"生词本",L"错题本",L"复习计划"};
const int navOrder[]={0,1,5,6,7,8,2,3,4};

