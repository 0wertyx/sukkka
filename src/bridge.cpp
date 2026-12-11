#include "bridge.hpp"
#include <cstring>
namespace lingua::bridge {
constexpr ULONG_PTR signature=0x31474e4c;
HWND broker(){return FindWindowExW(HWND_MESSAGE,nullptr,shellClass,nullptr);}
static DWORD focusThread(){GUITHREADINFO g{};g.cbSize=sizeof g;auto fg=GetForegroundWindow();if(!fg||!GetGUIThreadInfo(GetWindowThreadProcessId(fg,nullptr),&g)||!g.hwndFocus)return 0;return GetWindowThreadProcessId(g.hwndFocus,nullptr);}
bool foregroundThread(HWND h){auto t=focusThread();return t&&t==GetWindowThreadProcessId(h,nullptr);}
HWND focusedTip(){auto t=focusThread();HWND h=nullptr;while(t&&(h=FindWindowExW(HWND_MESSAGE,h,tipClass,nullptr)))if(GetWindowThreadProcessId(h,nullptr)==t)return h;return nullptr;}
bool trustedBroker(HWND h,HMODULE self){
    if(!h||h!=broker())return false;DWORD pid=0;GetWindowThreadProcessId(h,&pid);HANDLE p=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);if(!p)return false;
    std::wstring image(32768,0);DWORD n=DWORD(image.size());BOOL ok=QueryFullProcessImageNameW(p,0,image.data(),&n);CloseHandle(p);if(!ok)return false;image.resize(n);
    auto path=modulePath(self);auto pos=path.find_last_of(L"\\/");if(pos==path.npos)return false;path.resize(pos+1);path+=L"Lingua.exe";return CompareStringOrdinal(image.c_str(),-1,path.c_str(),-1,TRUE)==CSTR_EQUAL;
}
bool send(HWND from,HWND to,const Message& m){if(!to||m.text.size()>maxText||m.previous.size()>64)return false;Header h=m.h;h.count=uint32_t(m.text.size());h.previous=uint32_t(m.previous.size());std::vector<unsigned char> data(sizeof h+(h.count+h.previous)*sizeof(wchar_t));memcpy(data.data(),&h,sizeof h);memcpy(data.data()+sizeof h,m.text.data(),h.count*2);memcpy(data.data()+sizeof h+h.count*2,m.previous.data(),h.previous*2);COPYDATASTRUCT d{signature,DWORD(data.size()),data.data()};DWORD_PTR ret=0;return SendMessageTimeoutW(to,WM_COPYDATA,reinterpret_cast<WPARAM>(from),reinterpret_cast<LPARAM>(&d),SMTO_ABORTIFHUNG|SMTO_BLOCK,80,&ret)&&ret==1;}
std::optional<Message> decode(const COPYDATASTRUCT* d){if(!d||d->dwData!=signature||!d->lpData||d->cbData<sizeof(Header))return {};Message m;memcpy(&m.h,d->lpData,sizeof(Header));auto& h=m.h;if(h.version!=1||h.count>maxText||h.previous>64||d->cbData!=sizeof h+2*(h.count+h.previous)||h.kind<Kind::capture||h.kind>Kind::applied)return {};auto* p=static_cast<const unsigned char*>(d->lpData)+sizeof h;m.text.resize(h.count);m.previous.resize(h.previous);memcpy(m.text.data(),p,2*h.count);memcpy(m.previous.data(),p+2*h.count,2*h.previous);if(m.text.find(L'\0')!=m.text.npos||m.previous.find(L'\0')!=m.previous.npos)return {};return m;}
}
