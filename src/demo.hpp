#pragma once
#include "core.hpp"
namespace whisper {
inline Deck demoDeck(){
    Deck d{"demo","原创练习",{
        {"lantern","ˈlæntən","ˈlæntərn","n.","灯笼","a blue lantern｜一盏蓝灯笼","We hung a lantern by the garden gate.｜我们在花园门边挂了一盏灯笼。"},
        {"fold","fəʊld","foʊld","v.","折叠","fold a map｜折叠地图","Fold the map along the river.｜沿着河流把地图折起来。"},
        {"pocket","ˈpɒkɪt","ˈpɑːkɪt","n.","口袋","a deep pocket｜很深的口袋","A plum rolled out of my pocket.｜一颗李子从我的口袋里滚了出来。"},
        {"drift","drɪft","drɪft","v.","漂移","drift away｜渐渐漂远","Two leaves drift past the pier.｜两片树叶从码头旁漂过。"},
        {"bridge","brɪdʒ","brɪdʒ","n.","桥","a stone bridge｜一座石桥","A red kite flew under the bridge.｜一只红风筝从桥下飞过。"},
        {"quiet","ˈkwaɪət","ˈkwaɪət","adj.","安静的","a quiet room｜安静的房间","The bakery is quiet after lunch.｜午饭后面包店很安静。"}
    }};
    d.total=int(d.words.size());return d;
}
}
