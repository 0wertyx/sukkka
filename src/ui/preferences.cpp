#include "preferences.hpp"
#include "tip/tip.hpp"
#include <commctrl.h>
#include <commdlg.h>
#include <uxtheme.h>
namespace lingua::ui {
namespace {
std::wstring text(HWND h,int id){auto e=GetDlgItem(h,id);std::wstring s(GetWindowTextLengthW(e)+1,0);s.resize(GetWindowTextW(e,s.data(),int(s.size())));return s;}
void combo(HWND h,int id,const auto& values,int index){for(auto v:values)SendDlgItemMessageW(h,id,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(v));SendDlgItemMessageW(h,id,CB_SETCURSEL,index,0);}
int selected(HWND h,int id){return int(SendDlgItemMessageW(h,id,CB_GETCURSEL,0,0));}
WORD packKey(Key k){return MAKEWORD(k.vk,((k.mods&MOD_CONTROL)?HOTKEYF_CONTROL:0)|((k.mods&MOD_SHIFT)?HOTKEYF_SHIFT:0)|((k.mods&MOD_ALT)?HOTKEYF_ALT:0));}
Key unpackKey(WORD v){int m=HIBYTE(v);return {DWORD(((m&HOTKEYF_CONTROL)?MOD_CONTROL:0)|((m&HOTKEYF_SHIFT)?MOD_SHIFT:0)|((m&HOTKEYF_ALT)?MOD_ALT:0)),LOBYTE(v)};}
}
struct Preferences::Impl{
    HWND h=nullptr,page[5]{};Settings s;Dictionary dict;bool dirty=false;HBRUSH bg=nullptr;COLORREF fg{},surface{};
    Save save;std::function<void(const Settings&,RECT)> preview;
    Impl(Save f,decltype(preview) p):save(std::move(f)),preview(std::move(p)){}~Impl(){if(h)DestroyWindow(h);if(bg)DeleteObject(bg);}
    void list(){auto p=page[4];SendDlgItemMessageW(p,240,LB_RESETCONTENT,0,0);for(auto& r:dict.rows){std::wstring line;for(auto& v:r){if(!line.empty())line+=L"    ·    ";line+=v.empty()?L"—":v;}SendDlgItemMessageW(p,240,LB_ADDSTRING,0,reinterpret_cast<LPARAM>(line.c_str()));}}
    void appearance(){if(bg)DeleteObject(bg);bool d=dark(s)&&!highContrast();surface=highContrast()?GetSysColor(COLOR_WINDOW):d?RGB(28,38,51):RGB(235,243,247);fg=highContrast()?GetSysColor(COLOR_WINDOWTEXT):d?RGB(238,247,252):RGB(19,43,59);bg=CreateSolidBrush(surface);backdrop(h,s);}
    void selectPage(int i){for(int j=0;j<5;j++)ShowWindow(page[j],i==j?SW_SHOW:SW_HIDE);}
    void place(){auto tab=GetDlgItem(h,110);RECT r{};GetClientRect(tab,&r);TabCtrl_AdjustRect(tab,FALSE,&r);MapWindowPoints(tab,h,reinterpret_cast<POINT*>(&r),2);for(auto p:page)if(p)SetWindowPos(p,HWND_TOP,r.left,r.top,r.right-r.left,r.bottom-r.top,SWP_NOACTIVATE);}
    void init(){appearance();const wchar_t* labels[]={L"Перевод",L"Ввод",L"Стекло",L"Клавиши",L"Словарь"};auto tab=GetDlgItem(h,110);for(int i=0;i<5;i++){TCITEMW t{};t.mask=TCIF_TEXT;t.pszText=const_cast<wchar_t*>(labels[i]);TabCtrl_InsertItem(tab,i,&t);page[i]=CreateDialogParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(101+i),h,child,reinterpret_cast<LPARAM>(this));}
        combo(page[0],201,names,int(s.source));combo(page[0],202,names,int(s.target));combo(page[0],203,std::array{L"Ollama",L"LibreTranslate",L"Локальный словарь"},int(s.engine));SetDlgItemTextW(page[0],204,s.model);SendDlgItemMessageW(page[0],204,EM_SETLIMITTEXT,95,0);SetDlgItemInt(page[0],205,s.ollamaPort,FALSE);SetDlgItemInt(page[0],206,s.librePort,FALSE);
        for(int i=0;i<6;i++)CheckDlgButton(page[1],211+i,(s.flags&(1u<<i))?BST_CHECKED:BST_UNCHECKED);
        combo(page[2],221,std::array{L"Системная",L"Светлая",L"Тёмная"},int(s.theme));for(int i=0;i<2;i++){auto pb=GetDlgItem(page[2],223+i);SendMessageW(pb,TBM_SETRANGE,TRUE,MAKELONG(i?0:35,100));SendMessageW(pb,TBM_SETPOS,TRUE,i?s.effects:s.opacity);}
        Key keys[]{s.translate,s.live,s.t9};for(int i=0;i<3;i++)SendDlgItemMessageW(page[3],231+i,HKM_SETHOTKEY,packKey(keys[i]),0);
        for(int i=0;i<4;i++)SendDlgItemMessageW(page[4],241+i,EM_SETLIMITTEXT,128,0);list();place();selectPage(0);auto ico=LoadIconW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(1));SendMessageW(h,WM_SETICON,ICON_SMALL,reinterpret_cast<LPARAM>(ico));SendMessageW(h,WM_SETICON,ICON_BIG,reinterpret_cast<LPARAM>(ico));}
    void read(){s.source=Lang(selected(page[0],201));s.target=Lang(selected(page[0],202));s.engine=Engine(selected(page[0],203));GetDlgItemTextW(page[0],204,s.model,96);s.ollamaPort=GetDlgItemInt(page[0],205,nullptr,FALSE);s.librePort=GetDlgItemInt(page[0],206,nullptr,FALSE);s.flags=0;for(int i=0;i<6;i++)if(IsDlgButtonChecked(page[1],211+i)==BST_CHECKED)s.flags|=1u<<i;s.theme=Theme(selected(page[2],221));s.opacity=DWORD(SendDlgItemMessageW(page[2],223,TBM_GETPOS,0,0));s.effects=DWORD(SendDlgItemMessageW(page[2],224,TBM_GETPOS,0,0));Key* keys[]{&s.translate,&s.live,&s.t9};for(int i=0;i<3;i++)*keys[i]=unpackKey(WORD(SendDlgItemMessageW(page[3],231+i,HKM_GETHOTKEY,0,0)));}
    INT_PTR colors(UINT m,WPARAM w){if(m==WM_CTLCOLORDLG)return reinterpret_cast<INT_PTR>(bg);if(m==WM_CTLCOLORSTATIC||m==WM_CTLCOLORBTN){auto dc=reinterpret_cast<HDC>(w);SetTextColor(dc,fg);SetBkColor(dc,surface);return reinterpret_cast<INT_PTR>(bg);}return FALSE;}
    void activate(){int lang=selected(page[0],201);if(lang<0||lang>3)return;Microsoft::WRL::ComPtr<ITfInputProcessorProfiles> ps;auto hr=CoCreateInstance(CLSID_TF_InputProcessorProfiles,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&ps));if(SUCCEEDED(hr))hr=ps->EnableLanguageProfile(tip::id,tip::langs[lang],tip::profile,TRUE);Microsoft::WRL::ComPtr<ITfInputProcessorProfileMgr> pm;if(SUCCEEDED(hr))hr=ps.As(&pm);if(SUCCEEDED(hr))hr=pm->ActivateProfile(TF_PROFILETYPE_INPUTPROCESSOR,tip::langs[lang],tip::id,tip::profile,nullptr,0x20000000 /* TF_IPPMF_FORSESSION */);MessageBoxW(h,SUCCEEDED(hr)?L"Профиль включён. Если в редакторе другая раскладка, выберите Lingua через Win+Пробел.":L"Windows не включила профиль. Установите Lingua и добавьте исходный язык в параметрах Windows.",L"Lingua · TSF",MB_OK|(SUCCEEDED(hr)?MB_ICONINFORMATION:MB_ICONWARNING));}
    static INT_PTR CALLBACK child(HWND h,UINT m,WPARAM w,LPARAM l){auto* p=reinterpret_cast<Impl*>(GetWindowLongPtrW(h,DWLP_USER));if(m==WM_INITDIALOG){SetWindowLongPtrW(h,DWLP_USER,l);return TRUE;}if(!p)return FALSE;if(m==WM_COMMAND&&HIWORD(w)==BN_CLICKED)switch(LOWORD(w)){case 217:p->activate();return TRUE;case 222:{static COLORREF custom[16]{};CHOOSECOLORW c{};c.lStructSize=sizeof c;c.hwndOwner=h;c.rgbResult=p->s.tint;c.lpCustColors=custom;c.Flags=CC_FULLOPEN|CC_RGBINIT;if(ChooseColorW(&c))p->s.tint=c.rgbResult;return TRUE;}
        case 225:{p->read();RECT r{};GetWindowRect(GetDlgItem(h,225),&r);p->preview(p->s,r);return TRUE;}
        case 245:{Row r;for(int i=0;i<4;i++)r[i]=text(h,241+i);if(p->dict.add(std::move(r))){p->dirty=true;p->list();for(int i=0;i<4;i++)SetDlgItemTextW(h,241+i,L"");}else MessageBoxW(h,L"Укажите новое слово хотя бы на одном языке (до 128 символов).",L"Словарь",MB_OK);return TRUE;}
        case 246:{auto n=SendDlgItemMessageW(h,240,LB_GETCURSEL,0,0);if(n>=0&&size_t(n)<p->dict.rows.size()){p->dict.rows.erase(p->dict.rows.begin()+n);p->dirty=true;p->list();}return TRUE;}}
        return p->colors(m,w);}
    static INT_PTR CALLBACK dialog(HWND h,UINT m,WPARAM w,LPARAM l){auto* p=reinterpret_cast<Impl*>(GetWindowLongPtrW(h,DWLP_USER));if(m==WM_INITDIALOG){p=reinterpret_cast<Impl*>(l);SetWindowLongPtrW(h,DWLP_USER,l);p->h=h;p->init();return TRUE;}if(!p)return FALSE;
        switch(m){case WM_COMMAND:if(LOWORD(w)==IDOK){p->read();auto err=p->save(p->s,p->dict,p->dirty);if(!err.empty()){MessageBoxW(h,err.c_str(),L"Настройки",MB_OK|MB_ICONWARNING);return TRUE;}DestroyWindow(h);return TRUE;}if(LOWORD(w)==IDCANCEL){DestroyWindow(h);return TRUE;}break;
        case WM_NOTIFY:{auto* nm=reinterpret_cast<NMHDR*>(l);if(nm->idFrom==110&&nm->code==TCN_SELCHANGE){p->selectPage(TabCtrl_GetCurSel(nm->hwndFrom));return TRUE;}break;}
        case WM_SIZE:p->place();break;case WM_SETTINGCHANGE:case WM_THEMECHANGED:p->appearance();InvalidateRect(h,nullptr,TRUE);break;case WM_CLOSE:DestroyWindow(h);return TRUE;case WM_NCDESTROY:p->h=nullptr;p->dict.rows.clear();return FALSE;}return p->colors(m,w);}
};
Preferences::Preferences(Save s,std::function<void(const Settings&,RECT)> v):p(std::make_unique<Impl>(std::move(s),std::move(v))){}Preferences::~Preferences()=default;
void Preferences::show(const Settings& s,const Dictionary& d){if(!p->h){p->s=s;p->dict=d;p->dirty=false;CreateDialogParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(100),nullptr,Impl::dialog,reinterpret_cast<LPARAM>(p.get()));}if(p->h){ShowWindow(p->h,SW_SHOWNORMAL);SetForegroundWindow(p->h);}}
HWND Preferences::hwnd()const{return p->h;}
}
