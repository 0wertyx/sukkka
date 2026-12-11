#include "glass.hpp"
#include <windowsx.h>
#include <commctrl.h>
#include <shellscalingapi.h>
#include <dwmapi.h>
#include <dcomp.h>
#include <d3d11.h>
#include <d2d1_1helper.h>
#include <d2d1effects.h>
#include <dwrite.h>
#include <wrl/client.h>
#include <algorithm>
#include <cmath>

namespace lingua::ui {
using Microsoft::WRL::ComPtr;
bool highContrast(){HIGHCONTRASTW h{};h.cbSize=sizeof h;return SystemParametersInfoW(SPI_GETHIGHCONTRAST,sizeof h,&h,0)&&(h.dwFlags&HCF_HIGHCONTRASTON);}
bool motion(){BOOL b=FALSE;return SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION,0,&b,0)&&b&&!highContrast();}
bool dark(const Settings& s){if(s.theme!=Theme::system)return s.theme==Theme::dark;DWORD value=1,n=sizeof value;RegGetValueW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",L"AppsUseLightTheme",RRF_RT_REG_DWORD,nullptr,&value,&n);return !value;}
void backdrop(HWND h,const Settings& s){BOOL d=dark(s);DwmSetWindowAttribute(h,DWMWA_USE_IMMERSIVE_DARK_MODE,&d,sizeof d);int corner=DWMWCP_ROUND;DwmSetWindowAttribute(h,DWMWA_WINDOW_CORNER_PREFERENCE,&corner,sizeof corner);int type=(highContrast()||!s.effects)?DWMSBT_NONE:DWMSBT_TRANSIENTWINDOW;DwmSetWindowAttribute(h,DWMWA_SYSTEMBACKDROP_TYPE,&type,sizeof type);MARGINS glass{-1,-1,-1,-1};DwmExtendFrameIntoClientArea(h,&glass);}
namespace {
D2D1_COLOR_F color(COLORREF c,float a=1){return D2D1::ColorF(GetRValue(c)/255.f,GetGValue(c)/255.f,GetBValue(c)/255.f,a);}
struct Graphics{
    ComPtr<ID3D11Device> d3d;ComPtr<ID2D1Device> d2d;ComPtr<ID2D1DeviceContext> dc;
    ComPtr<IDCompositionDevice> comp;ComPtr<IDCompositionTarget> target;ComPtr<IDCompositionVisual> visual;ComPtr<IDCompositionSurface> surface;
    ComPtr<IDWriteFactory> dw;ComPtr<IDWriteTextFormat> title,body;ComPtr<ID2D1Bitmap1> layer,map;ComPtr<ID2D1Effect> lens;ComPtr<ID2D1SolidColorBrush> brush;
    UINT pxw=0,pxh=0;float dpi=96;float scrollMax=0;
    bool init(HWND h){UINT flags=D3D11_CREATE_DEVICE_BGRA_SUPPORT;HRESULT hr=D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_HARDWARE,nullptr,flags,nullptr,0,D3D11_SDK_VERSION,&d3d,nullptr,nullptr);
        if(FAILED(hr))hr=D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_WARP,nullptr,flags,nullptr,0,D3D11_SDK_VERSION,&d3d,nullptr,nullptr);
        ComPtr<IDXGIDevice> dx;ComPtr<ID2D1Factory1> factory;if(FAILED(hr)||FAILED(d3d.As(&dx))||FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,IID_PPV_ARGS(&factory)))||FAILED(factory->CreateDevice(dx.Get(),&d2d))||FAILED(d2d->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE,&dc))||FAILED(DCompositionCreateDevice(dx.Get(),IID_PPV_ARGS(&comp)))||FAILED(comp->CreateTargetForHwnd(h,TRUE,&target))||FAILED(comp->CreateVisual(&visual))||FAILED(target->SetRoot(visual.Get())))return false;
        if(FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,__uuidof(IDWriteFactory),reinterpret_cast<IUnknown**>(dw.GetAddressOf()))))return false;
        if(FAILED(dw->CreateTextFormat(L"Segoe UI Variable Text",nullptr,DWRITE_FONT_WEIGHT_SEMI_BOLD,DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,12,L"ru",&title))||FAILED(dw->CreateTextFormat(L"Segoe UI",nullptr,DWRITE_FONT_WEIGHT_NORMAL,DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,16,L"ru",&body)))return false;
        dc->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);return SUCCEEDED(dc->CreateSolidColorBrush(D2D1::ColorF(1,1,1),&brush));}
    bool size(UINT w,UINT h,float d){if(pxw==w&&pxh==h&&dpi==d&&surface&&layer)return true;pxw=w;pxh=h;dpi=d;layer.Reset();map.Reset();lens.Reset();surface.Reset();dc->SetDpi(d,d);
        if(!w||!h||FAILED(comp->CreateSurface(w,h,DXGI_FORMAT_B8G8R8A8_UNORM,DXGI_ALPHA_MODE_PREMULTIPLIED,&surface))||FAILED(visual->SetContent(surface.Get())))return false;
        auto fmt=D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED);auto prop=D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET,fmt,d,d);if(FAILED(dc->CreateBitmap({w,h},nullptr,0,prop,&layer)))return false;
        // Height gradient of a bevel: signed RG normals bend only our material, never capture the desktop.
        std::vector<uint32_t> v(size_t(w)*h);float band=15*d/96;for(UINT y=0;y<h;y++)for(UINT x=0;x<w;x++){float nx=std::max(0.f,1-x/band)-std::max(0.f,1-(w-1-x)/band),ny=std::max(0.f,1-y/band)-std::max(0.f,1-(h-1-y)/band);v[size_t(y)*w+x]=0xff000000u|(uint32_t(128+118*nx)<<16)|(uint32_t(128+118*ny)<<8);}
        prop.bitmapOptions=D2D1_BITMAP_OPTIONS_NONE;if(SUCCEEDED(dc->CreateBitmap({w,h},v.data(),w*4,prop,&map))&&SUCCEEDED(dc->CreateEffect(CLSID_D2D1DisplacementMap,&lens))){lens->SetInput(0,layer.Get());lens->SetInput(1,map.Get());lens->SetValue(D2D1_DISPLACEMENTMAP_PROP_X_CHANNEL_SELECT,D2D1_CHANNEL_SELECTOR_R);lens->SetValue(D2D1_DISPLACEMENTMAP_PROP_Y_CHANNEL_SELECT,D2D1_CHANNEL_SELECTOR_G);}return true;}
    void glow(float x,float y,float rx,float ry,D2D1_COLOR_F c){auto z=c;z.a=0;D2D1_GRADIENT_STOP stops[]={{0,c},{1,z}};ComPtr<ID2D1GradientStopCollection> gs;ComPtr<ID2D1RadialGradientBrush> b;if(SUCCEEDED(dc->CreateGradientStopCollection(stops,2,&gs))&&SUCCEEDED(dc->CreateRadialGradientBrush(D2D1::RadialGradientBrushProperties({x,y},{0,0},rx,ry),gs.Get(),&b)))dc->FillEllipse(D2D1::Ellipse({x,y},rx,ry),b.Get());}
    void ink(D2D1_COLOR_F c){brush->SetColor(c);}void line(float x,float y,float xx,float yy,float thick=1.5f){dc->DrawLine({x,y},{xx,yy},brush.Get(),thick);}
    void word(const std::wstring& s,IDWriteTextFormat* f,D2D1_RECT_F r){dc->DrawText(s.data(),UINT32(s.size()),f,r,brush.Get(),D2D1_DRAW_TEXT_OPTIONS_CLIP);}
    bool draw(const PanelModel& m,const Settings& s,float mouse,float scroll,int hot,bool animate){float w=pxw*96/dpi,h=pxh*96/dpi;const bool isDark=dark(s),contrast=highContrast();float fx=contrast?0:s.effects*.01f;
        auto base=contrast?GetSysColor(COLOR_WINDOW):isDark?RGB(18,30,44):RGB(230,242,248);auto fg=color(contrast?GetSysColor(COLOR_WINDOWTEXT):isDark?RGB(245,250,255):RGB(15,35,49));
        dc->SetTarget(layer.Get());dc->SetTransform(D2D1::Matrix3x2F::Identity());dc->BeginDraw();dc->Clear(color(base,contrast?1.f:std::clamp(s.opacity*.01f,.35f,1.f)));if(fx){glow(mouse*w,-5,w*.8f,h*.94f,color(s.tint,.53f*fx));glow(w*.94f,h*1.1f,w*.69f,h*.72f,D2D1::ColorF(.57f,.44f,.98f,.39f*fx));glow(mouse*w,2,w*.20f,12,D2D1::ColorF(1,1,1,.6f*fx));}if(FAILED(dc->EndDraw()))return false;dc->SetTarget(nullptr);
        POINT ofs{};ComPtr<IDXGISurface> dx;if(FAILED(surface->BeginDraw(nullptr,IID_PPV_ARGS(&dx),&ofs)))return false;ComPtr<ID2D1Bitmap1> bmp;auto prop=D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET|D2D1_BITMAP_OPTIONS_CANNOT_DRAW,D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED),dpi,dpi);
        HRESULT hr=dc->CreateBitmapFromDxgiSurface(dx.Get(),&prop,&bmp);if(SUCCEEDED(hr)){dc->SetTarget(bmp.Get());dc->BeginDraw();dc->SetTransform(D2D1::Matrix3x2F::Translation(ofs.x*96/dpi,ofs.y*96/dpi));dc->PushAxisAlignedClip({0,0,w,h},D2D1_ANTIALIAS_MODE_ALIASED);dc->Clear(D2D1::ColorF(0,0,0,0));
            if(lens&&fx){lens->SetValue(D2D1_DISPLACEMENTMAP_PROP_SCALE,12.f*fx);dc->DrawImage(lens.Get());}else dc->DrawImage(layer.Get());
            ink(D2D1::ColorF(1,1,1,isDark?.28f:.83f));dc->DrawRoundedRectangle(D2D1::RoundedRect({.8f,.8f,w-.8f,h-.8f},12,12),brush.Get(),1.2f);
            ink(fg);if(m.choices.empty()){
                // Two tangent lenses form the Lingua mark.
                dc->DrawEllipse(D2D1::Ellipse({23,21},6,9),brush.Get(),1.6f);dc->DrawEllipse(D2D1::Ellipse({30,23},6,9),brush.Get(),1.6f);word(m.title,title.Get(),{46,13,w-52,36});
                if(hot==-2){ink(color(s.tint,.4f));dc->FillEllipse(D2D1::Ellipse({w-22,22},14,14),brush.Get());}ink(fg);line(w-26,18,w-18,26);line(w-18,18,w-26,26);
                float bottom=m.apply?h-48:h-16;ComPtr<IDWriteTextLayout> layout;scrollMax=0;if(SUCCEEDED(dw->CreateTextLayout(m.body.data(),UINT32(m.body.size()),body.Get(),w-44,100000,&layout))){DWRITE_TEXT_METRICS mt{};layout->GetMetrics(&mt);scrollMax=std::max(0.f,mt.height-(bottom-49));dc->PushAxisAlignedClip({20,49,w-16,bottom},D2D1_ANTIALIAS_MODE_ALIASED);dc->DrawTextLayout({20,49-std::min(scroll,scrollMax)},layout.Get(),brush.Get());dc->PopAxisAlignedClip();}
                if(m.apply){float cx=w-30,cy=h-25;ink(color(s.tint,hot==0?.93f:.62f));dc->FillRoundedRectangle(D2D1::RoundedRect({cx-16,cy-14,cx+16,cy+14},9,9),brush.Get());ink(fg);line(cx+7,cy-5,cx+7,cy+2);line(cx+7,cy+2,cx-7,cy+2);line(cx-7,cy+2,cx-2,cy-3);line(cx-7,cy+2,cx-2,cy+7);}
                if(scrollMax>0){ink(color(s.tint,.85f));float pos=(bottom-63)*std::min(scroll,scrollMax)/scrollMax;line(w-9,49+pos,w-9,62+pos,2);}
            }else{float cell=(w-12)/m.choices.size();for(size_t i=0;i<m.choices.size();i++){float x=6+cell*i;if(hot==int(i)){ink(color(s.tint,.44f));dc->FillRoundedRectangle(D2D1::RoundedRect({x,5,x+cell,h-5},8,8),brush.Get());}ink(fg);word(m.choices[i],body.Get(),{x+10,12,x+cell-6,h-3});if(i){ink(color(s.tint,.38f));line(x,12,x,h-12,1);}}}
            dc->PopAxisAlignedClip();hr=dc->EndDraw();dc->SetTarget(nullptr);}
        auto end=surface->EndDraw();if(FAILED(hr)||FAILED(end))return false;if(animate&&fx&&motion()){ComPtr<IDCompositionAnimation> a;if(SUCCEEDED(comp->CreateAnimation(&a))){a->AddCubic(0,5,-58,172,-170);a->End(.16,0);visual->SetOffsetY(a.Get());}}return SUCCEEDED(comp->Commit());}
};
}

