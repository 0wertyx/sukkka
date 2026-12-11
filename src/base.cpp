#include "base.hpp"
#include <algorithm>
#include <cwctype>

namespace lingua {
std::wstring wide(std::string_view s){
    if(s.empty() || s.size()>INT_MAX) return {};
    int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),int(s.size()),nullptr,0);
    std::wstring out(n,0); if(n) MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),int(s.size()),out.data(),n); return out;
}
std::string utf8(std::wstring_view s){
    if(s.empty() || s.size()>INT_MAX) return {};
    int n=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,s.data(),int(s.size()),nullptr,0,nullptr,nullptr);
    std::string out(n,0); if(n) WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,s.data(),int(s.size()),out.data(),n,nullptr,nullptr); return out;
}
std::wstring lower(std::wstring_view s){
    std::wstring r(s); if(!r.empty()) CharLowerBuffW(r.data(),DWORD(r.size())); return r;
}
bool letter(wchar_t c){ WORD t=0; return GetStringTypeW(CT_CTYPE1,&c,1,&t) && (t&C1_ALPHA); }
bool wordChar(wchar_t c){return letter(c)||c==L'\''||c==L'’'||c==L'-';}
std::wstring trim(std::wstring_view s){while(!s.empty()&&iswspace(s.front()))s.remove_prefix(1); while(!s.empty()&&iswspace(s.back()))s.remove_suffix(1);return std::wstring(s);}
bool modelName(std::wstring_view s){return !s.empty() && s.size()<96 && std::all_of(s.begin(),s.end(),[](wchar_t c){return (c>=L'a'&&c<=L'z')||(c>=L'A'&&c<=L'Z')||(c>=L'0'&&c<=L'9')||c==L':'||c==L'-'||c==L'/'||c==L'_'||c==L'.';});}
static bool hotkey(Key k){return k.mods && !(k.mods&~(MOD_ALT|MOD_CONTROL|MOD_SHIFT)) && ((k.vk>='A'&&k.vk<='Z')||(k.vk>=VK_F1&&k.vk<=VK_F24 && k.vk!=VK_F12));}
bool valid(const Settings& s){return s.version==1 && !(s.flags&~63u) && DWORD(s.source)<4 && DWORD(s.target)<4 && s.source!=s.target && DWORD(s.engine)<3 && DWORD(s.theme)<3 && s.opacity>=35 && s.opacity<=100 && s.effects<=100 && s.tint<=0xffffff && s.model[95]==0 && modelName(s.model) && s.ollamaPort>0&&s.ollamaPort<=65535 && s.librePort>0&&s.librePort<=65535 && hotkey(s.translate)&&hotkey(s.live)&&hotkey(s.t9)&& s.translate!=s.live && s.translate!=s.t9 && s.live!=s.t9;}
Settings loadSettings(){Settings s; DWORD n=sizeof s; if(RegGetValueW(HKEY_CURRENT_USER,L"Software\\Lingua",L"Settings.v1",RRF_RT_REG_BINARY,nullptr,&s,&n)!=ERROR_SUCCESS||n!=sizeof s||!valid(s))return {};return s;}
bool saveSettings(const Settings& s){return valid(s)&&RegSetKeyValueW(HKEY_CURRENT_USER,L"Software\\Lingua",L"Settings.v1",REG_BINARY,&s,sizeof s)==ERROR_SUCCESS;}
std::wstring modulePath(HMODULE h){std::wstring s(32768,0);auto n=GetModuleFileNameW(h,s.data(),DWORD(s.size()));if(!n||n==s.size())return {};s.resize(n);return s;}
}
