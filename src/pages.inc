    // Additional settings pages. Actions captured by hit() outlive this paint pass.
    void counter(float x,float y,W label,W value,bool accent=false){
        text(label,x,y,152,25,13.5,muted);
        text(value,x,y+24,150,40,22,accent?mint:white,0,true);
    }
    void emptyLibrary(){
        card(112,222);
        text(L"还没有可用词库",270,146,645,42,20,white,1,true);
        text(L"可在词库管理中恢复、新建或导入。原有记录与两个词本均保留。",274,194,636,34,14,muted,1);
        btn(L"前往词库管理",508,249,170,[]{viewTrash(false);navigate(5);},true);
    }
    void learning(){
        if(!engine.deck){emptyLibrary();return;}
        auto &s=engine.state;auto &b=engine.regular();
        btn(L"词库管理",701,23,105,[]{navigate(5);});
        btn(L"导入词库",816,23,116,[]{addLibrary(false);},true);
        section(L"练习内容",73);card(106,142);
        text(L"当前词库",274,106,120,47);btn(wide(engine.deck->title),410,113,230,[]{navigate(5);});
        if(s.unlimited)text(L"全部章节  ·  无限练习",682,106,224,47,14,mint,2);
        else dropdown(b.chapter?L"第 "+num(b.chapter)+L" 章":L"全部章节",707,113,204,chooseChapter);
        rule(153);text(L"学习顺序",274,154,136,47);
        text(s.sentenceMode?L"新句与旧句交替，到期优先。":L"每学 5 个新词穿插 1 个旧词，到期优先。",410,154,294,47,13,muted);
        W modes[]={L"智能",L"顺序",L"乱序",L"只复习生词本",L"只复习错题本"};
        dropdown(modes[s.drill?s.drill+2:s.mode],707,160,204,chooseMode);
        rule(200);text(L"练习内容",274,201,136,47);
        text(L"单词与完整句子独立记忆。",410,201,294,47,13,muted);
        dropdown(s.sentenceMode?L"句子模式":L"单词模式",707,207,204,[]{
            int n=choose({L"单词模式",L"句子模式"},int(engine.state.sentenceMode));
            if(n>=0){tick();engine.setSentenceMode(n==1);apply();}
        });
        auto change=[](bool all,bool ex){tick();engine.changeScope(all,ex);apply();};
        section(L"练习方式",257);card(291,184);
        text(L"输错处理",274,291,131,46,15,mint,0,true);
        text(L"重打保留本次出错记录。",410,291,236,46,13,muted);
        dropdown(s.resetOnError?L"输错后整项清空重打":L"退格纠错后继续",656,297,255,[]{
            int n=choose({L"退格纠错后继续",L"输错后整项清空重打"},int(engine.state.resetOnError));
            if(n>=0){engine.setResetOnError(n==1);apply();}
        });
        rule(337);text(L"默写模式",274,337,130,46);text(L"隐藏英文，保留已开启的提示。",410,337,425,46,13,muted);
        toggleSwitch(872,349,prefs.dictation);
        rule(383);text(L"无限练习",274,383,130,46);
        text(L"覆盖整库，不受章节和每日目标限制。",410,383,444,46,13,muted);
        toggleSwitch(872,395,s.unlimited,[change]{auto &s=engine.state;change(!s.unlimited,s.examplesOnly);});
        rule(429);text(s.sentenceMode?L"每日新句目标":L"每日新词目标",274,429,130,46);
        text(s.unlimited?L"关闭无限练习后生效。":L"按本机日期统计，复习不占名额。",410,429,294,46,13,muted);
        stepper(707,435,204,prefs.goal,1,9999,s.sentenceMode?L" 句":L" 词");
        hit(740,435,137,34,[]{
            W v=num(prefs.goal);
            if(!askText(L"每日新词目标",L"输入 1 至 9999 的整数。",v))return;
            if(v.empty()||v.size()>4||v.find_first_not_of(L"0123456789")!=W::npos||stoi(v)<1){
                MessageBoxW(panel,L"请输入范围内的整数。",L"Whisper",MB_ICONWARNING);return;
            }
            prefs.goal=stoi(v);tick();engine.refresh();apply();
        });
        section(L"今日学习",490);
        btn(L"复习计划",822,486,110,[]{navigate(8);});
        card(529,85);auto &t=engine.stats();
        counter(276,539,s.sentenceMode?L"新句 / 目标":L"新词 / 目标",num(t.fresh)+L" / "+num(prefs.goal),true);
        counter(450,539,L"完成 · 含复习",num(t.completed));counter(613,539,L"出错次数",num(t.errors));
        counter(778,539,L"有效练习",num(t.ms/60000)+L" 分钟");
        text(L"复习 "+num(t.reviewed)+L" 次，其中到期无错完成 "+num(t.dueDone)+L" 次",255,617,460,37,13.5,muted);
        btn(L"重置本库进度",794,619,138,[]{
            if(confirm(L"重置本库进度及其词头的共享记忆？其他词库中的同名词也将变为新词。保留词本和日统计。")){
                tick();engine.restart(engine.regular().chapter,engine.state.mode==2,true);apply();
            }
        },false,0xFFB7B5,29);
    }
    void plan(){
        if(!engine.deck){emptyLibrary();return;}
        if(engine.items().empty()){card(112,222);text(L"当前库没有可练习的双语句子",275,146,630,45,19,white,1,true);btn(L"切换单词 / 句子模式",480,245,215,[]{navigate(1);},true);return;}
        auto &s=engine.state;
        time_t ts=time(nullptr);tm next=*localtime(&ts);next.tm_hour=next.tm_min=next.tm_sec=0;next.tm_mday++;next.tm_isdst=-1;
        time_t midnight=mktime(&next);
        int later=0,ready=0,mastered=0;
        for(int i:engine.order){
            auto ptr=engine.lookup(i);if(!ptr||!ptr->times||!engine.eligible(i))continue;
            const auto &m=*ptr;
            if(m.due>0&&m.due<midnight)++later;
            if(m.due>0&&m.due<=ts)++ready;
            if(m.stage==7)++mastered;
        }
        btn(L"提前练习",809,23,123,[]{
            tick();
            if(!engine.requestEarly()){MessageBoxW(panel,L"请先完成当前输入、返回词库，并确保本章已有学过的词。",L"Whisper",MB_OK);return;}
            apply();MessageBoxW(panel,L"已安排练习，按唤出键开始。已到期的词优先。",L"Whisper",MB_OK);
        },true);
        section(L"当前范围   /   "+wide(engine.deck->title),78);
        card(116,94);counter(275,131,L"现在到期",num(ready),true);counter(442,131,L"今日待复习",num(later));
        counter(611,131,L"已掌握",num(mastered));counter(779,131,L"今日新词 · 全部",num(engine.stats().fresh));
        section(s.sentenceMode?L"当前句":L"当前词",232);card(269,136);
        auto &m=engine.memory();
        W stage=!m.times?(s.sentenceMode?L"新句":L"新词"):m.stage==7?L"已掌握":L"第 "+num(m.stage)+L" / 6 阶段";
        text(wide(engine.word().name),275,277,425,45,21,white,0,true);
        text(engine.limit?L"本轮已完成":stage,700,279,210,42,15,mint,2);
        rule(324);
        auto stamp=[](int64_t when)->W{
            if(!when)return L"—";wchar_t buf[48]{};time_t t=when;auto v=localtime(&t);
            if(v)wcsftime(buf,48,L"%Y-%m-%d  %H:%M",v);return buf;
        };
        text(L"最近练习   "+stamp(m.last),275,334,308,27,14,muted);
        text(L"下次到期   "+stamp(m.due),598,334,314,27,14,muted);
        text(L"连续正确 "+num(m.correct)+L" 次      连续输错 "+num(m.failures)+L" 次      累计错误尝试 "+num(m.attempts)+L" 次",275,364,630,30,14);
        section(L"复习间隔",431);
        btn(L"恢复默认",707,430,101,[]{engine.state.minutes=defaultDelays;apply();});
        btn(L"修改间隔",819,430,113,setIntervals);
        card(479,117);
        for(int i=0;i<6;++i){
            float x=272+108*i;
            bool current=m.stage==i+1;
            text(L"阶段 "+num(i+1),x,495,100,32,14,current?mint:muted,1);
            box(x,531,100,42,8,current?mint:white,current?41:17);
            text(timeSpan(s.minutes[i]),x,530,100,42,15,current?mint:white,1);
        }
        text(L"到期且无错完成才进阶，出错回到第一阶段。提前练习不提前进阶。",255,602,676,26,13.5,muted);
        text(L"修改只影响之后安排的间隔。间隔为学习建议，实际记忆效果因人而异。",255,627,676,24,13.5,muted);
    }
    void searchBar(int group,float y){
        btn(findText[group].empty()?group==2?L"查找词库":L"搜索"+sections[6+group]:L"搜索  ·  "+wide(findText[group]),254,y,261,[group]{findItems(group);});
        vector<W> labels=group==2?vector<W>{L"全部词库",L"内置词库",L"我的词库"}:
            vector<W>{L"全部词条",L"手动收录",L"自动收录",L"两本共有",L"已有连续正确"};
        dropdown(labels[filterId[group]],525,y,176,[group,labels]{
            int n=choose(labels,filterId[group]);if(n>=0){filterId[group]=n;listOffset[group]=0;redraw();}
        });
        if(filterId[group]||!findText[group].empty())btn(L"重置",711,y,72,[group]{
            filterId[group]=listOffset[group]=0;findText[group].clear();redraw();
        });
    }
    int paginate(int group,int count,int step){
        int &first=listOffset[group];first=clamp(first,0,max(0,count-1)/step*step);
        text(L"共 "+num(count)+L" 条     "+num(first/step+1)+L" / "+num(max(1,(count+step-1)/step))+L" 页",255,603,300,39,14,muted);
        if(first)btn(L"上一页",743,606,89,[group,step]{listOffset[group]-=step;redraw();});
        if(first+step<count)btn(L"下一页",843,606,89,[group,step]{listOffset[group]+=step;redraw();});
        return first;
    }
