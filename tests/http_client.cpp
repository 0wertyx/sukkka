#include "engine.hpp"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <thread>
using namespace lingua;
using namespace std::chrono;
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"FAIL %d: %s\n",__LINE__,#x);return 1;}}while(false)
int main(int argc,char** argv){CHECK(argc==2);Settings s;s.ollamaPort=s.librePort=std::stoul(argv[1]);Dictionary d;
    for(auto engine:{Engine::ollama,Engine::libre}){s.engine=engine;auto r=translate(s,d,L"hello\n\"world\"");CHECK(r.error==Error::none&&r.text==L"Привет 🌍");CHECK(translate(s,d,L"bad").error==Error::malformed);CHECK(translate(s,d,L"missing").status==404);CHECK(translate(s,d,L"redirect").status==307);}
    std::stop_source stop;auto t=steady_clock::now();std::jthread cancel([&]{std::this_thread::sleep_for(milliseconds(80));stop.request_stop();});CHECK(translate(s,d,L"slow",stop.get_token()).error==Error::cancelled);CHECK(steady_clock::now()-t<seconds(1));
    DWORD before=0,after=0;GetProcessHandleCount(GetCurrentProcess(),&before);std::vector<double> samples;
    for(int i=0;i<60;i++){auto start=steady_clock::now();CHECK(translate(s,d,L"hello").error==Error::none);samples.push_back(duration<double,std::milli>(steady_clock::now()-start).count());}
    std::this_thread::sleep_for(milliseconds(150));GetProcessHandleCount(GetCurrentProcess(),&after);std::sort(samples.begin(),samples.end());std::printf("loopback fixture 60 requests, p50 %.2f ms p95 %.2f ms, handles %lu -> %lu\n",samples[30],samples[56],before,after);CHECK(after<=before+4);}
