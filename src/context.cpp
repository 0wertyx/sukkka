#include "base.hpp"
#include <algorithm>
#include <cwctype>
namespace lingua {
Tail tail(std::wstring_view s){
    size_t i=s.size();while(i&&wordChar(s[i-1]))--i;Tail t;t.prefix=s.substr(i);
    while(i&&iswspace(s[i-1]))--i;
    auto end=i;while(i&&wordChar(s[i-1]))--i;t.previous=s.substr(i,end-i);return t;
}
size_t liveSpan(std::wstring_view s,bool clipped){
    if(s.empty()||!wcschr(L".!?",s.back()))return 0;
    size_t end=s.size(),i=end-1;while(i&&wcschr(L".!?",s[i-1]))--i;
    while(i&&!wcschr(L"\r\n.!?",s[i-1]))--i;
    if(!i&&clipped)return 0;
    while(i<end&&iswspace(s[i]))++i;
    return std::any_of(s.begin()+i,s.end(),letter)?end-i:0;
}
}
