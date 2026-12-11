#include "json.hpp"
#include "base.hpp"
#include <cctype>
namespace lingua::json {
std::string quote(std::wstring_view s){std::string out="\"";constexpr char hex[]="0123456789abcdef";for(unsigned char c:utf8(s)){if(c=='"'||c=='\\'){out+='\\';out+=char(c);}else if(c<32){out+="\\u00";out+=hex[c>>4];out+=hex[c&15];}else out+=char(c);}out+='"';return out;}
namespace {
struct Parser{
    std::string_view s,key;std::optional<std::wstring> found;
    void ws(){while(!s.empty()&&std::string_view(" \r\n\t").find(s.front())!=s.npos)s.remove_prefix(1);}
    bool take(char c){ws();if(s.empty()||s.front()!=c)return false;s.remove_prefix(1);return true;}
    bool hex(wchar_t& x){if(s.size()<4)return false;unsigned v=0;for(char c:s.substr(0,4)){int n=c>='0'&&c<='9'?c-'0': c>='a'&&c<='f'?c-'a'+10:c>='A'&&c<='F'?c-'A'+10:-1;if(n<0)return false;v=(v<<4)|unsigned(n);}s.remove_prefix(4);x=wchar_t(v);return true;}
    bool str(std::string& o){if(!take('"'))return false;while(!s.empty()){unsigned char c=s.front();s.remove_prefix(1);if(c=='"')return o.empty()||!wide(o).empty();if(c<32)return false;if(c!='\\'){o+=char(c);continue;}if(s.empty())return false;char e=s.front();s.remove_prefix(1);switch(e){case '"':case '/':case '\\':o+=e;break;case 'b':o+='\b';break;case 'f':o+='\f';break;case 'n':o+='\n';break;case 'r':o+='\r';break;case 't':o+='\t';break;case 'u':{wchar_t a;if(!hex(a))return false;std::wstring u(1,a);if(a>=0xd800&&a<=0xdbff){if(!s.starts_with("\\u"))return false;s.remove_prefix(2);wchar_t b;if(!hex(b)||b<0xdc00||b>0xdfff)return false;u+=b;}else if(a>=0xdc00&&a<=0xdfff)return false;o+=utf8(u);break;}default:return false;}}return false;}
    bool value(unsigned depth){if(depth>32)return false;ws();if(s.empty())return false;if(s.front()=='"'){std::string t;return str(t);}if(s.front()=='{')return obj(depth);if(take('[')){if(take(']'))return true;do{if(!value(depth+1))return false;}while(take(','));return take(']');}for(auto t:{"true","false","null"})if(s.starts_with(t)){s.remove_prefix(strlen(t));return true;}
        if(s.starts_with('-'))s.remove_prefix(1);
        auto digit=[&](){return !s.empty()&&s.front()>='0'&&s.front()<='9';};if(!digit())return false;if(s.front()=='0')s.remove_prefix(1);else while(digit())s.remove_prefix(1);if(s.starts_with('.')){s.remove_prefix(1);if(!digit())return false;while(digit())s.remove_prefix(1);}if(s.starts_with('e')||s.starts_with('E')){s.remove_prefix(1);if(s.starts_with('+')||s.starts_with('-'))s.remove_prefix(1);if(!digit())return false;while(digit())s.remove_prefix(1);}return true;}
    bool obj(unsigned depth){if(!take('{'))return false;if(take('}'))return true;do{std::string k;if(!str(k)||!take(':'))return false;if(depth==0&&k==key){std::string v;if(found||!str(v))return false;found=wide(v);}else if(!value(depth+1))return false;}while(take(','));return take('}');}
};}
std::optional<std::wstring> field(std::string_view s,std::string_view k){if(s.size()>256*1024)return {};Parser p{s,k,{}};if(!p.obj(0))return {};p.ws();return p.s.empty()?p.found:std::nullopt;}
}
