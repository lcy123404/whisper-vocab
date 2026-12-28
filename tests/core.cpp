#include "../src/flow.hpp"
#include "../src/catalog.hpp"
#include "../src/demo.hpp"
#include <cassert>
#include <chrono>
#include <fstream>
#include <iostream>
using namespace whisper;
string file(string name){
    ifstream f(name,ios::binary);assert(f);return string(istreambuf_iterator<char>(f),{});
}
string date1="2026-12-24";
Deck d{"fixture","测试词库",{
    {"maintain","meɪnˈteɪn","meɪnˈteɪn","v.","维护","maintain equipment｜维护设备","We maintain the pumps.｜我们维护水泵。"},
    {"plan","","","v.","计划","","Let's plan the trip.｜我们来计划这次旅行。"},
    {"water","","","n.","水","","We need more water.｜我们还需要些水。"},
    {"pay","","","v.","付款","","Can I pay by card?｜我能刷卡吗？"},
    {"safe"},{"check"},{"sample"},{"supplier"},{"drawing"},{"assembly"},{"part"},{"dimension"},{"design"},{"verify"},{"measure"},{"inspect"},{"update"},{"material"},{"factory"},{"schedule"},
    {"revise"},{"report"},{"model"},{"file"},{"engineer"},{"team"},{"review"},{"tool"},{"test"},{"require"},{"produce"},{"prepare"},{"finish"},{"start"},{"change"},{"compare"},{"confirm"},{"deliver"},{"improve"},{"create"},{"select"}
}};
Deck other{"fixture-other","其他测试",{{"verbatim"},{"alias"},{"quadratic"},{"confirm"}}};
Engine fresh(const Deck &deck=d){
    Engine e;e.clockAt(1000000,date1);e.select(deck);return e;
}
uint64_t ms=50;
bool key(Engine &e,char c,bool rep=false){return e.input(c,ms+=100,e.day,rep);}
void finish(Engine &e){
    string w=e.word().name;
    bool last=false;
    for(size_t n=e.p().typed.size();n<w.size();++n)last=key(e,w[n]);
    assert(last);
}
void restore(Engine &e){
    auto bytes=J(e.state).dump();auto d=e.deck;
    Engine copy;copy.clockAt(e.now,e.day);
    copy.state=J::parse(bytes).get<State>();copy.state.validate(false);
    copy.select(*d,true);e=move(copy);
}
void formats(){
    auto p=parseInput("\xef\xbb\xbfword,meaning,pos,ukphone,usphone,phrase,example\r\ncat,\"猫,\"\"家猫\"\"\n动物\",n.,/kat/,,,\r\nCAT,重复\n\n@,坏\nboy,男孩\nbad,\"未闭合", ".csv");
    assert(p.total==6&&p.words.size()==2&&p.duplicate==1&&p.invalid==2&&p.blank==1);
    assert(p.noIPA==1&&p.noMeaning==0&&p.noPos==1&&p.words[0].meaning=="猫,\"家猫\" 动物");
    auto raw=writeCSV(p.words);assert(raw.rfind("\xef\xbb\xbf",0)==0);
    auto restore=parseInput(raw,".csv");assert(J(restore.words)==J(p.words));
    assert(J(parseInput(writeJSON(p.words),".json").words)==J(p.words));
    assert(parseInput(raw,".csv",{"boy"}).duplicate==1);
    auto t=parseInput("#separator:tab\n#html:false\napple\t苹果\ttag\napple\t果子\n",".txt");
    assert(t.words.size()==1&&t.words[0].meaning=="苹果"&&t.duplicate==1);
    assert(parseInput("apple\nbook\n", ".txt").noMeaning==2);
    t=parseInput("Back\tFront\tpos\n水\twater\tn.\n",".tsv");assert(t.words[0].name=="water"&&t.words[0].pos=="n.");
    t=parseInput(R"([null, {"name":"A","trans":["n. 字母"]},{"name":"B","usphone":"bi"}])",".json");
    assert(t.invalid==1&&t.noMeaning==1&&t.noIPA==1&&t.words[0].pos=="n.");
    assert(parseInput("[null]",".json").invalid==1);
    for(string v:{"[", "{}", "[]"}){
        bool failed=false;try{parseInput(v,".json");}catch(...){failed=true;}assert(failed);
    }
    assert(parseInput("word,meaning\n\"dog\",bad\"q\n",".csv").invalid==1);
    auto sample=parseInput(file("examples/sample.csv"),".csv");assert(sample.words.size()==2);assert(parseInput(writeJSON(sample.words),".json").words.size()==2);
    cout<<"PASS quoted CSV/BOM/TXT/TSV/Anki/Qwerty/invalid rows/templates\n";
}
void combos(){
    auto e=fresh();
    for(int i=0;i<3;++i)finish(e);
    assert(e.state.streak==3);auto prev=e.state.days[date1].completed;
    e.pause();restore(e);assert(e.state.streak==3&&e.word().name=="pay");
    assert(e.addCard(0,true));assert(e.consumeBooks()==1);
    assert(!e.addCard(0,true));assert(!e.consumeBooks());assert(e.state.streak==3);
    key(e,'p');key(e,'x',true);assert(e.state.streak==3);
    key(e,'x');assert(e.state.streak==0&&e.consumeBooks()==2);
    e.pause();restore(e);
    assert(e.p().missed&&e.state.days[date1].completed==prev);
    key(e,'\b');finish(e);assert(e.state.streak==0);finish(e);assert(e.state.streak==1);
    e.state.showStreak=false;e.select(other);e.select(d);restore(e);
    assert(!e.state.showStreak&&e.state.streak==1);
    e.skip();assert(!e.state.streak);finish(e);assert(e.state.streak==1);
    key(e,'x');e.retry();finish(e);assert(!e.state.streak);
    e=fresh();e.state.rules[0].threshold=1;key(e,'x');assert(e.consumeBooks()==3);
    e.retry();key(e,'x');assert(!e.consumeBooks());
    BookNotice toast;
    toast.offer(2,100);assert(toast.until==1250);
    for(int t=110;t<1250;t+=10)toast.offer(e.consumeBooks(),t);
    assert(!toast.expire(1249)&&toast.expire(1250)&&!toast.mask);
    toast.offer(1,2000);toast.offer(2,2100);assert(toast.mask==3);
    toast.offer(1,2700);assert(toast.mask==1&&toast.expire(3850));
    cout<<"PASS 3 -> 0 -> correction 0 -> 1, pause/restart, skip, repeat, dedup and fixed notice lifetime\n";
}
void library14(){
    auto v=parseNewWords("maintain | 维持\r\nmaintain|重复\nbook\t书\nword");
    assert(v.words.size()==3&&v.words[0].meaning=="维持"&&v.duplicate==1);
    Deck custom{"user2","test",v.words};custom.imported=true;
    Deck big{"main","general",{{"maintain","","","v.","维修"}}}; for(int i=1;i<12000;++i)big.words.push_back(Word{"test"+to_string(i)});
    Browser browser;
    auto e=fresh(custom);key(e,'m');e.addCard(0,true);e.addCard(1,true);
    string before=J(e.state).dump();
    browser.search(0,big,"");assert(browser.pages()==1500&&browser.matches.size()==12000);
    int scanned=0;
    for(int page=1;page<=browser.pages();page++){
        browser.go(page);
        for(int j=browser.first;j<min(int(browser.matches.size()),browser.first+8);++j)assert(browser.matches[j]==scanned++);
    }
    assert(scanned==12000);browser.go(-1);assert(browser.page()==1);
    browser.search(0,big,"MAINtain");assert(!browser.matches.empty());
    browser.search(0,big,"维修");assert(any_of(browser.matches.begin(),browser.matches.end(),[&](int i){return big.words[i].name=="maintain";}));
    browser.search(0,big,"^^^");assert(browser.matches.empty()&&browser.pages()==1);
    browser.search(1,custom,"维持");assert(browser.matches==vector<int>{0});
    browser.close();assert(J(e.state).dump()==before);
    vector<Deck*> list{&d,&other,&custom};
    auto use=[](Deck &d){return !d.words.empty();};
    e.state.deleted.insert("user2");ensureActive(e,list,use);
    assert(e.deck==&d&&e.state.books.at("user2").typed=="m");
    key(e,'m');e.state.deleted.insert(d.id);ensureActive(e,list,use);
    assert(e.deck==&other);e.state.deleted.insert(other.id);ensureActive(e,list,use);
    assert(!e.available()&&e.cfg().deck.empty()&&!key(e,'a'));
    e.state=J::parse(J(e.state).dump()).get<State>();e.state.validate(false);
    ensureActive(e,list,use);e.refresh();assert(e.limit&&!e.available()&&!e.requestEarly());
    e.startBook(0,"maintain",true);assert(e.available());finish(e);assert(!e.available());
    e.state.deleted.erase("user2");ensureActive(e,list,use);
    assert(e.deck==&custom&&e.p().typed=="m");
    e.state.deleted.erase(d.id);e.select(d);assert(e.p().typed=="m");
    assert(e.state.notes[0].size()==1&&e.state.notes[1].size()==1);
    cout<<"PASS full 1500 pages, bilingual search, preview purity, fallback/empty/recovery and standalone notes\n";
}
void mistakes14(){
    auto e=fresh();
    key(e,'m');key(e,'q');key(e,'q',true);key(e,'x');
    assert(e.memory().attempts==1&&e.p().typed=="mqx"&&e.state.notes[1].size()==1);
    e.setResetOnError(true);assert(e.p().typed.empty()&&e.p().missed);
    for(int n=2;n<=5;++n){
        key(e,'m');key(e,'a');key(e,'x');key(e,'x',true);
        e.pause();e.refresh();restore(e);
        assert(e.state.resetOnError&&e.memory().attempts==n&&e.p().typed.empty());
        assert(e.state.notes[0].size()==(n==5?1:0));
        assert(e.state.notes[1].size()==1&&e.memory().badTurns==1&&e.state.days[date1].errors==1);
    }
    assert(e.consumeBooks()==0);finish(e);
    assert(!e.state.streak&&!e.state.shared["maintain"].failures&&e.word().name=="plan");
    e.setResetOnError(false);key(e,'x');assert(e.p().typed=="x");
    key(e,'\b');finish(e);assert(e.state.streak==0);finish(e);assert(e.state.streak==1);
    e=fresh();e.setResetOnError(true);e.state.rules[0]={3,2};e.state.rules[1]={2,0};
    key(e,'x');key(e,'x');assert(e.state.notes[0].empty());e.select(other);
    key(e,'x');e.select(d);assert(e.memory().failures==2);key(e,'x');
    assert(e.state.notes[0].size()==1&&e.state.notes[1].empty());finish(e);
    e.startBook(0,"maintain",true);finish(e);assert(e.state.notes[0].size()==1);
    e.startBook(0,"maintain",true);key(e,'x');finish(e);
    assert(e.state.notes[0].count("maintain")==1);
    e.startBook(0,"maintain",true);finish(e);e.startBook(0,"maintain",true);finish(e);
    assert(e.state.notes[0].empty());
    e=fresh();e.state.rules[0]={0,1};e.state.rules[1].threshold=0;
    assert(e.addCard(0,true));finish(e);assert(e.state.notes[0].count("maintain"));
    key(e,'x');assert(e.state.notes[1].empty());
    cout<<"PASS two correction policies, switch, auto-repeat, 5 / 3 thresholds, pause/restart, two books and removal\n";
}
void schedule14(){
    auto e=fresh();e.cfg().goal=2;finish(e);finish(e);assert(e.limit);
    e.clockAt(e.now+1,"2026-12-25");e.refresh();assert(!e.limit&&e.word().name=="water");
    e.restart(2,false,false);assert(e.order.size()==20&&e.p().current==20);
    e.changeScope(true,false);assert(e.order.size()==d.words.size());
    e=fresh();e.changeScope(true,false);
    for(int i=0;i<5;++i){assert(!e.isReview());finish(e);}
    assert(e.isReview()&&e.p().early&&e.state.freshRun==5);
    auto name=e.word().name;auto due=e.memory().due;
    key(e,name[0]);e.pause();restore(e);assert(e.word().name==name&&e.p().typed.size()==1);
    e.clockAt(due+1,date1);finish(e);
    assert(e.state.shared[name].stage==1&&e.state.shared[name].due==due&&!e.state.days[date1].dueDone);
    for(int i=0;i<5;++i){assert(!e.isReview());finish(e);}
    assert(e.isReview()&&!e.p().early);string dueKey=folded(e.word().name);finish(e);
    assert(e.state.shared[dueKey].stage==2&&e.state.days[date1].dueDone==1);
    assert(e.state.days[date1].fresh==10&&e.state.days[date1].completed==12);
    assert(e.requestEarly());e.setResetOnError(true);key(e,'#');key(e,'x');key(e,'q');
    assert(e.p().missed&&e.memory().stage==1);finish(e);assert(e.state.days[date1].dueDone==1);
    e=fresh();key(e,'m');key(e,'a');e.select(other);key(e,other.words[0].name[0]);e.select(d);
    assert(e.p().typed=="ma");restore(e);assert(e.p().typed=="ma");finish(e);
    Deck custom{"local","custom",{{"MAINTAIN"},{"newword"}}};
    e.select(custom);assert(e.word().name=="newword");finish(e);assert(e.limit);
    assert(e.requestEarly()&&e.p().early);finish(e);
    assert(e.state.shared.size()==2&&e.state.days[date1].fresh==2);
    e.select(d);assert(e.word().name=="plan");
    e=fresh();e.cfg().goal=1;finish(e);assert(e.limit);
    e.clockAt(1000299,date1);e.refresh();assert(e.limit);
    e.clockAt(1000300,date1);e.refresh();assert(!e.limit&&e.isReview());finish(e);
    assert(e.state.days[date1].dueDone==1);restore(e);assert(e.limit);
    e.clockAt(999999,date1);e.refresh();assert(e.limit);
    Deck tiny{"tiny","t",{{"a"},{"b"},{"c"}}};
    e=fresh(tiny);e.changeScope(true,false);
    for(int i=0;i<10;i++){e.clockAt(e.now+1,date1);finish(e);assert(!e.limit);}
    assert(e.state.days[date1].fresh==3&&e.state.days[date1].reviewed==7);
    tiny.words[1].example="B word｜中";e=fresh(tiny);e.changeScope(false,true);
    assert(e.word().name=="b");finish(e);assert(e.limit);e.changeScope(false,false);assert(!e.limit);
    e=fresh(tiny);key(e,'x');e.changeScope(false,true);restore(e);
    assert(e.p().missed&&e.p().typed=="x"&&e.word().name=="a");e.retry();finish(e);
    assert(e.word().name=="b");
    e=fresh();e.cfg().dictation=true;
    assert(contextLine(e.word(),e.cfg())=="维护设备");
    cout<<"PASS 5+1 interleave, due vs early, limits, whole deck, dates, shared keys, example filter, per-deck resume\n";
}
void settings14(){
    auto fixture=J(State{}); fixture["bindings"][Star]=120;fixture.erase("unlimited");
    for(int v:{11,12,13}){
        fixture["schema"]=v;fixture["streak"]=34;fixture["infinite"]=true;
        auto s=preferencesOnly(fixture);
        assert(s.schema==15&&s.prefs.deck=="demo"&&s.books.empty()&&s.shared.empty()&&s.days.empty()&&s.streak==0);
        assert(s.notes[0].empty()&&s.notes[1].empty()&&s.bindings[Star]==120&&s.unlimited);
    }
    auto e=fresh();auto &c=e.cfg();
    for(int i=0;i<ZoneCount;i++)c.styles[i]={maxSize(i),i+2,i+1,0x31abcdU+unsigned(i)};
    c.bad=0x88DDCC;c.good=0xabcdef;e.state.examplesOnly=true;
    auto bytes=J(e.state).dump();restore(e);assert(bytes==J(e.state).dump());
    for(auto &t:c.styles)t={300,100,-2,0xff123456};
    c.validate();
    for(int i=0;i<ZoneCount;i++){
        auto t=c.styles[i];assert(t.size==maxSize(i)&&t.tracking==20&&t.gap==0&&t.ink==0x123456);
    }
    uint32_t v=0;assert(parseHex("#9df9B9",v)&&v==0x9df9b9);
    for(auto s:{"#abc","abc123","#xyz123","#0000001","1234567"})assert(!parseHex(s,v)&&v==0x9df9b9);
    assert(validKeys(defaults));auto keys=defaults;keys[Star]=keys[Pause];assert(!validKeys(keys));
    for(int i=0;i<CommandCount;i++){auto keys=defaults;keys[i]=chord(3,'A'+i);assert(validKeys(keys));}
    assert(!safeBinding(Star,'A')&&!safeBinding(Activate,27));
    assert(validIntervals(defaultDelays)&&!validIntervals({10,2,3,4,5,6}));
    cout<<"PASS isolated public profile preferences, validated hotkeys, RGB, 6-zone bounds and persistence\n";
}
void layout14(){
    for(int n:{1,96,1500})for(float limit:{230.f,380.f,750.f})for(float tracking:{0.f,4.f,20.f}){
        Run r{{},L"",0,80,48,tracking,MainText};
        for(int i=0;i<n;i++)r.append({i%7?L"宽":L" ",i%7?48.f:10.f,i});
        auto parts=wrap(r,limit);int count=0;vector<Line> body;
        for(auto &part:parts){
            assert(part.width<=limit);
            for(auto &c:part.glyphs)assert(c.index==count++);
            Line line;line.add(part,0,8);body.push_back(line);
        }
        assert(count==n);
        int next=0;
        for(size_t page=0;next<n;page++){
            Layout l;auto copy=body;l.details(copy,280,page);assert(l.width<=limit&&l.height<=280);
            for(auto &line:l.lines)for(auto &piece:line.pieces)for(auto &cell:piece.run.glyphs)assert(cell.index==next++);
        }
        assert(next==n);
    }
    cout<<"PASS variable width, tracking, 96 letters, long auxiliary text through every page\n";
}
void demo15(){
    auto demo=demoDeck();assert(demo.words.size()==6);
    Engine e;e.clockAt(1000000,date1);e.select(demo);
    assert(e.word().name=="lantern");
    e.setSentenceMode(true);assert(e.items().size()==6&&e.word().sentence);
    finish(e);
    auto sample=parseInput(file("examples/sample.csv"),".csv");
    Deck imported{"user_test","sample",sample.words};e.select(imported);assert(e.items().size()==2);
    e.setSentenceMode(false);assert(e.word().name=="cloud");
    cout<<"PASS six original demo words and sentences, CSV import in both modes\n";
}
void sentences15(){
    Deck bank{"sentence-test","Sentence test",{
        {"verify","verɪfaɪ","verɪfaɪ","v.","核实；验证","","Please verify the dimensions.｜请核实尺寸。"},
        {"review","","","v.","复核","","We review the drawings.｜我们复核图纸。"},
        {"dimensions","","","n.","尺寸","","Please verify the dimensions.｜请核实尺寸。"},
        {"skip"}
    }};
    auto e=fresh(bank);key(e,'v');auto wordTyped=e.p().typed;
    e.setSentenceMode(true);assert(e.items().size()==3&&e.word().sentence&&e.word().name=="Please verify the dimensions.");
    assert(e.word().targetWord=="verify"&&e.word().targetMeaning=="核实；验证"&&e.word().meaning=="请核实尺寸。");
    assert(e.state.books.size()==2&&e.p().typed.empty());
    key(e,'P');key(e,'l');key(e,'x');assert(e.p().missed&&e.state.notes[1].size()==1);
    key(e,'\b');assert(e.p().typed=="Pl");
    e.setSentenceMode(false);assert(e.p().typed==wordTyped&&e.word().name=="verify");finish(e);
    assert(e.state.shared["verify"].times==1&&!e.state.shared["sentence:verify|please verify the dimensions."].times);
    e.setSentenceMode(true);assert(e.p().typed=="Pl");restore(e);assert(e.word().targetWord=="verify"&&e.p().typed=="Pl");
    assert(e.addCard(0,true));finish(e);
    assert(e.state.shared["sentence:verify|please verify the dimensions."].times==1&&e.state.days[date1+":sentences"].completed==1&&e.state.days[date1].completed==1);
    assert(e.word().name=="We review the drawings.");
    e.setResetOnError(true);key(e,'q');assert(e.p().typed.empty());finish(e);assert(e.word().targetWord=="dimensions");finish(e);assert(e.limit);
    e.setSentenceMode(false);assert(e.word().name=="review"&&!e.limit);
    e.setSentenceMode(true);e.changeScope(true,false);assert(!e.limit);finish(e);assert(!e.limit);
    auto note=e.state.notes[0].begin()->second.word;
    auto parsed=parseInput(writeJSON({note}),".json");assert(parsed.words.size()==1&&parsed.words[0].sentence&&parsed.words[0].targetWord=="verify");
    Deck empty{"empty","no examples",{{"one"}}};e.select(empty);assert(e.limit&&!e.available());e.setSentenceMode(false);assert(e.available());
    cout<<"PASS sentence follow-along / punctuation / backspace / reset / mode switch / separate memory / persistence / notebook JSON / empty sentence bank\n";
}
int main(){cout.setf(ios::unitbuf);formats();demo15();library14();combos();mistakes14();schedule14();settings14();layout14();sentences15();}
