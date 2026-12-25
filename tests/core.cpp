#include "../src/catalog.hpp"
#include "../src/demo.hpp"
#include <cassert>
#include <fstream>
#include <iostream>
using namespace whisper;
int main(){
    Engine e;e.clockAt(100000,"day");
    Deck d=demoDeck();vector<Deck*> decks{&d};
    auto prepare=[](Deck&v){return !v.words.empty();};
    ensureActive(e,decks,prepare);assert(d.total==6&&e.word().name=="lantern");
    e.state.deleted.insert(d.id);ensureActive(e,decks,prepare);
    assert(!e.available()&&!e.input('x',1,"day"));
    ifstream f("examples/sample.csv",ios::binary);assert(f);
    auto p=parseInput(string(istreambuf_iterator<char>(f),{}),".csv");
    assert(p.words.size()==2&&!p.invalid);
    auto v=readDeck(writeJSON(p.words),"user_test","sample");v.imported=true;
    Browser browser;browser.search(0,v,"小径");assert(browser.matches.size()==1&&!e.available());
    e.select(v);assert(e.word().name=="cloud");
    e.setResetOnError(true);
    e.input('x',2,"day");e.input('x',3,"day",true);
    assert(e.memory().attempts==1&&e.p().typed.empty()&&e.state.notes[1].size()==1);
    for(char c:string("cloud"))e.input(c,4,"day");
    assert(e.word().name=="trail"&&e.state.streak==0);
    e.input('t',5,"day");Engine r;r.state=J::parse(J(e.state).dump()).get<State>();
    r.state.validate(false);r.select(v,true);assert(r.p().typed=="t");
    for(char c:string("rail"))r.input(c,6,"day");
    assert(r.state.streak==1&&r.limit);
    r.state.deleted.clear();r.select(d);assert(r.word().name=="lantern");
    assert(parseInput("word,meaning\n@,bad\n",".csv").invalid==1);
    cout<<"PASS demo, empty, import, search, retype, repeat, resume, streak, restore, invalid CSV\n";
}
