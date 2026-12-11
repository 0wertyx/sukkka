#include "tip.hpp"
#include <algorithm>
#include <new>
namespace lingua::tip {
using bridge::Kind;using bridge::Message;
namespace {
constexpr UINT flush=WM_APP+201,readSelection=WM_APP+202,writeReply=WM_APP+203,rebind=WM_APP+204;
enum class Task{manual,automatic,replace};
struct Service;
struct Edit final:ITfEditSession{
    ULONG refs=1;Service* s;uint64_t gen;Task task;
    Edit(Service*,uint64_t,Task);~Edit();
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID i,void** p) override{if(!p)return E_POINTER;*p=nullptr;if(i!=IID_IUnknown&&i!=IID_ITfEditSession)return E_NOINTERFACE;*p=static_cast<ITfEditSession*>(this);AddRef();return S_OK;}
    ULONG STDMETHODCALLTYPE AddRef() override{return ++refs;}ULONG STDMETHODCALLTYPE Release() override{auto n=--refs;if(!n)delete this;return n;}
    HRESULT STDMETHODCALLTYPE DoEditSession(TfEditCookie ec) override;
};
struct Service final:ITfTextInputProcessor,ITfThreadMgrEventSink,ITfTextEditSink,ITfThreadFocusSink{
    ULONG refs=1;ComPtr<ITfThreadMgr> tm;ComPtr<ITfContext> ctx;TfClientId client=0;
    DWORD mgrCookie=TF_INVALID_COOKIE,focusCookie=TF_INVALID_COOKIE,editCookie=TF_INVALID_COOKIE;
    HWND window=nullptr,peer=nullptr,boundFocus=nullptr;DWORD flags=0;uint64_t generation=0;bool ownEdit=false;
    ComPtr<ITfRange> range,selection;GUID ticket{},captureId{};Kind kind{};std::wstring original,replacement;
    std::optional<Message> outbound,revoked;
    Service(){++objects;}~Service(){--objects;}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID i,void** p) override{if(!p)return E_POINTER;*p=nullptr;if(i==IID_IUnknown||i==IID_ITfTextInputProcessor)*p=static_cast<ITfTextInputProcessor*>(this);else if(i==IID_ITfThreadMgrEventSink)*p=static_cast<ITfThreadMgrEventSink*>(this);else if(i==IID_ITfTextEditSink)*p=static_cast<ITfTextEditSink*>(this);else if(i==IID_ITfThreadFocusSink)*p=static_cast<ITfThreadFocusSink*>(this);else return E_NOINTERFACE;AddRef();return S_OK;}
    ULONG STDMETHODCALLTYPE AddRef() override{return ++refs;}ULONG STDMETHODCALLTYPE Release() override{auto n=--refs;if(!n)delete this;return n;}
    static HRESULT advise(IUnknown* obj,REFIID iid,IUnknown* sink,DWORD& cookie){ComPtr<ITfSource> s;auto hr=obj->QueryInterface(IID_PPV_ARGS(&s));return SUCCEEDED(hr)?s->AdviseSink(iid,sink,&cookie):hr;}
    static void unadvise(IUnknown* obj,DWORD& c){if(obj&&c!=TF_INVALID_COOKIE){ComPtr<ITfSource> s;if(SUCCEEDED(obj->QueryInterface(IID_PPV_ARGS(&s))))s->UnadviseSink(c);c=TF_INVALID_COOKIE;}}
    void invalidate(){++generation;if(window){KillTimer(window,1);KillTimer(window,2);}if(range&&peer){revoked=Message{{1,Kind::revoke,ticket},{},{}};if(window)PostMessageW(window,flush,0,0);}range.Reset();selection.Reset();ticket={};captureId={};original.clear();replacement.clear();outbound.reset();boundFocus=nullptr;}
    void bind(){invalidate();unadvise(ctx.Get(),editCookie);ctx.Reset();if(!tm)return;ComPtr<ITfDocumentMgr> d;if(SUCCEEDED(tm->GetFocus(&d))&&d&&SUCCEEDED(d->GetTop(&ctx))&&ctx){if(FAILED(advise(ctx.Get(),IID_ITfTextEditSink,static_cast<ITfTextEditSink*>(this),editCookie)))ctx.Reset();}}
    bool connect(){auto h=bridge::broker();if(!bridge::trustedBroker(h,module)){peer=nullptr;return false;}peer=h;return true;}
    void emit(Kind op,const GUID& g){outbound=Message{{1,op,g},{},{}};if(window)PostMessageW(window,flush,0,0);}
    static LRESULT CALLBACK proc(HWND h,UINT m,WPARAM w,LPARAM l){Service* s=reinterpret_cast<Service*>(GetWindowLongPtrW(h,GWLP_USERDATA));if(m==WM_NCCREATE){s=static_cast<Service*>(reinterpret_cast<CREATESTRUCTW*>(l)->lpCreateParams);SetWindowLongPtrW(h,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(s));}if(!s)return DefWindowProcW(h,m,w,l);
        switch(m){case WM_COPYDATA:{auto from=reinterpret_cast<HWND>(w);if(!bridge::foregroundThread(h)||!bridge::trustedBroker(from,module))return 0;auto msg=bridge::decode(reinterpret_cast<COPYDATASTRUCT*>(l));if(!msg)return 0;
            if(msg->h.kind==Kind::capture&&(s->flags&Manual)&&s->ctx){s->invalidate();s->peer=from;s->captureId=msg->h.ticket;PostMessageW(h,readSelection,0,0);return 1;}
            if(msg->h.kind==Kind::replace&&s->range&&s->ticket==msg->h.ticket&&!msg->text.empty()&&s->replacement.empty()){s->replacement=std::move(msg->text);PostMessageW(h,writeReply,0,0);return 1;}return 0;}
        case bridge::reload:s->flags=loadSettings().flags;s->invalidate();return 0;
        case rebind:s->bind();return 0;
        case readSelection:if(s->captureId!=GUID_NULL)s->request(Task::manual);return 0;
        case writeReply:if(s->range&&!s->replacement.empty())s->request(Task::replace);return 0;
        case WM_TIMER:KillTimer(h,w);if(w==1&&(s->flags&(Live|T9))&&s->connect())s->request(Task::automatic);else if(w==2)s->invalidate();return 0;
        case flush:{auto r=std::move(s->revoked),o=std::move(s->outbound);s->outbound.reset();s->revoked.reset();if((r||o)&&s->connect()){if(r)bridge::send(h,s->peer,*r);if(o)bridge::send(h,s->peer,*o);}return 0;}
        }return DefWindowProcW(h,m,w,l);}
    HRESULT STDMETHODCALLTYPE Activate(ITfThreadMgr* manager,TfClientId id) override{if(!manager||tm)return E_UNEXPECTED;tm=manager;client=id;flags=loadSettings().flags;
        WNDCLASSW c{};c.lpfnWndProc=proc;c.hInstance=module;c.lpszClassName=bridge::tipClass;if(!RegisterClassW(&c)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS){tm.Reset();return E_FAIL;}
        window=CreateWindowExW(0,c.lpszClassName,L"",0,0,0,0,0,HWND_MESSAGE,nullptr,module,this);
        if(!window||FAILED(advise(manager,IID_ITfThreadMgrEventSink,static_cast<ITfThreadMgrEventSink*>(this),mgrCookie))||FAILED(advise(manager,IID_ITfThreadFocusSink,static_cast<ITfThreadFocusSink*>(this),focusCookie))){Deactivate();return E_FAIL;}bind();return S_OK;}
    HRESULT STDMETHODCALLTYPE Deactivate() override{invalidate();unadvise(ctx.Get(),editCookie);ctx.Reset();unadvise(tm.Get(),focusCookie);unadvise(tm.Get(),mgrCookie);tm.Reset();if(window){if(revoked&&connect())bridge::send(window,peer,*revoked);revoked.reset();DestroyWindow(window);window=nullptr;UnregisterClassW(bridge::tipClass,module);}peer=nullptr;return S_OK;}
    HRESULT STDMETHODCALLTYPE OnInitDocumentMgr(ITfDocumentMgr*) override{return S_OK;}HRESULT STDMETHODCALLTYPE OnUninitDocumentMgr(ITfDocumentMgr*) override{return S_OK;}
    HRESULT STDMETHODCALLTYPE OnSetFocus(ITfDocumentMgr*,ITfDocumentMgr*) override{bind();return S_OK;}
    HRESULT STDMETHODCALLTYPE OnPushContext(ITfContext*) override{invalidate();PostMessageW(window,rebind,0,0);return S_OK;}
    HRESULT STDMETHODCALLTYPE OnPopContext(ITfContext*) override{invalidate();PostMessageW(window,rebind,0,0);return S_OK;}
    HRESULT STDMETHODCALLTYPE OnSetThreadFocus() override{bind();return S_OK;}HRESULT STDMETHODCALLTYPE OnKillThreadFocus() override{invalidate();return S_OK;}
    HRESULT STDMETHODCALLTYPE OnEndEdit(ITfContext* c,TfEditCookie ec,ITfEditRecord* record) override{
        if(c!=ctx.Get())return S_OK;invalidate();if(ownEdit){ownEdit=false;return S_OK;}if(!(flags&(Live|T9))||!record||!window||!bridge::foregroundThread(window))return S_OK;
        ComPtr<IEnumTfRanges> en;ComPtr<ITfRange> changed;ULONG n=0;TF_SELECTION sel{};if(FAILED(record->GetTextAndPropertyUpdates(TF_GTP_INCL_TEXT,nullptr,0,&en))||!en||en->Next(1,&changed,&n)!=S_OK||!changed)return S_OK;
        if(SUCCEEDED(c->GetSelection(ec,TF_DEFAULT_SELECTION,1,&sel,&n))&&n==1&&sel.range){ComPtr<ITfRange> hold;hold.Attach(sel.range);LONG a=1,b=-1;if(!sel.style.fInterimChar&&SUCCEEDED(changed->CompareStart(ec,sel.range,TF_ANCHOR_END,&a))&&SUCCEEDED(changed->CompareEnd(ec,sel.range,TF_ANCHOR_END,&b))&&a<=0&&b>=0)SetTimer(window,1,190,nullptr);}return S_OK;}
    void request(Task t){if(!ctx)return;auto* e=new(std::nothrow) Edit(this,generation,t);if(!e)return;HRESULT reply=E_FAIL;auto hr=ctx->RequestEditSession(client,e,TF_ES_ASYNC|(t==Task::replace?TF_ES_READWRITE:TF_ES_READ),&reply);e->Release();if((FAILED(hr)||FAILED(reply))&&t!=Task::automatic)emit(Kind::denied,t==Task::manual?captureId:ticket);}
    bool enabled()const{return (flags&(kind==Kind::live?Live:kind==Kind::suggestions?T9:Manual))!=0;}
    bool perform(TfEditCookie ec,Task task){
        if(!ctx||!tm||!window||!bridge::foregroundThread(window))return false;
        TF_SELECTION sel{};ULONG n=0;if(FAILED(ctx->GetSelection(ec,TF_DEFAULT_SELECTION,1,&sel,&n))||n!=1||!sel.range)return false;ComPtr<ITfRange> cur;cur.Attach(sel.range);
        if(sel.style.fInterimChar||!permitted(tm.Get(),ctx.Get(),cur.Get(),ec,task!=Task::manual))return false;
        if(task==Task::replace){BOOL a=FALSE,b=FALSE;if(!range||!selection||!enabled()||GetFocus()!=boundFocus||replacement.empty()||FAILED(cur->IsEqualStart(ec,selection.Get(),TF_ANCHOR_START,&a))||!a||FAILED(cur->IsEqualEnd(ec,selection.Get(),TF_ANCHOR_END,&b))||!b||!permitted(tm.Get(),ctx.Get(),range.Get(),ec,true))return false;
            std::vector<wchar_t> text(original.size()+1);ULONG got=0;if(FAILED(range->GetText(ec,0,text.data(),ULONG(text.size()),&got))||std::wstring_view(text.data(),got)!=original)return false;
            if(FAILED(range->SetText(ec,0,replacement.data(),LONG(replacement.size()))))return false;
            ownEdit=true;if(SUCCEEDED(range->Collapse(ec,TF_ANCHOR_END))){TF_SELECTION end{range.Get(),{TF_AE_NONE,FALSE}};ctx->SetSelection(ec,1,&end);}auto done=ticket;range.Reset();invalidate();emit(Kind::applied,done);return true;
        }
        BOOL empty=FALSE;if(FAILED(cur->IsEmpty(ec,&empty))||(task==Task::manual?empty:!empty))return false;
        ComPtr<ITfRange> r;if(FAILED(cur->Clone(&r)))return false;std::wstring prev,text;Kind op=Kind::selection;LONG shifted=0;
        if(task==Task::automatic&&FAILED(r->ShiftStart(ec,-LONG(maxContext),&shifted,nullptr)))return false;
        if(!permitted(tm.Get(),ctx.Get(),r.Get(),ec,task!=Task::manual))return false;
        const ULONG limit=task==Task::manual?ULONG(maxText):ULONG(maxContext);std::vector<wchar_t> buf(limit+1);ULONG got=0;if(FAILED(r->GetText(ec,0,buf.data(),limit+1,&got))||!got||got>limit)return false;text.assign(buf.data(),got);if(text.find(L'\0')!=text.npos||text.find(wchar_t(0xfffc))!=text.npos)return false;
        if(task==Task::automatic){size_t span=(flags&Live)?liveSpan(text,shifted==-LONG(maxContext)):0;if(span){op=Kind::live;text.erase(0,text.size()-span);}else{if(!(flags&T9))return false;auto words=tail(text);if(words.previous.size()>64||words.prefix.size()>48||(words.previous.empty()&&words.prefix.empty()))return false;op=Kind::suggestions;prev=std::move(words.previous);text=std::move(words.prefix);span=text.size();}
            if(FAILED(cur->Clone(r.ReleaseAndGetAddressOf())))return false;LONG moved=0;if(span&&(FAILED(r->ShiftStart(ec,-LONG(span),&moved,nullptr))||moved!=-LONG(span)))return false;}
        RECT anchor{};BOOL clipped=FALSE;ComPtr<ITfContextView> view;if(FAILED(ctx->GetActiveView(&view))||!view||FAILED(view->GetTextExt(ec,cur.Get(),&anchor,&clipped))||clipped)return false;
        GUID id{};if(FAILED(CoCreateGuid(&id)))return false;
        // A fresh replace capability is never supplied by a caller. Capture echoes the shell challenge separately.
        range=std::move(r);selection=cur;ticket=id;kind=op;original=text;boundFocus=GetFocus();if(task==Task::manual){wchar_t g[40]{};StringFromGUID2(captureId,g,40);prev=g;}
        outbound=Message{{1,op,id,anchor},std::move(text),std::move(prev)};PostMessageW(window,flush,0,0);SetTimer(window,2,60000,nullptr);return true;
    }
};
Edit::Edit(Service* p,uint64_t g,Task t):s(p),gen(g),task(t){s->AddRef();}Edit::~Edit(){s->Release();}
HRESULT Edit::DoEditSession(TfEditCookie ec){if(gen!=s->generation)return S_FALSE;if(s->perform(ec,task))return S_OK;if(task!=Task::automatic){auto g=task==Task::manual?s->captureId:s->ticket;s->invalidate();s->emit(Kind::denied,g);}return S_FALSE;}
}
HRESULT create(REFIID i,void** p){auto* s=new(std::nothrow) Service;if(!s)return E_OUTOFMEMORY;auto hr=s->QueryInterface(i,p);s->Release();return hr;}
}
