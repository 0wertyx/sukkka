#include "tip.hpp"
#include <richedit.h>
#include <richole.h>
#include <tom.h>
namespace lingua::tip {
bool allowedScopes(const InputScope* a,UINT n){if(!a||!n||n>32)return false;for(UINT i=0;i<n;i++)switch(a[i]){case IS_DEFAULT:case IS_TEXT:case IS_CHAT:case IS_SEARCH:case IS_SEARCH_INCREMENTAL:case static_cast<InputScope>(68):break;default:return false;}return true;}
static bool native(HWND w){wchar_t cls[64]{};if(!GetClassNameW(w,cls,64))return false;return !_wcsicmp(cls,L"Edit")||!_wcsicmp(cls,L"RichEdit20W")||!_wcsicmp(cls,L"RICHEDIT50W")||!_wcsicmp(cls,L"RichEditD2DPT");}
bool plainNative(HWND w){return w&&native(w)&&IsWindowEnabled(w)&&!(GetWindowLongPtrW(w,GWL_STYLE)&ES_PASSWORD)&&SendMessageW(w,EM_GETPASSWORDCHAR,0,0)==0;}
static bool clearRichFormat(HWND hwnd,ITfRange* r){
    wchar_t cls[64]{};GetClassNameW(hwnd,cls,64);if(!native(hwnd)||!_wcsicmp(cls,L"Edit"))return true;
    ComPtr<ITfRangeACP> acp;LONG start=0,len=0;
    if(FAILED(r->QueryInterface(IID_PPV_ARGS(&acp)))||FAILED(acp->GetExtent(&start,&len))||start<0||len<0||start>LONG_MAX-len)return false;
    ComPtr<IRichEditOle> rich;ComPtr<ITextDocument> doc;ComPtr<ITextRange> span;ComPtr<ITextFont> font;
    constexpr IID textDocument={0x8cc497c0,0xa1df,0x11ce,{0x80,0x98,0,0xaa,0,0x47,0xbe,0x5d}};
    LONG hidden=1,guarded=1;
    return SendMessageW(hwnd,EM_GETOLEINTERFACE,0,reinterpret_cast<LPARAM>(rich.GetAddressOf()))&&rich&&
        SUCCEEDED(rich->QueryInterface(textDocument,reinterpret_cast<void**>(doc.GetAddressOf())))&&doc&&
        SUCCEEDED(doc->Range(start,start+len,&span))&&span&&SUCCEEDED(span->GetFont(&font))&&font&&
        SUCCEEDED(font->GetHidden(&hidden))&&hidden==tomFalse&&SUCCEEDED(font->GetProtected(&guarded))&&guarded==tomFalse;
}
static bool compartment(ITfCompartmentMgr* m,REFGUID id){ComPtr<ITfCompartment> c;if(FAILED(m->GetCompartment(id,&c))||!c)return false;VARIANT v{};auto hr=c->GetValue(&v);bool ok=SUCCEEDED(hr)&&(v.vt==VT_EMPTY||(v.vt==VT_I4&&!v.lVal));VariantClear(&v);return ok;}
bool permitted(ITfThreadMgr* tm,ITfContext* ctx,ITfRange* r,TfEditCookie ec,bool write){
    ComPtr<ITfThreadMgrEx> ex;DWORD mode=0;BOOL focus=FALSE;
    if(!tm||FAILED(tm->QueryInterface(IID_PPV_ARGS(&ex)))||FAILED(ex->GetActiveFlags(&mode))||(mode&(TF_TMF_SECUREMODE|TF_TMF_COMLESS|TF_TMF_CONSOLE|TF_TMF_UIELEMENTENABLEDONLY))||FAILED(tm->IsThreadFocus(&focus))||!focus)return false;
    ComPtr<ITfDocumentMgr> doc;ComPtr<ITfContext> active;if(FAILED(tm->GetFocus(&doc))||!doc||FAILED(doc->GetTop(&active))||ctx!=active.Get())return false;
    HWND hwnd=GetFocus();ComPtr<ITfContextView> view;HWND host=nullptr;if(!hwnd||!IsWindowEnabled(hwnd)||!bridge::foregroundThread(hwnd)||FAILED(ctx->GetActiveView(&view))||!view||FAILED(view->GetWnd(&host))||!host||(host!=hwnd&&!IsChild(host,hwnd)))return false;
    if((native(hwnd)&&!plainNative(hwnd))||!clearRichFormat(hwnd,r))return false;
    TF_STATUS status{};if(FAILED(ctx->GetStatus(&status))||(status.dwDynamicFlags&(TF_SD_LOADING|(write?TF_SD_READONLY:0)))||(status.dwStaticFlags&(TF_SS_TRANSITORY|TF_SS_DISJOINTSEL)))return false;
    ComPtr<ITfCompartmentMgr> cm;if(FAILED(ctx->QueryInterface(IID_PPV_ARGS(&cm)))||!compartment(cm.Get(),GUID_COMPARTMENT_KEYBOARD_DISABLED)||!compartment(cm.Get(),GUID_COMPARTMENT_EMPTYCONTEXT))return false;
    ComPtr<ITfContextComposition> cc;ComPtr<IEnumITfCompositionView> it;ComPtr<ITfCompositionView> item;ULONG got=0;
    if(FAILED(ctx->QueryInterface(IID_PPV_ARGS(&cc)))||FAILED(cc->EnumCompositions(&it))||!it||it->Next(1,&item,&got)!=S_FALSE||got)return false;
    // App-owned scope, queried on the entire range. Mixed/unsupported values are not proof of safety.
    ComPtr<ITfReadOnlyProperty> prop;if(FAILED(ctx->GetAppProperty(GUID_PROP_INPUTSCOPE,&prop))||!prop)return false;
    VARIANT value{};auto hr=prop->GetValue(ec,r,&value);bool ok=false;
    if(hr==S_OK&&value.vt==VT_UNKNOWN&&value.punkVal){ComPtr<ITfInputScope> scope;if(SUCCEEDED(value.punkVal->QueryInterface(IID_PPV_ARGS(&scope)))){InputScope* scopes=nullptr;UINT count=0;if(SUCCEEDED(scope->GetInputScopes(&scopes,&count)))ok=allowedScopes(scopes,count);CoTaskMemFree(scopes);}}
    else if(SUCCEEDED(hr)&&value.vt==VT_EMPTY&&plainNative(hwnd)){
        // An unannotated, unmasked stock Edit is the only fallback. Reject nonuniform runs.
        ComPtr<IEnumTfRanges> runs;ComPtr<ITfRange> run;ULONG n=0;
        ok=SUCCEEDED(prop->EnumRanges(ec,&runs,r))&&runs&&runs->Next(1,&run,&n)==S_FALSE&&!n;
    }
    VariantClear(&value);return ok;
}
}