#include "catalogpage.inc"
    void notebook(int k){
        auto &s=engine.state;auto &book=s.notes[k];auto &r=s.rules[k];
        if(!book.empty()){
            btn(L"批量导出",570,23,108,[k]{exportNotebook(k);});
            btn(L"复习本册",802,23,130,[k]{chooseNote(k,"",false);},true);
        }
        btn(L"批量导入",688,23,104,[k]{importFile(k);redraw();});
        card(79,102);
        text(L"收录",274,88,56,38,14,muted);
        btn(!r.threshold?L"仅手动":L"连续 "+num(r.threshold)+(k?L" 个词次出错":L" 次独立错误"),328,92,210,[k]{tuneRules(k,false);});
        text(L"移出",578,88,56,38,14,muted);
        btn(!r.remove?L"不自动移出":L"连续正确 "+num(r.remove)+L" 次",632,92,279,[k]{tuneRules(k,true);});
        text((k?L"一个词次只记一次出错。":L"改正后再错或重新拼写才另计。")+W(L"按 ")+nameOf(s.bindings[k?Mistake:Star])+L" 手动收录，手动词至少需两次连续正确才可自动移出。",274,133,639,37,13,muted);
        searchBar(k,198);
        if(!book.empty())btn(L"清空本册",824,198,108,[k]{
            if(confirm(L"确定清空「"+sections[6+k]+L"」的全部词条？另一本和日统计不受影响。")){engine.clearBook(k);apply();}
        },false,0xFFB7B5);
        vector<string> indices;
        for(auto &[key,c]:book){
            int f=filterId[k];
            if((f==1&&!c.manual)||(f==2&&c.manual)||(f==3&&!s.notes[1-k].count(key))||(f==4&&!c.correct))continue;
            if(!findText[k].empty()&&folded(key+" "+c.word.meaning+" "+c.source).find(findText[k])==string::npos)continue;
            indices.push_back(key);
        }
        card(250,340);int first=paginate(k,indices.size(),5);
        if(indices.empty()){
            text(book.empty()?L"还没有收录单词":L"没有匹配的词条",265,355,655,48,18,white,1,true);
            text(book.empty()?L"在练习浮窗按 "+nameOf(s.bindings[k?Mistake:Star])+L" 收录当前词，或从文件批量导入。":L"请调整搜索或筛选条件。",265,403,655,40,14,muted,1);
        }
        for(int j=first;j<min(first+5,int(indices.size()));++j){
            string key=indices[j];auto &c=book.at(key);float y=250+68*(j-first);
            if(j!=first)rule(y);
            text(wide(c.word.name),274,y+5,165,30,16,white,0,true);
            text(wide(c.word.pos+" "+c.word.meaning),443,y+5,211,30,14,muted);
            if(s.notes[1-k].count(key))text(k?L"也在生词本":L"也在错题本",658,y+5,92,30,13,mint,2);
            text(W(c.manual?L"手动  ·  ":L"自动  ·  ")+wide(c.source),274,y+34,224,25,13,muted);
            text(L"错 "+num(c.errors)+L" 次    无错 "+num(c.passes)+L" 次    连对 "+num(c.correct)+L" 次",507,y+34,244,25,13,muted,2);
            hit(272,y+3,480,59,[k,key]{
                const auto &c=engine.state.notes[k].at(key);
                auto v=prefs;v.showDef=v.showIPA=v.showPos=true;
                W info=wide(c.word.name)+L"\n"+wide(hint(c.word,v));
                if(!c.word.phrase.empty())info+=L"\n"+wide(c.word.phrase);
                if(!c.word.example.empty())info+=L"\n"+wide(c.word.example);
                info+=L"\n\n来源    "+wide(c.source)+L"\n错误尝试 "+num(c.errors)+L" 次    无错完成 "+num(c.passes)+L" 次    连续正确 "+num(c.correct)+L" 次";
                MessageBoxW(panel,info.c_str(),sections[6+k].c_str(),MB_OK);
            });
            btn(L"复习",767,y+17,68,[k,key]{chooseNote(k,key,true);},false,mint);
            btn(L"移出",845,y+17,66,[k,key]{
                if(confirm(L"从「"+sections[6+k]+L"」移出 "+wide(key)+L"？")){engine.removeCard(k,key);apply();}
            });
        }
    }
    void shortcuts(){
        btn(L"恢复默认",814,23,118,[]{stopCapture();commitKeys(defaults);});
        section(L"全局快捷键",75);card(110,69);
        row(114,actionName(0),L"仅此项注册为 Windows 全局热键。");
        btn(L"手动选择",580,127,104,[]{
            stopCapture();
            int n=choose({L"Ctrl + Alt",L"Ctrl + Shift",L"Ctrl + Alt + Shift",L"Alt + Shift"},-1);
            if(n<0)return;
            int mod[]={3,6,7,5};vector<W> labels;vector<int> values;
            for(int k=32;k<=122;k++)if(safeBinding(Activate,chord(mod[n],k))){labels.push_back(keyLabel(0,k));values.push_back(k);}
            int j=choose(labels,-1);if(j>=0){recording=0;capture(chord(mod[n],values[j]));}
        });
        section(L"仅在练习窗口获得焦点时",201);card(239,357);
        auto &keys=engine.state.bindings;
        for(int i=0;i<CommandCount;i++){
            float y=i?239+(i-1)*51:118;
            if(i){if(i>1)rule(y);text(actionName(i),274,y,320,51,15);}
            btn(recording==i?L"请按键 · 再点取消":nameOf(keys[i]),695,y+9,216,[i]{startCapture(i);},recording==i);
        }
        text(!bindingError.empty()?bindingError:!globalId?L"全局组合被占用，请更换。":
          L"点击右侧按键后直接录入。支持 F1–F11 和组合键，校验通过后立即生效。",254,603,678,42,14,(!bindingError.empty()||!globalId)?0xFFB7B5:muted);
    }
