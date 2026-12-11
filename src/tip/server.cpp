#include "tip.hpp"
#include <new>
namespace lingua::tip {
HMODULE module=nullptr;std::atomic<long> objects{0};
class Factory final:public IClassFactory{
    std::atomic<ULONG> refs{1};public:Factory(){++objects;}~Factory(){--objects;}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID i,void** p)override{if(!p)return E_POINTER;*p=nullptr;if(i!=IID_IUnknown&&i!=IID_IClassFactory)return E_NOINTERFACE;*p=this;AddRef();return S_OK;}
    ULONG STDMETHODCALLTYPE AddRef()override{return ++refs;}ULONG STDMETHODCALLTYPE Release()override{auto n=--refs;if(!n)delete this;return n;}
    HRESULT STDMETHODCALLTYPE CreateInstance(IUnknown* outer,REFIID i,void** p)override{if(!p)return E_POINTER;*p=nullptr;return outer?CLASS_E_NOAGGREGATION:create(i,p);}
    HRESULT STDMETHODCALLTYPE LockServer(BOOL lock)override{if(lock)++objects;else --objects;return S_OK;}
};
// Registration is performed once per registry view by the installer, never on activation.
HRESULT registration(bool install){
    auto co=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);if(FAILED(co)&&co!=RPC_E_CHANGED_MODE)return co;
    struct Uninit{bool owned;~Uninit(){if(owned)CoUninitialize();}} guard{SUCCEEDED(co)};
    ComPtr<ITfInputProcessorProfiles> profiles;ComPtr<ITfCategoryMgr> cat;auto hr=CoCreateInstance(CLSID_TF_InputProcessorProfiles,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&profiles));if(FAILED(hr))return hr;
    hr=CoCreateInstance(CLSID_TF_CategoryMgr,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&cat));if(FAILED(hr))return hr;
    wchar_t g[40]{};StringFromGUID2(id,g,40);std::wstring root=L"Software\\Classes\\CLSID\\";root+=g;auto cls=root+L"\\InprocServer32";std::wstring path=modulePath(module);constexpr wchar_t label[]=L"Lingua";
    if(install){auto e=RegSetKeyValueW(HKEY_LOCAL_MACHINE,cls.c_str(),nullptr,REG_SZ,path.c_str(),DWORD((path.size()+1)*2));if(e)return HRESULT_FROM_WIN32(e);e=RegSetKeyValueW(HKEY_LOCAL_MACHINE,cls.c_str(),L"ThreadingModel",REG_SZ,L"Apartment",sizeof(L"Apartment"));hr=HRESULT_FROM_WIN32(e);
        if(SUCCEEDED(hr))hr=profiles->Register(id);if(SUCCEEDED(hr))hr=cat->RegisterCategory(id,GUID_TFCAT_TIP_KEYBOARD,id);
        for(auto lang:langs){if(FAILED(hr))break;hr=profiles->AddLanguageProfile(id,lang,profile,label,6,path.c_str(),ULONG(path.size()),0);if(SUCCEEDED(hr))hr=profiles->EnableLanguageProfileByDefault(id,lang,profile,TRUE);}
        if(SUCCEEDED(hr))return S_OK;
    }
    auto catResult=cat->UnregisterCategory(id,GUID_TFCAT_TIP_KEYBOARD,id);for(auto lang:langs)profiles->RemoveLanguageProfile(id,lang,profile);auto unregister=profiles->Unregister(id);auto e=RegDeleteTreeW(HKEY_LOCAL_MACHINE,root.c_str());
    if(install)return hr;
    if(e!=ERROR_SUCCESS&&e!=ERROR_FILE_NOT_FOUND&&e!=ERROR_PATH_NOT_FOUND)return HRESULT_FROM_WIN32(e);
    // Some TSF catalog entries are shared between WOW64 and native views. The second
    // unregister may report E_FAIL for an already removed item. Verify postconditions.
    if(FAILED(unregister)||FAILED(catResult)){
        HKEY probe=nullptr;auto pathKey=std::wstring(L"Software\\Microsoft\\CTF\\TIP\\")+g;
        auto exists=RegOpenKeyExW(HKEY_LOCAL_MACHINE,pathKey.c_str(),0,KEY_READ,&probe);
        if(probe)RegCloseKey(probe);
        if(exists!=ERROR_FILE_NOT_FOUND&&exists!=ERROR_PATH_NOT_FOUND)return FAILED(unregister)?unregister:catResult;
        ComPtr<IEnumGUID> items;auto q=cat->EnumItemsInCategory(GUID_TFCAT_TIP_KEYBOARD,&items);
        if(FAILED(q))return q;
        if(items){GUID item{};ULONG n=0;while((q=items->Next(1,&item,&n))==S_OK&&n){if(item==id)return E_FAIL;}if(FAILED(q))return q;}
    }
    return S_OK;
}
}
using namespace lingua::tip;
extern "C" BOOL WINAPI DllMain(HINSTANCE h,DWORD why,void*){if(why==DLL_PROCESS_ATTACH){module=h;DisableThreadLibraryCalls(h);}return TRUE;}
extern "C" HRESULT WINAPI DllGetClassObject(REFCLSID c,REFIID i,void** p){if(!p)return E_POINTER;*p=nullptr;if(c!=id)return CLASS_E_CLASSNOTAVAILABLE;auto* f=new(std::nothrow) Factory;if(!f)return E_OUTOFMEMORY;auto h=f->QueryInterface(i,p);f->Release();return h;}
extern "C" HRESULT WINAPI DllCanUnloadNow(){return objects.load()==0?S_OK:S_FALSE;}
extern "C" HRESULT WINAPI DllRegisterServer(){return registration(true);}extern "C" HRESULT WINAPI DllUnregisterServer(){return registration(false);}
