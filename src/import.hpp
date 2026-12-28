#pragma once
#include "core.hpp"
#include <sstream>
namespace whisper {
using Row=vector<string>;
const Row columns={"word","meaning","pos","ukphone","usphone","phrase","example"};
inline bool spellable(const string&name){
    return !name.empty()&&name.size()<=96&&all_of(name.begin(),name.end(),validChar)
      &&any_of(name.begin(),name.end(),[](char c){return lower(c)>='a'&&lower(c)<='z';});
}
struct Preview{
    vector<Word> words;
    int total=0,duplicate=0,blank=0,invalid=0,noMeaning=0,noPos=0,noIPA=0;
    set<string> seen;
    void add(Word w){
        if((w.sentence?(w.name.empty()||w.name.size()>180||!all_of(w.name.begin(),w.name.end(),sentenceChar)):!spellable(w.name))||w.pos.size()>40||w.meaning.size()>3000||w.example.size()>3000||w.phrase.size()>3000){++invalid;return;}
        if(!seen.insert(Engine::memoryKey(w)).second){++duplicate;return;}
        noMeaning+=w.meaning.empty();noPos+=w.pos.empty();noIPA+=w.uk.empty()&&w.us.empty();
        words.push_back(move(w));
    }
};
template<class T> inline void rows(const string&raw,char delim,T fn){
    Row row;string field;bool quoted=false,closed=false,bad=false;
    auto finish=[&]{if(row.size()<100)row.push_back(clean(field));else bad=true;field.clear();closed=false;};
    for(size_t i=0;i<raw.size();i++){
        char c=raw[i];
        if(quoted){
            if(c=='"'){
                if(i+1<raw.size()&&raw[i+1]=='"'){field+='"';++i;}else{quoted=false;closed=true;}
            }else field+=c;
        }else if(c==delim)finish();
        else if(c=='\n'||c=='\r'){
            if(c=='\r'&&i+1<raw.size()&&raw[i+1]=='\n')++i;
            finish();fn(row,bad);row.clear();bad=false;
        }else if(c=='"'&&field.empty()&&!closed)quoted=true;
        else{if(c=='"'||closed)bad=true;field+=c;}
    }
    if(!field.empty()||!row.empty()||closed||quoted){finish();fn(row,bad||quoted);}
}
inline Preview parseInput(string raw,string ext,const set<string>&existing={}){
    if(raw.size()>32*1024*1024||raw.find('\0')!=string::npos)throw invalid_argument("file");
    if(raw.rfind("\xef\xbb\xbf",0)==0)raw.erase(0,3);
    Preview p;p.seen=existing;
    if(ext==".json"){
        auto d=readDeck(raw,"","",true);
        p.invalid=d.rejected;p.total=int(d.words.size())+d.rejected;
        for(auto &w:d.words)p.add(move(w));return p;
    }
    if(ext!=".csv"&&ext!=".tsv"&&ext!=".txt")throw invalid_argument("format");
    char separator=ext==".csv"?',':'\t';
    bool header=false,first=true;
    map<string,int> slots;
    rows(raw,separator,[&](const Row&r,bool bad){
        if(!r.empty()&&r[0].size()&&r[0][0]=='#'&&separator=='\t')return;
        if(++p.total>60000+int(first))throw invalid_argument("limit");
        if(bad){p.invalid++;return;}
        if(all_of(r.begin(),r.end(),[](auto&s){return s.empty();})){p.blank++;return;}
        if(first){
            first=false;
            for(int i=0;i<(int)r.size();++i){
                auto label=folded(r[i]);
                if(label=="name"||label=="单词"||label=="front")label="word";
                if(label=="释义"||label=="back")label="meaning";
                slots[label]=i;
            }
            header=slots.count("word")&&(separator==','||slots.count("meaning"));
            if(header){--p.total;return;}
            slots.clear();
            for(int i=0;i<(separator==','?7:2);i++)slots[columns[i]]=i;
        }
        if((header&&r.size()==1&&slots.size()>1)||(separator==','&&r.size()>7)||(!header&&separator==','&&r.size()==1)){p.invalid++;return;}
        auto val=[&](const char*key){return slots.count(key)&&slots[key]<int(r.size())?r[slots[key]]:string();};
        Word w{val("word"),phone(val("ukphone")),phone(val("usphone")),val("pos"),val("meaning"),val("phrase"),val("example")};
        p.add(move(w));
    });
    return p;
}
inline string csvQuote(string value){
    if(!value.empty()&&string("=+-@").find(value.front())!=string::npos)value="'"+value;
    string out="\"";for(char c:value){if(c=='"')out+='"';out+=c;}return out+'"';
}
inline string writeCSV(const vector<Word>&words){
    string out="\xef\xbb\xbfword,meaning,pos,ukphone,usphone,phrase,example\r\n";
    for(auto&w:words)out+=csvQuote(w.name)+","+csvQuote(w.meaning)+","+csvQuote(w.pos)+","+
        csvQuote(w.uk)+","+csvQuote(w.us)+","+csvQuote(w.phrase)+","+csvQuote(w.example)+"\r\n";
    return out;
}
inline string writeJSON(const vector<Word>&words){
    J array=J::array();
    for(const auto&w:words)array.push_back({{"name",w.name},{"trans",J::array({w.meaning})},{"pos",w.pos},
        {"ukphone",w.uk},{"usphone",w.us},{"phrase",w.phrase},{"example",w.example},{"sentence",w.sentence},{"targetWord",w.targetWord},{"targetMeaning",w.targetMeaning}});
    return array.dump(2);
}
inline vector<Word> loadPack(const string&raw){
    vector<Word> words;
    rows(raw,'\t',[&](const Row&r,bool bad){
        if(bad||r.size()!=8||!spellable(r[0]))throw invalid_argument("pack");
        words.push_back({r[0],r[3],r[4],r[2],r[1],r[5],r[6]});
    });
    if(words.empty())throw invalid_argument("missing");return words;
}
}
