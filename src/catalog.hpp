#pragma once
#include "import.hpp"
namespace whisper {
// Never reorder or erase the slots. A restored deck has its original ID and index space.
template<class Collection, class Prepare>
void ensureActive(Engine &e, Collection &collection, Prepare prepare){
    const auto target=e.cfg().deck;
    for(bool preferred:{true,false}){
        for(auto &entry:collection){
            Deck &d=*entry;
            if((d.id==target)!=preferred||e.state.deleted.count(d.id)||d.broken)continue;
            if(!prepare(d)||d.words.empty())continue;
            e.select(d,true);
            return;
        }
    }
    e.deselect();
}
struct Browser {
    static constexpr int pageSize=8;
    int index=-1,first=0;
    string query;
    vector<int> matches;
    void close(){index=-1;first=0;query.clear();matches.clear();}
    void search(int slot,const Deck &d,string text){
        close();index=slot;query=folded(move(text));
        matches.reserve(d.words.size());
        for(int i=0;i<int(d.words.size());++i){
            const auto &w=d.words[i];
            if(query.empty()||folded(w.name).find(query)!=string::npos||
                folded(w.meaning).find(query)!=string::npos)matches.push_back(i);
        }
    }
    int pages()const{return max(1,(int(matches.size())+pageSize-1)/pageSize);}
    int page()const{return first/pageSize+1;}
    void go(int n){first=(clamp(n,1,pages())-1)*pageSize;}
};
// No queue and no timer reset on subsequent typing or duplicate additions.
struct BookNotice{
    unsigned mask=0;
    uint64_t until=0;
    void offer(unsigned additions,uint64_t now){
        if(!additions)return;
        mask=(now+900>until?0:mask)|additions;
        until=now+1150;
    }
    float alpha(uint64_t now)const{
        return !mask||now>=until?0.f:min(1.f,float(until-now)/300.f);
    }
    bool expire(uint64_t now){
        if(!mask||now<until)return false;
        clear();return true;
    }
    void clear(){mask=0;until=0;}
};
inline Preview parseNewWords(string input){
    // One word per line or English | Chinese, with TSV also accepted.
    replace(input.begin(),input.end(),'|','\t');
    return parseInput(move(input),".tsv");
}
}
