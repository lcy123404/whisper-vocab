#pragma once
#include <algorithm>
#include <cstdint>
#include <numeric>
#include <random>
#include <map>
#include <set>
#include <array>
#include <ctime>
#include <string>
#include <vector>
#include <stdexcept>
#include <nlohmann/json.hpp>
namespace whisper {
using namespace std;
using J=nlohmann::json;
constexpr int chapterSize=20;
struct Word {
    string name,uk,us,pos,meaning,phrase,example;
    bool sentence=false;
    string targetWord,targetMeaning;
    string phone(bool british)const {
        auto &p=british?uk:us;
        return p.empty()?(british?us:uk):p;
    }
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(Word,name,uk,us,pos,meaning,phrase,example,sentence,targetWord,targetMeaning)
struct Deck {
    string id,title;
    vector<Word> words;
    int rejected=0;
    int total=0;bool imported=false;string path;bool broken=false;
};
inline char lower(char c){return c>='A'&&c<='Z'?c+32:c;}
inline bool validChar(char c){
    return (lower(c)>='a'&&lower(c)<='z')||(c>='0'&&c<='9')||c==' '||c=='-'||c=='\''||c=='.';
}
inline bool sentenceChar(char c){return c>=32&&c<=126;}
inline string clean(string v){
    for(char &c:v) if((unsigned char)c<32)c=' ';
    size_t a=v.find_first_not_of(' ');
    return a==string::npos?"":v.substr(a,v.find_last_not_of(' ')-a+1);
}
inline string field(const J &o,const char *key){
    auto i=o.find(key);
    if(i==o.end()||i->is_null())return "";
    if(!i->is_string()||i->get_ref<const string&>().size()>3000)throw invalid_argument("field");
    return clean(i->get<string>());
}
inline string context(const J&o,const char *key){
    if(o.contains(key)&&o.at(key).is_object()){
        auto en=field(o.at(key),"en"),zh=field(o.at(key),"zh");
        return en.empty()||zh.empty()?"":en+"｜"+zh;
    }
    return field(o,key);
}
inline string phone(string value){
    if(value.size()>=2&&((value.front()=='/'&&value.back()=='/')||(value.front()=='['&&value.back()==']')))
        value=clean(value.substr(1,value.size()-2));
    return value.size()>256?"":value;
}
inline Deck readDeck(const string&raw,string id,string title,bool preview=false) {
    if(raw.size()>32*1024*1024)throw invalid_argument("size");
    J root=J::parse(raw,[](int depth,J::parse_event_t,J&){
        if(depth>20)throw invalid_argument("nesting");return true;
    });
    const auto &items=root.is_object()?root.at("words"):root;
    if(!items.is_array()||items.empty()||items.size()>60000)throw invalid_argument("array");
    Deck deck{move(id),move(title),{},0};
    for(auto &row:items) {
        try{
            Word w;
            w.name=field(row,"name");
            w.sentence=row.value("sentence",false);
            w.targetWord=field(row,"targetWord");w.targetMeaning=field(row,"targetMeaning");
            if(w.name.empty()||w.name.size()>(w.sentence?180:96)||!all_of(w.name.begin(),w.name.end(),w.sentence?sentenceChar:validChar)||
                none_of(w.name.begin(),w.name.end(),[](char c){return lower(c)>='a'&&lower(c)<='z';}))
                throw invalid_argument("name");
            w.uk=phone(field(row,"ukphone")); w.us=phone(field(row,"usphone"));
            w.pos=field(row,"pos"); w.meaning=field(row,"meaning");
            if(w.meaning.empty()&&row.contains("trans")){
                if(row["trans"].is_array()){
                    for(auto &v:row["trans"]){
                        if(!v.is_string())throw invalid_argument("trans");
                        string item=clean(v.get<string>());
                        if(!item.empty()){w.meaning=item;break;}
                    }
                }else w.meaning=field(row,"trans");
            }
            if(w.meaning.size()>4096||w.pos.size()>40)throw invalid_argument("definition");
            // Only split explicit dictionary labels. No guessing based on spelling.
            for(string tag:{"n.","v.","vi.","vt.","adj.","adv.","prep.","conj.","pron.","num.","int.","aux.","art.","phr.","a.","ad."}){
                if(w.meaning.rfind(tag,0)==0&&(w.pos.empty()||w.pos==tag)) {
                    w.pos=tag; w.meaning=clean(w.meaning.substr(tag.size()));break;
                }
            }
            w.phrase=context(row,"phrase");w.example=context(row,"example");
            deck.words.push_back(move(w));
        }catch(const exception&){deck.rejected++;}
    }
    if(!preview&&deck.words.empty())throw invalid_argument("empty");
    return deck;
}
enum Zone {MainText,SoundText,Definition,Context,Notice,Streak,ZoneCount};
struct TextStyle{
    int size=16,tracking=0,gap=2;
    uint32_t ink=0xEBF4FF;
    NLOHMANN_DEFINE_TYPE_INTRUSIVE_WITH_DEFAULT(TextStyle,size,tracking,gap,ink)
};
inline int minSize(int z){return z==MainText?20:10;}
inline int maxSize(int z){return z==MainText?96:z>=Notice?32:48;}
inline bool parseHex(const string&s,uint32_t &value){
    if(s.size()!=7||s[0]!='#')return false;
    uint32_t out=0;
    for(size_t i=1;i<7;i++){
        char c=lower(s[i]);
        if(c>='0'&&c<='9')out=out*16+c-'0';
        else if(c>='a'&&c<='f')out=out*16+c-'a'+10;
        else return false;
    }
    value=out;return true;
}
struct Preferences{
    string deck="demo",font="Segoe UI",monitor;
    int size=48,opacity=95,mode=1,goal=30,volume=65;
    uint32_t good=0x9DF9B9,normal=0xFFFFFF,bad=0xFF777F,sub=0xEBF4FF;
    bool showIPA=true,showPos=true,showDef=true,dictation=false,review=true;
    bool top=true,drag=true,mute=true,autoSpeak=false,british=true;
    double x=.5,y=.82;
    array<TextStyle,ZoneCount> styles{{
        {48,4,2,0xFFFFFF},{19,0,1,0xEBF4FF},{19,0,1,0xEBF4FF},
        {17,0,2,0xEBF4FF},{13,0,2,0xEBF4FF},{13,0,2,0x9DF9B9}
    }};
    int modifiers=3,key=32,speakKey=0x71;
    NLOHMANN_DEFINE_TYPE_INTRUSIVE_WITH_DEFAULT(Preferences,deck,font,monitor,size,opacity,mode,goal,volume,good,normal,bad,sub,showIPA,showPos,showDef,dictation,review,top,drag,mute,autoSpeak,british,x,y,modifiers,key,speakKey,styles)
    void validate(){
        for(int z=0;z<ZoneCount;++z){
            auto &t=styles[z];t.size=clamp(t.size,minSize(z),maxSize(z));
            t.tracking=clamp(t.tracking,0,20);t.gap=clamp(t.gap,0,40);t.ink&=0xffffff;
        }
        size=clamp(size,20,76);opacity=clamp(opacity,25,100); mode=clamp(mode,0,2);
        volume=clamp(volume,1,100); goal=clamp(goal,1,9999);
        x=clamp(x,0.,1.);y=clamp(y,0.,1.);
        if(font.size()>150||font.empty())font="Segoe UI";
        bool bindable=(key>=48&&key<=57)||(key>=65&&key<=90)||(key>=112&&key<=122)||key==32;
        if(modifiers<1||modifiers>7||!(modifiers&3)||!bindable){key=32;modifiers=3;}
        speakKey=clamp(speakKey,112,122);
    }
};
struct Stats {
    int completed=0,errors=0,reviewed=0,fresh=0,dueDone=0;
    uint64_t ms=0;
    NLOHMANN_DEFINE_TYPE_INTRUSIVE_WITH_DEFAULT(Stats,completed,errors,reviewed,ms,fresh,dueDone)
};
struct Progress {
    int chapter=0,cursor=0,current=-1,round=0;  // chapter=0 covers the whole deck
    bool shuffle=false,missed=false,revisiting=false,due=false;
    string typed,noteKey;bool pinned=false,early=false;
    vector<int> wrong;
    NLOHMANN_DEFINE_TYPE_INTRUSIVE_WITH_DEFAULT(Progress,chapter,cursor,current,round,shuffle,missed,revisiting,due,typed,wrong,noteKey,pinned,early)
};
inline bool hit(const Word&w,size_t i,char c){return i<w.name.size()&&lower(w.name[i])==lower(c);}
inline bool perfect(const Word&w,const string&t){
    if(t.size()!=w.name.size())return false;
    for(size_t i=0;i<t.size();i++)if(!hit(w,i,t[i]))return false;
    return true;
}
inline string hint(const Word&w,const Preferences&c){
    string s;
    auto add=[&](const string&v){if(!v.empty()){if(!s.empty())s+="   ";s+=v;}};
    if(c.showIPA){string p=w.phone(c.british);if(!p.empty())add("/"+p+"/");}
    if(c.showPos)add(w.pos);
    if(c.showDef)add(w.meaning);
    return s;
}
inline string contextLine(const Word&w,const Preferences&c){
    if(w.sentence)return "";
    string s=c.mode==1?(w.phrase.empty()?w.example:w.phrase):c.mode==2?w.example:"";
    // In dictation, keep only the translated half to avoid leaking inflected answers.
    if(c.dictation){
        auto sep=s.find("｜");
        return sep==string::npos?"":s.substr(sep+string("｜").size());
    }
    return s;
}

inline string folded(string s){transform(s.begin(),s.end(),s.begin(),lower);return clean(s);}
struct Rule{
    int threshold=5,remove=0; // zero means manual only / never remove
    NLOHMANN_DEFINE_TYPE_INTRUSIVE_WITH_DEFAULT(Rule,threshold,remove)
};
struct Memory{
    int stage=0,correct=0,failures=0,attempts=0,badTurns=0,times=0;
    int64_t last=0,due=0;
    NLOHMANN_DEFINE_TYPE_INTRUSIVE_WITH_DEFAULT(Memory,stage,correct,failures,attempts,badTurns,times,last,due)
};
struct Card{
    Word word;
    string source,origin;
    int index=-1,correct=0,errors=0,passes=0;
    bool manual=false;
    int64_t added=0;
    NLOHMANN_DEFINE_TYPE_INTRUSIVE_WITH_DEFAULT(Card,word,source,origin,index,correct,errors,passes,manual,added)
};
// Portable encoding: modifier mask in the high byte, virtual key in the low byte.
constexpr int chord(int mods,int key){return mods*256+key;}
enum Command{Activate,Pause,Speak,Star,Mistake,Skip,Retry,Undo,CommandCount};
using Keys=array<int,CommandCount>;
constexpr Keys defaults={chord(3,32),27,113,114,115,116,117,8};
inline bool safeBinding(int i,int code){
    if(code<1||code>=2048)return false;
    int m=code>>8,k=code&255;
    bool fn=k>=112&&k<=122;
    if(i==Activate&&(!(m&3)||(!fn&&(m==1||m==2))))return false;
    if(k==32&&(m==5||m==6))return false;
    if((m&1)&&(k==115||k==27||k==32&&m==1))return false;
    if(k==27)return i!=Activate&&m==0;
    if(k==8)return i!=Activate&&!(m&1);
    if(fn)return true;
    bool text=k==32||(k>=48&&k<=57)||(k>=65&&k<=90);
    return text&&((m&3)!=0)&&!(m==2&&k==32);
}
inline bool validKeys(const Keys&keys){
    set<int> taken;
    for(int i=0;i<CommandCount;i++)if(!safeBinding(i,keys[i])||!taken.insert(keys[i]).second)return false;
    return true;
}
using Intervals=array<int,6>;
constexpr Intervals defaultDelays{5,1440,2880,5760,10080,21600};
inline bool validIntervals(const Intervals &d){
    for(int i=0;i<6;i++)if(d[i]<1||d[i]>525600||(i&&d[i]<=d[i-1]))return false;
    return true;
}
struct State {
    Preferences prefs;
    map<string,Progress> books;
    map<string,Stats> days;
    int schema=15,mode=0,drill=0,streak=0;
    bool showStreak=true,resetOnError=false,unlimited=false,examplesOnly=false,sentenceMode=false;
    int freshRun=0;
    array<int,2> modeStreak{0,0},modeFreshRun{0,0};
    map<string,int> counts;
    bool single=false;
    Keys bindings=defaults;
    Intervals minutes=defaultDelays;
    array<Rule,2> rules{Rule{5,0},Rule{1,3}};
    array<map<string,Card>,2> notes;
    array<Progress,2> practice;
    map<string,Memory> shared;
    map<string,string> titles;
    set<string> deleted;
    NLOHMANN_DEFINE_TYPE_INTRUSIVE_WITH_DEFAULT(State,prefs,books,days,schema,mode,drill,single,bindings,minutes,rules,notes,practice,shared,titles,deleted,streak,showStreak,counts,resetOnError,unlimited,examplesOnly,freshRun,sentenceMode,modeStreak,modeFreshRun)
    void validate(bool legacy){
        prefs.validate();schema=15;freshRun=clamp(freshRun,0,5);streak=clamp(streak,0,1000000000);
        if(legacy){
            bindings[Activate]=chord(prefs.modifiers,prefs.key);
            int old=prefs.speakKey;
            for(auto&v:bindings)if(v==old)v=defaults[Speak];
            bindings[Speak]=old;
            auto b=books.find(prefs.deck);
            if(b!=books.end()&&b->second.shuffle)mode=2;
            else if(!prefs.review)mode=1;
        }
        if(!safeBinding(Activate,bindings[0]))bindings[0]=defaults[0];
        if(!validKeys(bindings))bindings=defaults;
        prefs.key=bindings[0]&255;prefs.modifiers=bindings[0]>>8;
        if(!validIntervals(minutes))minutes=defaultDelays;
        for(auto &r:rules){r.threshold=clamp(r.threshold,0,99);r.remove=clamp(r.remove,0,99);}
        mode=clamp(mode,0,2);drill=clamp(drill,0,2);
        if(drill&&!notes[drill-1].count(practice[drill-1].noteKey))drill=0;
    }
};
// Older positions and word indices have no meaning in this corpus.
inline State preferencesOnly(const J &j){
    State s;auto p=j.at("prefs");
    s.prefs=p.get<Preferences>();auto &c=s.prefs;
    c.deck="demo";
    if(!p.contains("styles")){
        c.styles[MainText]={clamp(c.size,20,76),clamp(c.size/11,1,8),2,c.normal};
        for(int i=SoundText;i<=Notice;++i)c.styles[i].ink=c.sub;
        for(int i=SoundText;i<=Context;++i)c.styles[i].size=clamp(int(c.size*.39f+.5f),14,24)-(i==Context?2:0);
        c.styles[Streak].ink=c.good;
    }
    s.showStreak=j.value("showStreak",true);s.resetOnError=j.value("resetOnError",false);
    s.bindings=j.value("bindings",defaults);s.rules=j.value("rules",s.rules);
    s.minutes=j.value("minutes",defaultDelays);
    s.mode=j.value("mode",0);s.unlimited=j.value("unlimited",j.value("infinite",false));
    s.validate(!j.contains("bindings"));return s;
}
struct Engine {
    State state;
    const Deck *deck=nullptr;
    vector<Word> sentences;
    const vector<Word>& items()const{return state.sentenceMode?sentences:deck->words;}
    string progressKey()const{return state.prefs.deck+(state.sentenceMode?":sentences":"");}
    static string memoryKey(const Word&w){return w.sentence?"sentence:"+folded(w.targetWord)+"|"+folded(w.name):folded(w.name);}
    string dayKey(const string&date){return date+((state.drill?word().sentence:state.sentenceMode)?":sentences":"");}
    Stats& stats(){return state.days[dayKey(day)];}
    void buildSentences(){
        sentences.clear();if(!deck||!state.sentenceMode)return;set<string> seen;
        for(const auto&w:deck->words){
            if(w.sentence){if(seen.insert(memoryKey(w)).second)sentences.push_back(w);continue;}
            auto sep=w.example.find("｜");if(sep==string::npos)continue;
            string en=clean(w.example.substr(0,sep)),zh=clean(w.example.substr(sep+string("｜").size()));
            if(en.size()<5||en.size()>180||zh.empty()||en.find(' ')==string::npos||!all_of(en.begin(),en.end(),sentenceChar))continue;
            Word sentence{en,w.uk,w.us,w.pos,zh,"",""};sentence.sentence=true;sentence.targetWord=w.name;sentence.targetMeaning=w.meaning;if(seen.insert(memoryKey(sentence)).second)sentences.push_back(move(sentence));
        }
    }
    void setSentenceMode(bool on){if(state.sentenceMode==on)return;pause();state.drill=0;state.single=false;state.modeStreak[state.sentenceMode]=state.streak;state.modeFreshRun[state.sentenceMode]=state.freshRun;state.sentenceMode=on;state.freshRun=clamp(state.modeFreshRun[on],0,5);state.streak=max(0,state.modeStreak[on]);if(deck)select(*deck,true);}
    vector<int> order;
    uint64_t last=0;
    string lastDay,day;
    int64_t now=0;
    bool stopped=false,limit=false;
    // Only actual additions generate a signal. The window consumes it once.
    unsigned pendingBooks=0;
    unsigned consumeBooks(){unsigned bits=pendingBooks;pendingBooks=0;return bits;}
    bool available() const{return state.drill||(deck&&!items().empty());}
    void deselect(){
        pause();cfg().deck.clear();deck=nullptr;order.clear();sentences.clear();
        limit=!state.drill;stopped=false;
        if(state.drill)validateTyped();
    }
    Preferences& cfg(){return state.prefs;}
    Progress& regular(){return state.books.at(progressKey());}
    Progress& p(){return state.drill?state.practice[state.drill-1]:regular();}
    Card& card(){return state.notes[state.drill-1].at(p().noteKey);}
    const Word& word(){return state.drill?card().word:items().at(p().current);}
    void clockAt(int64_t ts,string date){now=ts;day=move(date);}
    Memory& memory(){return state.shared[memoryKey(word())];}
    const Memory* lookup(int i)const{
        auto it=state.shared.find(memoryKey(items().at(i)));
        return it==state.shared.end()?nullptr:&it->second;
    }
    bool isReview(){
        if(state.drill)return true;
        auto m=lookup(p().current);return m&&m->times>0;
    }
    void setResetOnError(bool on){
        state.resetOnError=on;
        if(!on)return;
        // A wrong suffix that was typed before switching modes is not a new attempt.
        if(available()&&!limit)normalizeTurn();
    }
    void normalizeTurn(){
        if(!state.resetOnError)return;
        auto& t=p().typed;
        for(size_t i=0;i<t.size();++i)if(!hit(word(),i,t[i])){t.clear();break;}
    }
    void orderForBook(){
        auto &b=regular();int n=int(items().size());
        if(!n){order.clear();return;}
        if(b.chapter<0||b.chapter>(n+chapterSize-1)/chapterSize)b.chapter=0;
        bool section=b.chapter&&!state.unlimited;
        int start=section?(b.chapter-1)*chapterSize:0;
        int count=section?min(chapterSize,n-start):n;
        order.resize(count);iota(order.begin(),order.end(),start);
        if(b.shuffle){
            mt19937 gen(76831u+uint32_t(b.round));
            for(int i=count-1;i>0;--i)swap(order[i],order[gen()%(i+1)]);
        }
        if(b.cursor<0||b.cursor>=count)b.cursor=0;
    }
    void validateTyped(){
        auto &b=p();if(b.typed.size()>word().name.size()||!all_of(b.typed.begin(),b.typed.end(),word().sentence?sentenceChar:validChar)||perfect(word(),b.typed))
            b.typed.clear();
        normalizeTurn();
    }
    void select(const Deck&d,bool restore=false){
        pause();limit=stopped=false;
        if(!restore)state.drill=0;
        deck=&d;cfg().deck=d.id;buildSentences();
        auto [it,fresh]=state.books.try_emplace(progressKey());auto&b=it->second;
        if(fresh||!restore)b.shuffle=state.mode==2;
        orderForBook();
        if(order.empty()){limit=!state.drill;if(state.drill)validateTyped();return;}
        // A scope change can exclude the partially typed word. Finish it once before
        // applying the new range, including when the app is restarted mid-turn.
        bool inFlight=b.current>=0&&b.current<int(items().size())&&(!b.typed.empty()||b.missed);
        if(!eligible(b.current)&&!inFlight){
            b.current=order[b.cursor];b.typed.clear();b.revisiting=b.missed=b.pinned=false;
        }
        if(state.drill&&!state.notes[state.drill-1].count(p().noteKey))state.drill=0;
        validateTyped();if(!state.drill)refresh();
    }
    void pause(){last=0;}
    bool eligible(int i){
        return i>=0&&i<int(items().size())&&(state.unlimited||!regular().chapter||i/chapterSize+1==regular().chapter)
            &&(state.sentenceMode||!state.examplesOnly||deck->imported||!items()[i].example.empty());
    }
    void changeScope(bool all,bool examples){
        state.unlimited=all;state.examplesOnly=examples;
        if(!deck)return;
        orderForBook();
        if(order.empty()){limit=!state.drill;return;}
        auto &b=regular();
        if(!eligible(b.current)&&b.typed.empty()&&!b.missed)b.pinned=false;
        if(!state.drill){
            if(b.typed.empty()&&!b.missed)b.pinned=false;
            refresh();
        }
    }
    static void clearTurn(Progress&b){b.typed.clear();b.missed=b.pinned=b.revisiting=b.early=false;}
    void restart(int chapter,bool shuffle,bool clear){
        state.drill=0;auto &b=regular();clearTurn(b);b.chapter=chapter;b.shuffle=shuffle;b.cursor=0;b.round=0;
        if(clear){for(auto&w:items())state.shared.erase(memoryKey(w));state.freshRun=0;}
        orderForBook();schedule();pause();
    }
    void schedule(int avoid=-1,bool allowEarly=false){
        limit=false;auto &b=regular();clearTurn(b);
        if(order.empty()){limit=true;return;}
        bool canLearn=state.unlimited||stats().fresh<cfg().goal;
        bool insert=allowEarly||state.freshRun>=5;
        int fresh=-1,due=-1,early=-1,again=-1;
        int64_t first=INT64_MAX,oldest=INT64_MAX;
        // Look ahead for new words, do a full due scan only on review turns.
        for(int offset=0;offset<int(order.size());++offset){
            int n=(b.cursor+offset)%order.size(),idx=order[n];
            if(!eligible(idx))continue;
            if(idx==avoid){again=n;continue;}
            auto m=lookup(idx);
            if(!m||!m->times){
                if(canLearn&&fresh<0){fresh=n;if(!insert)break;}
                continue;
            }
            if(m->due>0&&m->due<=now&&m->due<first){first=m->due;due=idx;}
            if(m->last<oldest){oldest=m->last;early=idx;}
        }
        if(again>=0){
            auto m=lookup(avoid);
            if((!m||!m->times)&&canLearn&&fresh<0)fresh=again;
            if(m&&m->times&&early<0&&(fresh<0||allowEarly)){
                early=avoid;
                if(m->due>0&&m->due<=now)due=avoid;
            }
        }
        b.pinned=true;
        if(insert&&(due>=0||early>=0)){
            b.revisiting=true;b.early=due<0;b.current=b.early?early:due;return;
        }
        if(fresh>=0){b.cursor=fresh;b.current=order[fresh];return;}
        if(due>=0||(early>=0&&state.unlimited)){
            b.revisiting=true;b.early=due<0;b.current=b.early?early:due;return;
        }
        b.current=order[b.cursor];b.pinned=false;limit=true;
    }
    bool requestEarly(){
        if(!deck||order.empty()||state.drill||p().missed||!p().typed.empty())return false;
        for(int i:order){
            auto m=lookup(i);
            if(eligible(i)&&m&&m->times){schedule(-1,true);return !limit;}
        }
        return false;
    }
    void refresh(){
        stopped=false;
        if(!available()){limit=true;return;}
        limit=false;
        if(!state.drill){
            auto&b=p();
            if(b.typed.empty()&&!b.missed&&(!b.pinned||!eligible(b.current)||(!b.revisiting&&!b.early&&isReview())))schedule();
            else if(b.typed.empty()&&!b.missed&&!isReview()&&!state.unlimited&&stats().fresh>=cfg().goal)schedule();
            normalizeTurn();
        }
    }
    void startBook(int i,const string &key="",bool single=false){
        auto &list=state.notes.at(i);
        if(list.empty()||(!key.empty()&&!list.count(key)))return;
        pause();limit=stopped=false;state.drill=i+1;state.single=single;
        auto &b=p();
        if(!key.empty()&&b.noteKey!=key){clearTurn(b);b.noteKey=key;}
        if(!list.count(b.noteKey)){clearTurn(b);b.noteKey=list.begin()->first;}
        validateTyped();
    }
    void leaveBook(){
        state.drill=0;state.single=false;pause();refresh();
    }
    void endCard(){
        int i=state.drill-1;auto &b=p();auto &list=state.notes[i];
        auto it=list.upper_bound(b.noteKey);
        clearTurn(b);
        bool finish=state.single||it==list.end();
        b.noteKey=list.empty()?"":(it==list.end()?list.begin():it)->first;
        if(finish){leaveBook();stopped=true;}
    }
    void removeCard(int i,string key){
        state.notes[i].erase(key);
        if(state.practice[i].noteKey==key){
            if(state.drill==i+1)endCard();else state.practice[i]={};
        }
    }
    void clearBook(int i){
        state.notes[i].clear();state.practice[i]={};if(state.drill==i+1)leaveBook();
    }
    bool addCard(int kind,bool hand){
        const string k=memoryKey(word());
        auto &list=state.notes[kind];
        if(list.count(k)){
            if(hand)list[k].manual=true;
            return false;
        }
        auto &m=memory();
        Card c{word(),deck?deck->title:"",deck?deck->id:"",p().current,0,m.attempts,0,hand,now};
        if(state.drill){auto &old=card();c.source=old.source;c.origin=old.origin;c.index=old.index;}
        list.emplace(k,move(c));pendingBooks|=1u<<kind;return true;
    }
    void incorrect(){
        state.streak=0;
        auto &b=p();auto &m=memory();bool first=!b.missed;
        if(first){b.missed=true;stats().errors++;++m.badTurns;}
        ++m.failures;++m.attempts;m.correct=0;m.last=now;
        if(m.times){m.stage=1;m.due=now+60LL*state.minutes[0];}
        string k=memoryKey(word());
        for(int i:{0,1}){
            auto &list=state.notes[i];auto &rule=state.rules[i];
            auto it=list.find(k);
            if(it!=list.end()){
                if(!state.drill||state.drill==i+1){it->second.correct=0;it->second.errors++;}
            }else if(rule.threshold>0&&(i==0?m.failures>=rule.threshold:first&&m.badTurns>=rule.threshold)){
                addCard(i,false);
            }
        }
    }
    void success(){
        auto &b=p();auto &m=memory();auto &stats=this->stats();
        bool unseen=!m.times,drill=state.drill>0;
        bool due=m.due>0&&m.due<=now&&!b.early;
        bool missed=b.missed;int old=b.current;
        stats.completed++;
        if(!missed&&state.streak<1000000000)++state.streak;
        if(unseen&&!drill){stats.fresh++;state.freshRun=min(5,state.freshRun+1);}
        else if(!drill)state.freshRun=0;
        if(drill||!unseen||b.revisiting)stats.reviewed++;
        if(!missed){
            ++m.correct;m.badTurns=0;
            if(due&&!unseen){m.stage=min(7,m.stage+1);stats.dueDone++;}
        }
        if(missed)m.correct=0;
        if(unseen||missed)m.stage=1;
        if(m.stage<1||m.stage>7)m.stage=1;
        if(unseen||missed||due)m.due=m.stage==7?0:now+60LL*state.minutes[m.stage-1];
        ++m.times;m.last=now;m.failures=0;
        string k=memoryKey(word());
        for(int i:{0,1}){
            if(drill&&state.drill!=i+1)continue;
            auto &list=state.notes[i];auto it=list.find(k);if(it==list.end())continue;
            auto &c=it->second;int needed=state.rules[i].remove;
            if(!missed){++c.correct;++c.passes;}else c.correct=0;
            if(needed>0&&c.correct>=max(needed,c.manual?2:1))list.erase(it);
        }
        if(drill){endCard();return;}
        if(!b.revisiting&&!b.early){
            if(++b.cursor>=int(order.size())){b.cursor=0;b.round++;orderForBook();}
        }
        schedule(old);
    }
    void skip(){
        state.streak=0;
        if(state.drill){endCard();return;}
        auto &b=p();int old=b.current;
        if(!b.revisiting&&!b.early)b.cursor=(b.cursor+1)%order.size();
        else state.freshRun=0;
        schedule(old);b.pinned=!limit;
    }
    void retry(){
        p().typed.clear();p().pinned=true; // keep this word-turn's error flag
    }
    bool input(char c,uint64_t tick,const string&date,bool autoRepeat=false){
        if(!available()||autoRepeat||stopped||limit)return false;
        day=date;auto &b=p();auto &w=word();
        if(c=='\b'){if(b.typed.empty())return false;}
        else if(!(w.sentence?sentenceChar(c):validChar(c))||b.typed.size()>=w.name.size())return false;
        auto &stats=this->stats();
        if(last&&tick>last&&tick-last<=12000&&lastDay==date)stats.ms+=tick-last;
        last=tick;lastDay=date;b.pinned=true;
        if(c=='\b'){b.typed.pop_back();return false;}
        bool cleanPrefix=true;
        for(size_t i=0;i<b.typed.size();i++)if(!hit(w,i,b.typed[i])){cleanPrefix=false;break;}
        if(cleanPrefix&&!hit(w,b.typed.size(),c)){
            incorrect();
            if(state.resetOnError){b.typed.clear();return false;}
        }
        b.typed+=c;
        if(!perfect(w,b.typed))return false;
        success();return true;
    }
};
}

