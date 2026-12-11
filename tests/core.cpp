#include "engine.hpp"
#include "json.hpp"
#include <algorithm>
#include <chrono>
#include <cstdio>
using namespace lingua;
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#x);return 1;}}while(false)
int main(){
    Settings s; CHECK(valid(s));auto bad=s;bad.t9=bad.live;CHECK(!valid(bad));bad=s;bad.opacity=0;CHECK(!valid(bad));
    CHECK(wide(utf8(L"Їжак żółć ёж 🌍"))==L"Їжак żółć ёж 🌍");CHECK(wide("\xc0\xaf").empty());
    auto doc="{\"nested\":{\"response\":\"wrong\"},\"other\":[true,null,-1.23e2],\"response\":\"\\u0410\\ud83c\\udf0d\\n\"}";
    CHECK(json::field(doc,"response")==L"А🌍\n");CHECK(!json::field("{\"x\":\"\\ud800\"}","x"));CHECK(!json::field("{\"x\":\"ok\"}bad","x"));CHECK(!json::field("{\"x\":\"ok\",\"x\":\"no\"}","x"));
    Dictionary d;CHECK(d.add({L"loop",L"цикл",L"pętla",L"цикл"}));CHECK(!d.add({L"bad\tterm",{},{},{}}));auto p=std::filesystem::temp_directory_path()/(L"Lingua-unit-"+std::to_wstring(GetCurrentProcessId()))/L"test.tsv";
    CHECK(d.save(p));Dictionary copy;CHECK(copy.load(p));CHECK(copy.rows==d.rows);std::filesystem::remove(p);std::filesystem::remove(p.parent_path());
    s.engine=Engine::glossary;CHECK(translate(s,d,L"Good morning!").text==L"доброе утро!");s.source=Lang::pl;s.target=Lang::en;CHECK(translate(s,d,L"PĘTLA").text==L"loop");CHECK(translate(s,d,L"unknown").error==Error::missing);
    auto f=T9|Correct|Predict|Complete;CHECK(suggest(Lang::en,tail(L"good "),f,d).at(0)==L"morning");CHECK(suggest(Lang::en,tail(L"Hlelo"),f,d).at(0)==L"Hello");CHECK(suggest(Lang::uk,tail(L"щиро дяк"),f,d).at(0)==L"дякую");CHECK(suggest(Lang::ru,tail(L"большое спа"),f,d).at(0)==L"спасибо");CHECK(suggest(Lang::pl,tail(L"bardzo dzię"),f,d).at(0)==L"dziękuję");CHECK(suggest(Lang::en,tail(L"good "),Correct|T9,d).empty());
    CHECK(liveSpan(L"Hello. Good night!",false)==11);CHECK(!liveSpan(L"truncated sentence.",true));CHECK(!liveSpan(L"typing",false));
    std::stop_source stop;stop.request_stop();CHECK(translate(s,d,L"test",stop.get_token()).error==Error::cancelled);
    auto start=std::chrono::steady_clock::now();for(int i=0;i<1000;i++)suggest(Lang::en,tail(L"good monring"),f,d);auto us=std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now()-start).count();std::printf("core OK; T9 mean %.2f us (1000 calls)\n",us/1000.0);
}
