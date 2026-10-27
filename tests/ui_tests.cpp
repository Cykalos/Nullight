#include "ui.h"
#include <commctrl.h>
#include <iostream>
#include <stdexcept>
#include <string>
#include <chrono>

void check(bool ok,const char* text){if(!ok)throw std::runtime_error(text);}
int main(){try{
    INITCOMMONCONTROLSEX common{sizeof(common),ICC_STANDARD_CLASSES};InitCommonControlsEx(&common);
    nl::ui::initialize();
    auto parent=CreateWindowExW(0,L"STATIC",L"Hidden UI test",WS_POPUP,0,0,800,500,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
    check(parent!=nullptr,"hidden parent");
    auto choice=nl::ui::createCombo(parent,L"",CBS_DROPDOWNLIST,20,20,250,200,1);
    for(const auto* text:{L"Capture écran",L"Rouge",L"Vert"})SendMessageW(choice,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(text));
    for(int i=0;i<20;++i){MoveWindow(choice,20,20,i%2?300:250,270,FALSE);RECT r{};GetClientRect(choice,&r);check(r.bottom==nl::ui::choiceHeight,"sidebar relayout cannot expand a closed choice");check(SendMessageW(choice,CB_GETDROPPEDSTATE,0,0)==0,"relayout does not open popup");}
    check(SendMessageW(choice,CB_GETCOUNT,0,0)==3,"choice count");
    check(SendMessageW(choice,CB_SETCURSEL,1,0)==1,"choice selection");
    wchar_t text[128]{};GetWindowTextW(choice,text,128);check(std::wstring(text)==L"Rouge","display selection");
    SendMessageW(choice,WM_KEYDOWN,VK_DOWN,0);check(SendMessageW(choice,CB_GETCURSEL,0,0)==2,"keyboard next");
    SendMessageW(choice,WM_KEYDOWN,VK_DOWN,0);check(SendMessageW(choice,CB_GETCURSEL,0,0)==2,"keyboard bound");
    check(SendMessageW(choice,CB_GETLBTEXTLEN,2,0)==4,"choice text length");
    SendMessageW(choice,CB_GETLBTEXT,0,reinterpret_cast<LPARAM>(text));check(std::wstring(text)==L"Capture écran","choice item text");
    check(SendMessageW(choice,CB_SETCURSEL,99,0)==CB_ERR,"invalid choice");
    auto editable=nl::ui::createCombo(parent,L"",CBS_DROPDOWN,20,70,250,200,2);
    SetWindowTextW(editable,L"COM4");GetWindowTextW(editable,text,128);check(std::wstring(text)==L"COM4","editable COM text");
    SendMessageW(editable,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(L"COM8"));SendMessageW(editable,CB_SETCURSEL,0,0);
    GetWindowTextW(editable,text,128);check(std::wstring(text)==L"COM8","editable selection");
    SendMessageW(editable,CB_RESETCONTENT,0,0);check(SendMessageW(editable,CB_GETCOUNT,0,0)==0,"reset count");
    SendMessageW(editable,WM_KEYDOWN,VK_DOWN,0);check(SendMessageW(editable,CB_GETCURSEL,0,0)==CB_ERR,"empty keyboard safe");
    auto screen=GetDC(nullptr);auto dc=CreateCompatibleDC(screen);auto image=CreateCompatibleBitmap(screen,800,500);auto old=SelectObject(dc,image);
    nl::ui::backgroundPaint(dc,800,500,0);COLORREF before=GetPixel(dc,200,200);
    nl::ui::backgroundPaint(dc,800,500,2);check(GetPixel(dc,200,200)!=before,"animated background changes");
    auto plain=GetPixel(dc,300,200);nl::ui::card(dc,{10,10,790,490});check(GetPixel(dc,300,200)!=nl::ui::panel&&GetPixel(dc,300,200)!=plain,"translucent card");
    nl::ui::publishSurface(parent,dc,800,500);
    auto childDC=CreateCompatibleDC(screen);auto childImage=CreateCompatibleBitmap(screen,250,32);auto prior=SelectObject(childDC,childImage);
    nl::ui::copyBehind(choice,childDC);check(GetPixel(childDC,10,10)==GetPixel(dc,30,30),"matching child background");
    SendMessageW(choice,WM_PRINTCLIENT,reinterpret_cast<WPARAM>(childDC),PRF_CLIENT);
    check(GetPixel(childDC,125,16)!=GetPixel(dc,145,36),"custom dropdown paints");
    auto label=CreateWindowExW(0,L"STATIC",L"Texte conservé",WS_CHILD|WS_VISIBLE,20,120,250,32,parent,nullptr,GetModuleHandleW(nullptr),nullptr);nl::ui::style(label);SendMessageW(label,WM_SETFONT,reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT)),0);
    auto button=CreateWindowExW(0,L"BUTTON",L"À quoi ça sert ?",WS_CHILD|WS_VISIBLE,20,160,250,32,parent,nullptr,GetModuleHandleW(nullptr),nullptr);nl::ui::style(button);SendMessageW(button,WM_SETFONT,reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT)),0);
    for(auto control:{label,button}){for(int frame=0;frame<4;++frame){nl::ui::backgroundPaint(dc,800,500,float(frame));nl::ui::publishSurface(parent,dc,800,500);SendMessageW(control,WM_PRINTCLIENT,reinterpret_cast<WPARAM>(childDC),PRF_CLIENT);int bright=0;for(int y=0;y<32;++y)for(int x=0;x<250;++x){auto pixel=GetPixel(childDC,x,y);if(GetRValue(pixel)>180&&GetGValue(pixel)>180&&GetBValue(pixel)>180)++bright;}check(bright>20,"text stays visible on every animated repaint");}}
    SendMessageW(choice,WM_PRINTCLIENT,reinterpret_cast<WPARAM>(childDC),PRF_CLIENT);
    auto allocations=nl::ui::bufferAllocations();auto handles=GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS);
    for(int frame=0;frame<50;++frame){nl::ui::publishSurface(parent,dc,800,500);SendMessageW(choice,WM_PRINTCLIENT,reinterpret_cast<WPARAM>(childDC),PRF_CLIENT);SendMessageW(label,WM_PRINTCLIENT,reinterpret_cast<WPARAM>(childDC),PRF_CLIENT);SendMessageW(button,WM_PRINTCLIENT,reinterpret_cast<WPARAM>(childDC),PRF_CLIENT);}
    check(nl::ui::bufferAllocations()==allocations,"steady repaint reuses all drawing bitmaps");
    check(GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS)<=handles+1,"cached repaint does not leak GDI handles");
    check(!nl::ui::foregroundVisible(parent),"hidden UI cannot request live refresh");
    check(!nl::ui::animate(parent),"hidden animation paused");nl::ui::setMotionEnabled(false);check(!nl::ui::motionEnabled(),"motion preference");
    auto start=std::chrono::steady_clock::now();for(int i=0;i<30;++i)nl::ui::backgroundPaint(dc,800,500,i*.05f);
    std::cout<<"Theme render mean: "<<std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count()/30<<" ms\n";
    SelectObject(childDC,prior);DeleteObject(childImage);DeleteDC(childDC);nl::ui::releaseSurface(parent);
    SelectObject(dc,old);DeleteObject(image);DeleteDC(dc);ReleaseDC(nullptr,screen);DestroyWindow(parent);
    std::cout<<"Hidden UI checks passed; no visible window or physical LED output.\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
