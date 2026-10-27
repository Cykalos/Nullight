#include "ui.h"
#include <commctrl.h>
#include <objidl.h>
#include <gdiplus.h>
#include <algorithm>
#include <vector>
#include <cwctype>

namespace nl::ui { namespace {
constexpr int rowHeight=34,padding=8;
struct Combo {
    HWND window=nullptr,edit=nullptr,popup=nullptr;
    HFONT font=nullptr;
    std::vector<std::wstring> items;
    int selected=-1,hot=-1,first=0;
    bool editable=false;
};
void closeDrop(Combo& c){auto popup=c.popup;c.popup=nullptr;if(GetCapture()==popup&&popup)ReleaseCapture();if(popup)DestroyWindow(popup);InvalidateRect(c.window,nullptr,FALSE);}
void notify(Combo& c,int code){SendMessageW(GetParent(c.window),WM_COMMAND,MAKEWPARAM(GetDlgCtrlID(c.window),code),reinterpret_cast<LPARAM>(c.window));}
void select(Combo& c,int index,bool announce){
    c.selected=index>=0&&index<int(c.items.size())?index:-1;
    auto text=c.selected>=0?c.items[c.selected].c_str():L"";
    if(c.edit)SetWindowTextW(c.edit,text);DefWindowProcW(c.window,WM_SETTEXT,0,reinterpret_cast<LPARAM>(text));
    InvalidateRect(c.window,nullptr,FALSE);if(announce)notify(c,CBN_SELCHANGE);
}
void paintCombo(Combo& c,HDC dc){
    RECT r{};GetClientRect(c.window,&r);copyBehind(c.window,dc);
    {Gdiplus::Graphics g(dc);g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    Gdiplus::GraphicsPath shape;float w=float(r.right)-1,h=float(r.bottom)-1,d=12;
    shape.AddArc(.5f,.5f,d,d,180,90);shape.AddArc(w-d,.5f,d,d,270,90);shape.AddArc(w-d,h-d,d,d,0,90);shape.AddArc(.5f,h-d,d,d,90,90);shape.CloseFigure();
    bool focus=GetFocus()==c.window||GetFocus()==c.edit;bool hot=GetPropW(c.window,L"nlHot")!=nullptr;
    Gdiplus::SolidBrush fill(Gdiplus::Color(240,13,22,38));g.FillPath(&fill,&shape);
    COLORREF border=focus||c.popup?accent:hot?RGB(86,132,165):RGB(49,65,88);Gdiplus::Pen pen(Gdiplus::Color(210,GetRValue(border),GetGValue(border),GetBValue(border)),1);g.DrawPath(&pen,&shape);
    Gdiplus::Pen arrow(Gdiplus::Color(255,124,243,255),1.7f);float x=float(r.right)-20,y=float(r.bottom)/2;
    g.DrawLine(&arrow,x-4,y-2,x,y+2);g.DrawLine(&arrow,x,y+2,x+4,y-2);}
    if(!c.edit){wchar_t text[1024]{};DefWindowProcW(c.window,WM_GETTEXT,1024,reinterpret_cast<LPARAM>(text));auto old=SelectObject(dc,c.font);SetBkMode(dc,TRANSPARENT);SetTextColor(dc,IsWindowEnabled(c.window)?ink:muted);RECT label{12,0,r.right-38,r.bottom};DrawTextW(dc,text,-1,&label,DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS|DT_NOPREFIX);SelectObject(dc,old);}
}
LRESULT CALLBACK popupProc(HWND window,UINT message,WPARAM wp,LPARAM lp){
    auto c=reinterpret_cast<Combo*>(GetWindowLongPtrW(window,GWLP_USERDATA));
    if(message==WM_NCCREATE){c=static_cast<Combo*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);SetWindowLongPtrW(window,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(c));}
    if(!c)return DefWindowProcW(window,message,wp,lp);
    if(message==WM_MOUSEACTIVATE)return MA_NOACTIVATE;
    if(message==WM_ERASEBKGND)return 1;
    if(message==WM_CAPTURECHANGED){if(c->popup==window){c->popup=nullptr;DestroyWindow(window);InvalidateRect(c->window,nullptr,FALSE);}return 0;}
    if(message==WM_MOUSEMOVE){int row=(int(short(HIWORD(lp)))-padding)/rowHeight+c->first;if(row>=0&&row<int(c->items.size())&&row!=c->hot){c->hot=row;InvalidateRect(window,nullptr,FALSE);}return 0;}
    if(message==WM_MOUSEWHEEL){int delta=GET_WHEEL_DELTA_WPARAM(wp)>0?-1:1;c->first=std::clamp(c->first+delta,0,std::max(0,int(c->items.size())-8));InvalidateRect(window,nullptr,FALSE);return 0;}
    if(message==WM_LBUTTONDOWN){RECT r{};GetClientRect(window,&r);POINT p{int(short(LOWORD(lp))),int(short(HIWORD(lp)))};int row=(p.y-padding)/rowHeight+c->first;
        if(PtInRect(&r,p)&&p.y>=padding&&row>=0&&row<int(c->items.size()))select(*c,row,true);closeDrop(*c);return 0;}
    if(message==WM_PAINT){PAINTSTRUCT ps{};auto dc=BeginPaint(window,&ps);RECT r{};GetClientRect(window,&r);auto buffer=CreateCompatibleDC(dc);auto bitmap=CreateCompatibleBitmap(dc,r.right,r.bottom);auto old=SelectObject(buffer,bitmap);
        auto b=CreateSolidBrush(RGB(10,17,30));FillRect(buffer,&r,b);DeleteObject(b);auto oldFont=SelectObject(buffer,c->font);SetBkMode(buffer,TRANSPARENT);
        {Gdiplus::Graphics g(buffer);g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        for(int i=c->first;i<std::min(int(c->items.size()),c->first+8);++i){int y=padding+(i-c->first)*rowHeight;bool active=i==c->selected,hot=i==c->hot;
            if(active||hot){Gdiplus::SolidBrush row(Gdiplus::Color(255,active?22:25,active?53:35,active?67:53));g.FillRectangle(&row,6,y,r.right-12,rowHeight-2);}
            g.Flush(Gdiplus::FlushIntentionSync);SetTextColor(buffer,active?accent:ink);RECT label{16,y,r.right-22,y+rowHeight-2};DrawTextW(buffer,c->items[i].c_str(),-1,&label,DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS|DT_NOPREFIX);
        }
        if(c->items.size()>8){int track=r.bottom-16;int thumb=std::max(12,track*8/int(c->items.size()));int y=8+(track-thumb)*c->first/std::max(1,int(c->items.size())-8);Gdiplus::SolidBrush scroll(Gdiplus::Color(160,124,243,255));g.FillRectangle(&scroll,r.right-6,y,2,thumb);}
        }SelectObject(buffer,oldFont);BitBlt(dc,0,0,r.right,r.bottom,buffer,0,0,SRCCOPY);SelectObject(buffer,old);DeleteObject(bitmap);DeleteDC(buffer);EndPaint(window,&ps);return 0;}
    return DefWindowProcW(window,message,wp,lp);
}
void openDrop(Combo& c){
    if(c.popup){closeDrop(c);return;}if(c.items.empty()||!IsWindowEnabled(c.window))return;
    RECT box{};GetWindowRect(c.window,&box);MONITORINFO monitor{sizeof(monitor)};GetMonitorInfoW(MonitorFromWindow(c.window,MONITOR_DEFAULTTONEAREST),&monitor);
    int w=std::min(std::max(220,int(box.right-box.left)),int(monitor.rcWork.right-monitor.rcWork.left)-16),h=padding*2+rowHeight*std::min(8,int(c.items.size()));
    int x=std::clamp(int(box.left),int(monitor.rcWork.left)+8,int(monitor.rcWork.right)-w-8),y=box.bottom+5;if(y+h>monitor.rcWork.bottom)y=box.top-h-5;
    c.hot=c.selected>=0?c.selected:0;c.first=std::clamp(c.hot-3,0,std::max(0,int(c.items.size())-8));
    c.popup=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_TOPMOST|WS_EX_NOACTIVATE,L"NullightChoicePopup",L"",WS_POPUP,x,y,w,h,GetAncestor(c.window,GA_ROOT),nullptr,GetModuleHandleW(nullptr),&c);
    if(c.popup){SetWindowRgn(c.popup,CreateRoundRectRgn(0,0,w+1,h+1,16,16),FALSE);ShowWindow(c.popup,SW_SHOWNOACTIVATE);SetCapture(c.popup);InvalidateRect(c.window,nullptr,FALSE);}
}
LRESULT CALLBACK editProc(HWND window,UINT message,WPARAM wp,LPARAM lp,UINT_PTR,DWORD_PTR parent){
    auto combo=reinterpret_cast<HWND>(parent);
    if(message==WM_KEYDOWN){bool open=SendMessageW(combo,CB_GETDROPPEDSTATE,0,0)!=0;if(wp==VK_F4||(wp==VK_DOWN&&(GetKeyState(VK_MENU)&0x8000))||(open&&(wp==VK_DOWN||wp==VK_UP||wp==VK_RETURN||wp==VK_ESCAPE||wp==VK_TAB)))return SendMessageW(combo,message,wp,lp);}
    if(message==WM_GETDLGCODE&&SendMessageW(combo,CB_GETDROPPEDSTATE,0,0))return DLGC_WANTALLKEYS;
    return DefSubclassProc(window,message,wp,lp);
}
LRESULT CALLBACK comboProc(HWND window,UINT message,WPARAM wp,LPARAM lp){
    auto c=reinterpret_cast<Combo*>(GetWindowLongPtrW(window,GWLP_USERDATA));
    if(message==WM_NCCREATE){auto create=reinterpret_cast<CREATESTRUCTW*>(lp);c=new Combo;c->window=window;c->editable=(create->style&3)==CBS_DROPDOWN;c->font=static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));SetWindowLongPtrW(window,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(c));}
    if(!c)return DefWindowProcW(window,message,wp,lp);
    switch(message){
    case WM_WINDOWPOSCHANGING:{auto pos=reinterpret_cast<WINDOWPOS*>(lp);if(!(pos->flags&SWP_NOSIZE))pos->cy=choiceHeight;break;}
    case WM_SHOWWINDOW:if(!wp)closeDrop(*c);break;
    case WM_CREATE:if(c->editable){c->edit=CreateWindowExW(0,L"EDIT",L"",WS_CHILD|WS_VISIBLE|ES_AUTOHSCROLL,10,6,100,20,window,reinterpret_cast<HMENU>(1001),GetModuleHandleW(nullptr),nullptr);style(c->edit);SetWindowSubclass(c->edit,editProc,2,reinterpret_cast<DWORD_PTR>(window));}return 0;
    case WM_SIZE:if(c->edit)MoveWindow(c->edit,10,6,std::max(1,int(LOWORD(lp))-45),std::max(16,int(HIWORD(lp))-10),TRUE);return 0;
    case WM_SETFONT:c->font=reinterpret_cast<HFONT>(wp);if(c->edit)SendMessageW(c->edit,WM_SETFONT,wp,lp);InvalidateRect(window,nullptr,FALSE);return 0;
    case WM_GETFONT:return reinterpret_cast<LRESULT>(c->font);
    case WM_SETTEXT:if(c->edit)SetWindowTextW(c->edit,reinterpret_cast<const wchar_t*>(lp));InvalidateRect(window,nullptr,FALSE);break;
    case WM_GETTEXT:if(c->edit)return SendMessageW(c->edit,message,wp,lp);break;
    case WM_GETTEXTLENGTH:if(c->edit)return GetWindowTextLengthW(c->edit);break;
    case CB_ADDSTRING:c->items.emplace_back(reinterpret_cast<const wchar_t*>(lp));return LRESULT(c->items.size()-1);
    case CB_RESETCONTENT:closeDrop(*c);c->items.clear();select(*c,-1,false);return 0;
    case CB_SETCURSEL:select(*c,int(wp),false);return c->selected<0?CB_ERR:c->selected;
    case CB_GETCURSEL:return c->selected<0?CB_ERR:c->selected;
    case CB_GETCOUNT:return LRESULT(c->items.size());
    case CB_GETLBTEXTLEN:if(wp>=c->items.size())return CB_ERR;return LRESULT(c->items[wp].size());
    case CB_GETLBTEXT:if(wp>=c->items.size())return CB_ERR;wcscpy_s(reinterpret_cast<wchar_t*>(lp),c->items[wp].size()+1,c->items[wp].c_str());return LRESULT(c->items[wp].size());
    case CB_GETDROPPEDSTATE:return c->popup!=nullptr;
    case CB_SHOWDROPDOWN:if(wp&&!c->popup)openDrop(*c);else if(!wp)closeDrop(*c);return 0;
    case WM_SETFOCUS:if(c->edit)SetFocus(c->edit);InvalidateRect(window,nullptr,FALSE);return 0;
    case WM_KILLFOCUS:if(reinterpret_cast<HWND>(wp)!=c->edit)closeDrop(*c);InvalidateRect(window,nullptr,FALSE);return 0;
    case WM_ENABLE:if(c->edit)EnableWindow(c->edit,BOOL(wp));if(!wp)closeDrop(*c);InvalidateRect(window,nullptr,FALSE);return 0;
    case WM_GETDLGCODE:return c->popup?DLGC_WANTALLKEYS:DLGC_WANTARROWS|DLGC_WANTCHARS;
    case WM_LBUTTONDOWN:SetFocus(c->edit?c->edit:window);openDrop(*c);return 0;
    case WM_KEYDOWN:
        if(wp==VK_F4||wp==VK_SPACE){openDrop(*c);return 0;}
        if(wp==VK_ESCAPE){closeDrop(*c);return 0;}
        if(wp==VK_RETURN&&c->popup){select(*c,c->hot,true);closeDrop(*c);return 0;}
        if(wp==VK_TAB&&c->popup){closeDrop(*c);SendMessageW(GetAncestor(window,GA_ROOT),WM_NEXTDLGCTL,GetKeyState(VK_SHIFT)&0x8000?1:0,FALSE);return 0;}
        if((wp==VK_DOWN||wp==VK_UP)&&!c->items.empty()){
            int direction=wp==VK_DOWN?1:-1;if(c->popup){c->hot=std::clamp(c->hot+direction,0,int(c->items.size())-1);if(c->hot<c->first)c->first=c->hot;if(c->hot>=c->first+8)c->first=c->hot-7;InvalidateRect(c->popup,nullptr,FALSE);}else select(*c,std::clamp(c->selected+direction,0,int(c->items.size())-1),true);return 0;}break;
    case WM_CHAR:if(!c->editable&&!c->items.empty()&&wp>=32){for(size_t i=1;i<=c->items.size();++i){auto n=(size_t(c->selected+int(c->items.size()))+i)%c->items.size();if(!c->items[n].empty()&&std::towlower(c->items[n][0])==std::towlower(wchar_t(wp))){select(*c,int(n),true);break;}}return 0;}break;
    case WM_MOUSEWHEEL:if(c->popup)return SendMessageW(c->popup,message,wp,lp);return 0;
    case WM_COMMAND:if(c->edit&&reinterpret_cast<HWND>(lp)==c->edit&&HIWORD(wp)==EN_CHANGE){notify(*c,CBN_EDITCHANGE);return 0;}break;
    case WM_CTLCOLOREDIT:case WM_CTLCOLORSTATIC:return color(message,wp,lp);
    case WM_ERASEBKGND:return 1;
    case WM_PRINTCLIENT:bufferedPaint(window,reinterpret_cast<HDC>(wp),[](HWND h,HDC dc){paintCombo(*reinterpret_cast<Combo*>(GetWindowLongPtrW(h,GWLP_USERDATA)),dc);});return 0;
    case WM_PAINT:{PAINTSTRUCT ps{};auto dc=BeginPaint(window,&ps);bufferedPaint(window,dc,[](HWND h,HDC target){paintCombo(*reinterpret_cast<Combo*>(GetWindowLongPtrW(h,GWLP_USERDATA)),target);});EndPaint(window,&ps);return 0;}
    case WM_DESTROY:closeDrop(*c);return 0;
    case WM_NCDESTROY:releaseSurface(window);SetWindowLongPtrW(window,GWLP_USERDATA,0);delete c;break;
    }return DefWindowProcW(window,message,wp,lp);
}
}
HWND createCombo(HWND parent,const wchar_t* text,DWORD styles,int x,int y,int width,int,int id){
    initialize();static bool registered=false;if(!registered){WNDCLASSW c{};c.hInstance=GetModuleHandleW(nullptr);c.hCursor=LoadCursorW(nullptr,IDC_ARROW);c.lpfnWndProc=comboProc;c.lpszClassName=L"NullightChoice";RegisterClassW(&c);c.lpfnWndProc=popupProc;c.lpszClassName=L"NullightChoicePopup";c.style=CS_DROPSHADOW;RegisterClassW(&c);registered=true;}
    return CreateWindowExW(0,L"NullightChoice",text,WS_CHILD|WS_VISIBLE|WS_CLIPSIBLINGS|styles,x,y,width,choiceHeight,parent,reinterpret_cast<HMENU>(INT_PTR(id)),GetModuleHandleW(nullptr),nullptr);
}
}
