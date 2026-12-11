#include "bridge.hpp"
#include "engine.hpp"
#include "ui/preferences.hpp"
#include <shellapi.h>
#include <objbase.h>
#include <commctrl.h>
#include <mutex>
#include <thread>
#include <optional>
namespace lingua {
using bridge::Kind;using bridge::Message;
namespace {
constexpr UINT incoming=WM_APP+10, finished=WM_APP+11, trayClick=WM_APP+12, openPrefs=WM_APP+13;
struct App{
    HWND h=nullptr,owner=nullptr,origin=nullptr,captureWindow=nullptr;Settings s=loadSettings();std::shared_ptr<Dictionary> dict=std::make_shared<Dictionary>();bool dictOK=true;
    ui::Panel panel;ui::Preferences prefs;std::jthread worker;std::mutex lock;std::optional<std::pair<GUID,Result>> result;
    std::optional<std::pair<HWND,Message>> inbox;GUID ticket{},challenge{};Kind mode{};RECT anchor{};std::vector<std::wstring> values;std::wstring answer;ULONGLONG until=0;UINT taskbar=RegisterWindowMessageW(L"TaskbarCreated");bool registered[3]{};bool closing=false;
    App():panel([this](int i){if(i==-2)reset();else apply(i);}),prefs([this](const Settings& v,const Dictionary& d,bool dirty){return save(v,d,dirty);},[this](const Settings& st,RECT r){reset();panel.show({L"L I N G U A   /   С Т Е К Л О",L"Свет меняется вслед за указателем.",{},false},st,r);watch(8000);}){}
    const wchar_t* route() const{return s.engine==Engine::ollama?L"Ollama":s.engine==Engine::libre?L"LibreTranslate":L"Словарь";}
    std::wstring title()const{std::wstring a=codes[size_t(s.source)];a+=L"  →  ";a+=codes[size_t(s.target)];CharUpperBuffW(a.data(),DWORD(a.size()));a+=L"    /    ";a+=route();return a;}
    void watch(DWORD ms){until=GetTickCount64()+ms;SetTimer(h,1,250,nullptr);}
    void reset(){worker.request_stop();if(worker.joinable())worker.join();{std::lock_guard g(lock);result.reset();}ticket={};challenge={};captureWindow=nullptr;origin=nullptr;values.clear();answer.clear();panel.hide();if(h)KillTimer(h,1);}
    void note(std::wstring text){reset();POINT p{};GetCursorPos(&p);panel.show({L"L I N G U A",std::move(text),{},false},s,{p.x,p.y,p.x,p.y});watch(8000);}
    void keysOff(){for(int i=0;i<3;i++)if(registered[i]){UnregisterHotKey(h,10+i);registered[i]=false;}}
    bool keys(const Settings& v){Key k[]{v.translate,v.live,v.t9};bool ok=true;for(int i=0;i<3;i++){if(!i&&!(v.flags&Manual))continue;registered[i]=RegisterHotKey(h,10+i,k[i].mods|MOD_NOREPEAT,k[i].vk)!=FALSE;ok&=registered[i];}return ok;}
    void broadcast(){HWND t=nullptr;while((t=FindWindowExW(HWND_MESSAGE,t,bridge::tipClass,nullptr)))PostMessageW(t,bridge::reload,0,0);}
    std::wstring save(const Settings& v,const Dictionary& d,bool dirty){if(!valid(v))return L"Проверьте разные языки, модель, порты и три неповторяющихся сочетания.";if(dirty&&!dictOK)return L"Существующий словарь не прочитан. Проверьте файл dictionary.tsv перед записью.";
        keysOff();if(!keys(v)){keysOff();keys(s);return L"Одно из сочетаний уже занято Windows или другой программой.";}
        if(!saveSettings(v)){keysOff();keys(s);return L"Не удалось записать настройки.";}
        if(dirty&&!d.save(dictionaryPath())){saveSettings(s);keysOff();keys(s);return L"Не удалось сохранить словарь. Проверьте доступ к LocalAppData.";}
        reset();s=v;if(dirty)dict=std::make_shared<Dictionary>(d);broadcast();return {};}
    void toggle(DWORD flag){auto v=s;v.flags^=flag;auto err=save(v,*dict,false);if(!err.empty()){note(err);return;}std::wstring label=flag==Live?L"Live":L"T9";label+=(s.flags&flag)?L" включён":L" выключен";note(label);}
    bool current()const{return origin&&bridge::focusedTip()==origin;}
    void apply(int index){if(!current()){reset();return;}std::wstring txt;if(mode==Kind::suggestions){if(index<0||size_t(index)>=values.size())return;txt=values[index]+L" ";}else txt=answer;if(txt.empty())return;Message m{{1,Kind::replace,ticket},std::move(txt),{}};if(!bridge::send(h,origin,m)){note(L"Диапазон уже изменён. Повторите операцию.");return;}values.clear();answer.clear();panel.hide();watch(2000);}
    void capture(){if(!(s.flags&Manual))return;if(current()&&mode==Kind::selection&&!answer.empty()){apply(0);return;}reset();captureWindow=bridge::focusedTip();if(!captureWindow){note(L"Выберите профиль Lingua через Win+Пробел и выделите текст в редакторе с поддержкой TSF.");return;}if(FAILED(CoCreateGuid(&challenge))||!bridge::send(h,captureWindow,{{1,Kind::capture,challenge},{},{}})){note(L"Редактор не предоставил активный контекст ввода.");return;}watch(2200);}
    bool receive(HWND from,Message m){auto op=m.h.kind;
        if(op==Kind::revoke||op==Kind::applied||op==Kind::denied){if(!((from==origin&&m.h.ticket==ticket)||(from==captureWindow&&m.h.ticket==challenge)))return false;}
        else{if(from!=bridge::focusedTip()||m.h.ticket==GUID_NULL)return false;if(op==Kind::selection){GUID proof{};if(!(s.flags&Manual)||from!=captureWindow||m.previous.size()!=38||FAILED(CLSIDFromString(m.previous.c_str(),&proof))||proof!=challenge)return false;m.previous.clear();}
            else if(op==Kind::live){if(!(s.flags&Live))return false;}else if(op==Kind::suggestions){if(!(s.flags&T9)||m.text.size()>48)return false;}else return false;}
        inbox=std::make_pair(from,std::move(m));PostMessageW(h,incoming,0,0);return true;}
    void process(){if(!inbox)return;auto [from,m]=std::move(*inbox);inbox.reset();auto op=m.h.kind;if(op==Kind::denied){note(L"Нет доступного выделения либо поле защищено или изменилось.");return;}if(op==Kind::revoke||op==Kind::applied){reset();return;}reset();if(from!=bridge::focusedTip())return;origin=from;ticket=m.h.ticket;mode=op;anchor=m.h.anchor;
        if(op==Kind::suggestions){values=suggest(s.source,{m.previous,m.text},s.flags,*dict);if(values.empty()){reset();return;}panel.show({L"Lingua · T9",{},values,false},s,anchor);watch(12000);return;}
        if(op==Kind::selection)panel.show({title(),L"Перевод…",{},false},s,anchor);watch(50000);
        worker=std::jthread([this,id=ticket,v=s,d=dict,text=std::move(m.text)](std::stop_token stop){auto r=translate(v,*d,text,stop);if(stop.stop_requested())return;{std::lock_guard g(lock);result.emplace(id,std::move(r));}PostMessageW(h,finished,0,0);});}
    void done(){std::optional<std::pair<GUID,Result>> r;{std::lock_guard g(lock);r=std::move(result);result.reset();}if(!r||ticket!=r->first)return;if(!current()){reset();return;}auto& v=r->second;if(v.error!=Error::none){std::wstring msg=describe(v.error);if(v.status)msg+=L" (HTTP "+std::to_wstring(v.status)+L")";panel.show({title(),std::move(msg),{},false},s,anchor);watch(6500);return;}answer=std::move(v.text);if(mode==Kind::live)apply(0);else{panel.show({title(),answer,{},true},s,anchor);watch(45000);}}
    void tray(bool add){NOTIFYICONDATAW n{};n.cbSize=sizeof n;n.hWnd=owner;n.uID=1;n.uCallbackMessage=trayClick;n.uFlags=NIF_TIP|NIF_ICON|NIF_MESSAGE;n.hIcon=LoadIconW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(1));wcscpy_s(n.szTip,L"Lingua · перевод и ввод");Shell_NotifyIconW(add?NIM_ADD:NIM_DELETE,&n);}
    void menu(){HMENU m=CreatePopupMenu();AppendMenuW(m,MF_STRING,1,L"Настройки…");AppendMenuW(m,MF_STRING|(s.flags&Live?MF_CHECKED:0),2,L"Live Translation");AppendMenuW(m,MF_STRING|(s.flags&T9?MF_CHECKED:0),3,L"Контекстный T9");AppendMenuW(m,MF_SEPARATOR,0,nullptr);AppendMenuW(m,MF_STRING,4,L"Выход");POINT p;GetCursorPos(&p);SetForegroundWindow(owner);auto id=TrackPopupMenu(m,TPM_RETURNCMD|TPM_RIGHTBUTTON,p.x,p.y,0,owner,nullptr);DestroyMenu(m);if(id==1)show();else if(id==2)toggle(Live);else if(id==3)toggle(T9);else if(id==4)PostMessageW(h,WM_CLOSE,0,0);}
    void show(){reset();prefs.show(s,*dict);}
    static LRESULT CALLBACK proc(HWND window,UINT m,WPARAM w,LPARAM l){auto* a=reinterpret_cast<App*>(GetWindowLongPtrW(window,GWLP_USERDATA));if(m==WM_NCCREATE){a=static_cast<App*>(reinterpret_cast<CREATESTRUCTW*>(l)->lpCreateParams);SetWindowLongPtrW(window,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(a));}if(!a)return DefWindowProcW(window,m,w,l);if(m==a->taskbar&&window==a->owner){a->tray(true);return 0;}
        switch(m){case WM_COPYDATA:{if(window!=a->h||a->closing)return 0;auto decoded=bridge::decode(reinterpret_cast<COPYDATASTRUCT*>(l));return decoded&&a->receive(reinterpret_cast<HWND>(w),std::move(*decoded));}
        case incoming:a->process();return 0;case finished:a->done();return 0;case WM_HOTKEY:if(w==10)a->capture();else if(w==11)a->toggle(Live);else if(w==12)a->toggle(T9);return 0;
        case WM_TIMER:if(w==1){if(a->origin&&!a->current())a->reset();else if(GetTickCount64()>=a->until){if(a->captureWindow)a->note(L"Редактор не ответил на запрос выделения.");else a->reset();}}return 0;
        case trayClick:if(l==WM_LBUTTONUP)a->show();else if(l==WM_RBUTTONUP)a->menu();return 0;case openPrefs:a->show();return 0;
        case WM_QUERYENDSESSION:return TRUE;case WM_ENDSESSION:if(!w)return 0;[[fallthrough]];case WM_CLOSE:if(!a->closing){a->closing=true;a->reset();a->keysOff();a->tray(false);PostQuitMessage(0);}return 0;}
        return DefWindowProcW(window,m,w,l);}
    int run(bool trayOnly){WNDCLASSW c{};c.hInstance=GetModuleHandleW(nullptr);c.lpfnWndProc=proc;c.lpszClassName=bridge::shellClass;if(!RegisterClassW(&c))return 2;h=CreateWindowExW(0,c.lpszClassName,L"",0,0,0,0,0,HWND_MESSAGE,nullptr,c.hInstance,this);c.lpszClassName=L"Lingua.TrayOwner.1";RegisterClassW(&c);owner=CreateWindowExW(WS_EX_TOOLWINDOW,c.lpszClassName,L"Lingua",WS_POPUP,0,0,0,0,nullptr,nullptr,c.hInstance,this);if(!h||!owner)return 2;
        dictOK=dict->load(dictionaryPath());tray(true);bool keyOK=keys(s);if(!trayOnly)show();if(!keyOK)note(L"Горячая клавиша занята. Измените её в настройках Lingua.");else if(!dictOK)note(L"Пользовательский словарь не прочитан.");
        MSG msg;int rc;while((rc=GetMessageW(&msg,nullptr,0,0))>0){if(!prefs.hwnd()||!IsDialogMessageW(prefs.hwnd(),&msg)){TranslateMessage(&msg);DispatchMessageW(&msg);}}reset();keysOff();tray(false);DestroyWindow(owner);DestroyWindow(h);owner=h=nullptr;return rc<0?3:0;}
};}
}
int WINAPI wWinMain(HINSTANCE,HINSTANCE,PWSTR cmd,int){using namespace lingua;const auto arg=trim(cmd?cmd:L"");if(arg==L"--exit"){if(auto h=bridge::broker())PostMessageW(h,WM_CLOSE,0,0);return 0;}HANDLE instance=CreateMutexW(nullptr,FALSE,L"Local\\Lingua.Desktop.0A0C1217");if(!instance)return 2;if(GetLastError()==ERROR_ALREADY_EXISTS){if(auto h=bridge::broker())PostMessageW(h,openPrefs,0,0);CloseHandle(instance);return 0;}
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);INITCOMMONCONTROLSEX c{sizeof c,ICC_WIN95_CLASSES|ICC_HOTKEY_CLASS|ICC_BAR_CLASSES|ICC_TAB_CLASSES};InitCommonControlsEx(&c);auto co=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);int code=2;if(SUCCEEDED(co)){{App a;code=a.run(arg==L"--tray");}CoUninitialize();}CloseHandle(instance);return code;}
