// An isolated broker and a real RichEdit/TSF host, without registering a system TIP.
// Text is only ever set/read on the fixture's own control.
#include "tip/tip.hpp"
#include <richedit.h>
#include <bit>
#include <cstdio>
#include <functional>
using namespace lingua;using namespace lingua::tip;using bridge::Kind;
namespace {
std::optional<bridge::Message> last;HWND endpoint=nullptr;
LRESULT CALLBACK brokerProc(HWND h,UINT m,WPARAM w,LPARAM l){if(m==WM_COPYDATA){auto p=bridge::decode(reinterpret_cast<COPYDATASTRUCT*>(l));if(!p)return 0;last=std::move(p);endpoint=reinterpret_cast<HWND>(w);return 1;}return DefWindowProcW(h,m,w,l);}
bool wait(const std::function<bool()>& test,int ms=1800){auto until=GetTickCount64()+ms;do{MSG msg;while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){TranslateMessage(&msg);DispatchMessageW(&msg);}if(test())return true;MsgWaitForMultipleObjects(0,nullptr,FALSE,10,QS_ALLINPUT);}while(GetTickCount64()<until);return test();}
std::wstring contents(HWND e){wchar_t out[128]{};GetWindowTextW(e,out,128);return out;}
bool got(Kind k){return wait([&]{return last&&last->h.kind==k;});}
// Metadata only, for diagnosing provider differences in this synthetic fixture.
struct Probe:ITfEditSession {
    ITfContext* c;ITfThreadMgr* tm;Probe(ITfContext* cx,ITfThreadMgr* m):c(cx),tm(m){}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID i,void** p)override{*p=nullptr;if(i!=IID_IUnknown&&i!=IID_ITfEditSession)return E_NOINTERFACE;*p=this;return S_OK;}
    ULONG STDMETHODCALLTYPE AddRef()override{return 2;}ULONG STDMETHODCALLTYPE Release()override{return 1;}
    HRESULT STDMETHODCALLTYPE DoEditSession(TfEditCookie ec)override{TF_SELECTION s{};ULONG n=0;auto hr=c->GetSelection(ec,TF_DEFAULT_SELECTION,1,&s,&n);std::printf("probe select=%lx count=%lu interim=%d\n",hr,n,s.style.fInterimChar);if(!s.range)return S_OK;ComPtr<ITfRange> r;r.Attach(s.range);TF_STATUS st{};c->GetStatus(&st);BOOL focus=FALSE;tm->IsThreadFocus(&focus);ComPtr<ITfContextView> v;HWND win=nullptr;c->GetActiveView(&v);RECT bounds{};BOOL clip=FALSE;HRESULT extent=E_FAIL;if(v){v->GetWnd(&win);extent=v->GetTextExt(ec,r.Get(),&bounds,&clip);}ComPtr<ITfReadOnlyProperty> prop;auto propHR=c->GetAppProperty(GUID_PROP_INPUTSCOPE,&prop);VARIANT val{};HRESULT valueHR=E_FAIL,enumHR=E_FAIL,nextHR=E_FAIL;if(prop){valueHR=prop->GetValue(ec,r.Get(),&val);ComPtr<IEnumTfRanges> it;enumHR=prop->EnumRanges(ec,&it,r.Get());ComPtr<ITfRange> one;if(it)nextHR=it->Next(1,&one,&n);}std::printf("focus=%d viewMatch=%d native=%d state=%lx/%lx extent=%lx clipped=%d scope=%lx/%lx vt=%u enum=%lx/%lx permitted=%d\n",focus,win==GetFocus(),plainNative(GetFocus()),st.dwDynamicFlags,st.dwStaticFlags,extent,clip,propHR,valueHR,val.vt,enumHR,nextHR,permitted(tm,c,r.Get(),ec,false));VariantClear(&val);return S_OK;}
};
struct Sandbox{
    std::wstring key=L"Software\\Lingua.Test."+std::to_wstring(GetCurrentProcessId());HKEY k=nullptr;bool redirected=false;
    bool start(){if(RegCreateKeyExW(HKEY_CURRENT_USER,key.c_str(),0,nullptr,REG_OPTION_NON_VOLATILE,KEY_ALL_ACCESS,nullptr,&k,nullptr)!=ERROR_SUCCESS)return false;redirected=RegOverridePredefKey(HKEY_CURRENT_USER,k)==ERROR_SUCCESS;return redirected;}
    void restore(){if(redirected){RegOverridePredefKey(HKEY_CURRENT_USER,nullptr);redirected=false;}if(k){RegCloseKey(k);k=nullptr;RegDeleteTreeW(HKEY_CURRENT_USER,key.c_str());}}~Sandbox(){restore();}
};}
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"RichEdit FAIL %d: %s; last protocol kind %d\n",__LINE__,#x,last?int(last->h.kind):0);return 1;}}while(false)
int main(){if(bridge::broker()){std::puts("SKIP: another Lingua broker owns this desktop");return 77;}
    CHECK(SUCCEEDED(OleInitialize(nullptr)));auto inst=GetModuleHandleW(nullptr);ComPtr<ITfThreadMgr> mgr;CHECK(SUCCEEDED(CoCreateInstance(CLSID_TF_ThreadMgr,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&mgr))));TfClientId client;CHECK(SUCCEEDED(mgr->Activate(&client)));
    WNDCLASSW c{};c.lpszClassName=bridge::shellClass;c.lpfnWndProc=brokerProc;c.hInstance=inst;CHECK(RegisterClassW(&c));auto shell=CreateWindowExW(0,c.lpszClassName,L"",0,0,0,0,0,HWND_MESSAGE,nullptr,inst,nullptr);CHECK(shell);
    auto rich=LoadLibraryW(L"msftedit.dll");CHECK(rich);HWND frame=CreateWindowExW(WS_EX_TOOLWINDOW,L"STATIC",L"Lingua · integration test",WS_OVERLAPPEDWINDOW|WS_VISIBLE,100,100,390,150,nullptr,nullptr,inst,nullptr);auto edit=CreateWindowExW(0,MSFTEDIT_CLASS,L"",WS_CHILD|WS_VISIBLE|ES_MULTILINE,0,0,340,80,frame,nullptr,inst,nullptr);CHECK(frame&&edit);
    SendMessageW(edit,EM_SETEDITSTYLE,SES_USECTF,SES_USECTF);auto old=GetForegroundWindow();auto fg=GetWindowThreadProcessId(old,nullptr);BOOL joined=fg&&fg!=GetCurrentThreadId()&&AttachThreadInput(GetCurrentThreadId(),fg,TRUE);SetForegroundWindow(frame);SetActiveWindow(frame);SetFocus(edit);if(joined)AttachThreadInput(GetCurrentThreadId(),fg,FALSE);if(!wait([&]{return GetForegroundWindow()==frame&&GetFocus()==edit;})){std::printf("SKIP: foreground=%d local focus=%d shared desktop=%d\n",GetForegroundWindow()==frame,GetFocus()==edit,int(joined));return 77;}
    ComPtr<ITfDocumentMgr> doc;ComPtr<ITfContext> ctx;CHECK(wait([&]{doc.Reset();ctx.Reset();return SUCCEEDED(mgr->GetFocus(&doc))&&doc&&SUCCEEDED(doc->GetTop(&ctx))&&ctx;}));
    auto path=modulePath();path.resize(path.find_last_of(L'\\')+1);path+=L"LinguaTip.dll";auto dll=LoadLibraryW(path.c_str());CHECK(dll);auto factory=std::bit_cast<HRESULT(WINAPI*)(REFCLSID,REFIID,void**)>(GetProcAddress(dll,"DllGetClassObject"));CHECK(factory);ComPtr<IClassFactory> f;CHECK(SUCCEEDED(factory(id,IID_PPV_ARGS(&f))));ComPtr<ITfTextInputProcessor> ts;CHECK(SUCCEEDED(f->CreateInstance(nullptr,IID_PPV_ARGS(&ts))));
    Sandbox sandbox;CHECK(sandbox.start());Settings s;s.flags|=T9|Live;CHECK(saveSettings(s));CHECK(SUCCEEDED(ts->Activate(mgr.Get(),client)));sandbox.restore();
    auto scope=std::bit_cast<HRESULT(WINAPI*)(HWND,InputScope)>(GetProcAddress(GetModuleHandleW(L"msctf.dll"),"SetInputScope"));CHECK(scope&&SUCCEEDED(scope(edit,IS_TEXT)));
    auto tip=bridge::focusedTip();CHECK(tip);auto capture=[&]{GUID g{};CoCreateGuid(&g);last.reset();return bridge::send(shell,tip,{{1,Kind::capture,g},{},{}});};
    SetWindowTextW(edit,L"A hello B");SendMessageW(edit,EM_SETSEL,2,7);wait([]{return false;},80);CHECK(capture());if(!got(Kind::selection)){Probe p(ctx.Get(),mgr.Get());HRESULT reply=E_FAIL;auto hr=ctx->RequestEditSession(client,&p,TF_ES_SYNC|TF_ES_READ,&reply);std::printf("probe request=%lx reply=%lx\n",hr,reply);CHECK(false);}CHECK(last->text==L"hello");GUID ticket=last->h.ticket;
    CHECK(bridge::send(shell,endpoint,{{1,Kind::replace,ticket},L"привет",{}}));CHECK(wait([&]{return contents(edit)==L"A привет B";}));
    SendMessageW(edit,EM_SETSEL,2,8);wait([]{return false;},80);CHECK(capture());CHECK(got(Kind::selection));ticket=last->h.ticket;SendMessageW(edit,EM_SETSEL,0,1);wait([]{return false;},80);bridge::send(shell,tip,{{1,Kind::replace,ticket},L"stale",{}});wait([]{return false;},80);CHECK(contents(edit)==L"A привет B");
    SendMessageW(edit,EM_SETPASSWORDCHAR,L'*',0);CHECK(capture());CHECK(got(Kind::denied));SendMessageW(edit,EM_SETPASSWORDCHAR,0,0);
    SetWindowTextW(edit,L"");SetFocus(edit);last.reset();for(auto ch:std::wstring(L"good mor"))SendMessageW(edit,WM_CHAR,ch,1);CHECK(got(Kind::suggestions));CHECK(last->text==L"mor"&&last->previous==L"good");CHECK(bridge::send(shell,tip,{{1,Kind::replace,last->h.ticket},L"morning ",{}}));CHECK(wait([&]{return contents(edit)==L"good morning ";}));
    SetWindowTextW(edit,L"");last.reset();for(auto ch:std::wstring(L"Hello!"))SendMessageW(edit,WM_CHAR,ch,1);CHECK(got(Kind::live));CHECK(last->text==L"Hello!");CHECK(bridge::send(shell,tip,{{1,Kind::replace,last->h.ticket},L"Привет!",{}}));CHECK(wait([&]{return contents(edit)==L"Привет!";}));
    ts->Deactivate();ts.Reset();f.Reset();ctx.Reset();doc.Reset();DestroyWindow(frame);DestroyWindow(shell);mgr->Deactivate();mgr.Reset();FreeLibrary(dll);OleUninitialize();std::puts("Real RichEdit: selection, replacement, stale rejection, password rejection, T9 and live ranges OK");}