struct Panel::Impl{
    std::function<void(int)> action;HWND h=nullptr,tt=nullptr;PanelModel model;Settings settings;std::unique_ptr<Graphics> gpu;int hover=-1;float mouse=.28f,scroll=0;bool entrance=false,failed=false,tracking=false;
    explicit Impl(std::function<void(int)> f):action(std::move(f)){}~Impl(){if(h)DestroyWindow(h);}
    int hit(int x,int y){RECT r{};GetClientRect(h,&r);float d=GetDpiForWindow(h)/96.f;float xx=x/d,yy=y/d,w=r.right/d,height=r.bottom/d;if(!model.choices.empty()&&xx>=6&&xx<w-6)return std::min(int(model.choices.size()-1),int((xx-6)*model.choices.size()/(w-12)));if(model.choices.empty()&&xx>w-43&&yy<42)return -2;if(model.apply&&xx>w-56&&yy>height-46)return 0;return -1;}
    void tips(){if(tt)DestroyWindow(tt);tt=CreateWindowExW(WS_EX_TOPMOST|WS_EX_NOACTIVATE,TOOLTIPS_CLASSW,nullptr,WS_POPUP|TTS_ALWAYSTIP,0,0,0,0,h,nullptr,GetModuleHandleW(nullptr),nullptr);if(!tt||!model.choices.empty())return;RECT r{};GetClientRect(h,&r);int d=GetDpiForWindow(h);auto add=[&](UINT id,RECT rect,const wchar_t* t){TOOLINFOW ti{};ti.cbSize=sizeof ti;ti.uFlags=TTF_SUBCLASS;ti.hwnd=h;ti.uId=id;ti.rect=rect;ti.lpszText=const_cast<wchar_t*>(t);SendMessageW(tt,TTM_ADDTOOLW,0,reinterpret_cast<LPARAM>(&ti));};add(1,{r.right-MulDiv(44,d,96),0,r.right,MulDiv(42,d,96)},L"Закрыть");if(model.apply)add(2,{r.right-MulDiv(56,d,96),r.bottom-MulDiv(46,d,96),r.right,r.bottom},L"Заменить выделение");}
    void fallback(HDC dc,RECT r){bool dk=dark(settings),hc=highContrast();SetBkColor(dc,hc?GetSysColor(COLOR_WINDOW):dk?RGB(28,38,47):RGB(239,247,252));ExtTextOutW(dc,0,0,ETO_OPAQUE,&r,nullptr,0,nullptr);SetBkMode(dc,TRANSPARENT);SetTextColor(dc,hc?GetSysColor(COLOR_WINDOWTEXT):dk?RGB(250,250,250):RGB(15,25,30));auto old=SelectObject(dc,GetStockObject(DEFAULT_GUI_FONT));auto dip=[&](int i){return MulDiv(i,GetDpiForWindow(h),96);};if(!model.choices.empty()){int w=(r.right-dip(12))/int(model.choices.size());for(size_t i=0;i<model.choices.size();i++){RECT c{dip(6)+int(i)*w,0,dip(6)+int(i+1)*w,r.bottom};DrawTextW(dc,model.choices[i].c_str(),-1,&c,DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);}}else{RECT b{dip(16),dip(10),r.right-dip(50),dip(38)};DrawTextW(dc,model.title.c_str(),-1,&b,DT_SINGLELINE);RECT c{r.right-dip(36),dip(10),r.right,dip(38)};DrawTextW(dc,L"×",1,&c,0);b={dip(16),dip(49),r.right-dip(16),r.bottom-dip(model.apply?48:12)};RECT calc=b;DrawTextW(dc,model.body.c_str(),-1,&calc,DT_CALCRECT|DT_WORDBREAK|DT_NOPREFIX);int lim=std::max(0L,calc.bottom-b.bottom);IntersectClipRect(dc,b.left,b.top,b.right,b.bottom);b.top-=std::min(dip(int(scroll)),lim);b.bottom=std::max(b.bottom,calc.bottom);DrawTextW(dc,model.body.c_str(),-1,&b,DT_WORDBREAK|DT_NOPREFIX);SelectClipRgn(dc,nullptr);if(model.apply){c={r.right-dip(45),r.bottom-dip(36),r.right,r.bottom};DrawTextW(dc,L"↵",1,&c,0);}}SelectObject(dc,old);}
    static LRESULT CALLBACK proc(HWND h,UINT m,WPARAM w,LPARAM l){auto* s=reinterpret_cast<Impl*>(GetWindowLongPtrW(h,GWLP_USERDATA));if(m==WM_NCCREATE){s=static_cast<Impl*>(reinterpret_cast<CREATESTRUCTW*>(l)->lpCreateParams);SetWindowLongPtrW(h,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(s));}if(!s)return DefWindowProcW(h,m,w,l);switch(m){case WM_MOUSEACTIVATE:return MA_NOACTIVATE;case WM_ERASEBKGND:return 1;case WM_PAINT:{PAINTSTRUCT ps;auto dc=BeginPaint(h,&ps);RECT r{};GetClientRect(h,&r);if(!s->gpu&&!s->failed){s->gpu=std::make_unique<Graphics>();if(!s->gpu->init(h))s->gpu.reset();}if(!s->gpu||!s->gpu->size(r.right,r.bottom,float(GetDpiForWindow(h)))||!s->gpu->draw(s->model,s->settings,s->mouse,s->scroll,s->hover,s->entrance)){s->gpu.reset();s->failed=true;s->fallback(dc,r);}s->entrance=false;EndPaint(h,&ps);return 0;}
        case WM_MOUSEMOVE:{if(!s->tracking){TRACKMOUSEEVENT t{sizeof t,TME_LEAVE,h,0};s->tracking=TrackMouseEvent(&t)!=FALSE;}RECT r{};GetClientRect(h,&r);int x=GET_X_LPARAM(l),y=GET_Y_LPARAM(l),i=s->hit(x,y);float a=std::clamp(x/float(std::max(1L,r.right)),0.f,1.f);if(i!=s->hover||(s->settings.effects&&std::abs(a-s->mouse)>.025f)){s->hover=i;s->mouse=a;InvalidateRect(h,nullptr,FALSE);}SetCursor(LoadCursorW(nullptr,i!=-1?IDC_HAND:IDC_ARROW));return 0;}
        case WM_MOUSELEAVE:s->tracking=false;s->hover=-1;s->mouse=.28f;InvalidateRect(h,nullptr,FALSE);return 0;
        case WM_LBUTTONUP:{int i=s->hit(GET_X_LPARAM(l),GET_Y_LPARAM(l));if(i!=-1)s->action(i);return 0;}
        case WM_MOUSEWHEEL:s->scroll=std::clamp(s->scroll-GET_WHEEL_DELTA_WPARAM(w)/120.f*42,0.f,s->gpu?s->gpu->scrollMax:100000.f);InvalidateRect(h,nullptr,FALSE);return 0;
        case WM_TIMER:if(w==7){KillTimer(h,7);if(!IsWindowVisible(h))s->gpu.reset();}return 0;
        case WM_DPICHANGED:{auto* r=reinterpret_cast<RECT*>(l);SetWindowPos(h,nullptr,r->left,r->top,r->right-r->left,r->bottom-r->top,SWP_NOACTIVATE|SWP_NOZORDER);s->tips();return 0;}
        case WM_THEMECHANGED:case WM_SETTINGCHANGE:case WM_DISPLAYCHANGE:s->failed=false;InvalidateRect(h,nullptr,FALSE);return 0;
        }return DefWindowProcW(h,m,w,l);}
};
Panel::Panel(std::function<void(int)> a):p(std::make_unique<Impl>(std::move(a))){}Panel::~Panel()=default;
void Panel::show(PanelModel m,const Settings& s,RECT anchor){bool old=visible();p->model=std::move(m);p->settings=s;p->hover=-1;p->scroll=0;p->entrance=!old;
    auto inst=GetModuleHandleW(nullptr);if(!p->h){WNDCLASSW c{};c.lpfnWndProc=Impl::proc;c.hInstance=inst;c.lpszClassName=L"Lingua.Lens.1";c.hCursor=LoadCursorW(nullptr,IDC_ARROW);RegisterClassW(&c);p->h=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE|WS_EX_TOPMOST,c.lpszClassName,L"Lingua",WS_POPUP,0,0,0,0,nullptr,nullptr,inst,p.get());if(!p->h)return;}backdrop(p->h,s);
    auto mon=MonitorFromRect(&anchor,MONITOR_DEFAULTTONEAREST);MONITORINFO info{};info.cbSize=sizeof info;GetMonitorInfoW(mon,&info);UINT d=96,yD=96;GetDpiForMonitor(mon,MDT_EFFECTIVE_DPI,&d,&yD);auto dip=[d](int n){return MulDiv(n,d,96);};bool compact=!p->model.choices.empty();int width=dip(compact?std::max(150,int(p->model.choices.size())*136):414),height=dip(compact?48:(p->model.body.size()>180?256:p->model.apply?172:136));auto& r=info.rcWork;width=std::min(width,int(r.right-r.left));height=std::min(height,int(r.bottom-r.top));int x=std::clamp(int(anchor.left),int(r.left),int(r.right)-width),y=anchor.bottom+dip(8);if(y+height>r.bottom)y=anchor.top-dip(8)-height;y=std::clamp(y,int(r.top),int(r.bottom)-height);
    KillTimer(p->h,7);SetWindowPos(p->h,HWND_TOPMOST,x,y,width,height,SWP_NOACTIVATE|SWP_SHOWWINDOW);SetWindowTextW(p->h,p->model.title.c_str());p->tips();InvalidateRect(p->h,nullptr,FALSE);}
void Panel::hide(){if(p->tt){DestroyWindow(p->tt);p->tt=nullptr;}if(p->h){ShowWindow(p->h,SW_HIDE);if(p->gpu)SetTimer(p->h,7,1000,nullptr);}p->model={};p->failed=false;p->tracking=false;}
bool Panel::visible()const{return p->h&&IsWindowVisible(p->h);}bool Panel::composed()const{return p->gpu!=nullptr;}HWND Panel::hwnd()const{return p->h;}
}
