#include "tip/tip.hpp"
#include <bit>
#include <cstdio>
using namespace lingua::tip;
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"FAIL %d: %s\n",__LINE__,#x);return 1;}}while(false)
int main(int argc,char** argv){
    CHECK(argc==2);CHECK(SUCCEEDED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED)));
    auto h=LoadLibraryW(lingua::wide(argv[1]).c_str());CHECK(h);
    auto factory=std::bit_cast<HRESULT(WINAPI*)(REFCLSID,REFIID,void**)>(GetProcAddress(h,"DllGetClassObject"));auto idle=std::bit_cast<HRESULT(WINAPI*)()>(GetProcAddress(h,"DllCanUnloadNow"));CHECK(factory&&idle&&idle()==S_OK);
    ComPtr<IClassFactory> f;CHECK(SUCCEEDED(factory(id,IID_PPV_ARGS(&f))));CHECK(idle()==S_FALSE);
    ComPtr<ITfThreadMgrEx> mgr;CHECK(SUCCEEDED(CoCreateInstance(CLSID_TF_ThreadMgr,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&mgr))));TfClientId client;CHECK(SUCCEEDED(mgr->ActivateEx(&client,TF_TMAE_NOACTIVATETIP)));
    for(int n=0;n<100;n++){ComPtr<ITfTextInputProcessor> tip;CHECK(SUCCEEDED(f->CreateInstance(nullptr,IID_PPV_ARGS(&tip))));CHECK(SUCCEEDED(tip->Activate(mgr.Get(),client)));ComPtr<ITfKeyEventSink> keys;CHECK(tip.As(&keys)==E_NOINTERFACE);CHECK(SUCCEEDED(tip->Deactivate()));}
    mgr->Deactivate();mgr.Reset();f.Reset();CHECK(idle()==S_OK);FreeLibrary(h);
    InputScope sensitive[]={IS_PASSWORD,IS_PRIVATE,IS_NUMERIC_PIN,IS_NUMERIC_PASSWORD,IS_ALPHANUMERIC_PIN,IS_LOGINNAME,IS_EMAIL_USERNAME};for(auto s:sensitive){InputScope mixed[]{IS_TEXT,s};CHECK(!allowedScopes(mixed,2));}InputScope text=IS_TEXT;CHECK(allowedScopes(&text,1));CHECK(!allowedScopes(nullptr,0));
    HWND edit=CreateWindowExW(0,L"EDIT",L"",WS_POPUP,0,0,80,40,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);CHECK(edit&&plainNative(edit));SendMessageW(edit,EM_SETPASSWORDCHAR,L'*',0);CHECK(!plainNative(edit));DestroyWindow(edit);
    CoUninitialize();std::puts("100 real TSF activate/deactivate cycles; no key sink; unload and scope gates OK");
}
