#pragma once
#include <windows.h>
#include <string>
#include <vector>
#include <cstdint>
namespace nl::ui {
inline constexpr COLORREF background=RGB(5,8,16),panel=RGB(15,22,37),field=RGB(10,16,29),edge=RGB(40,55,77),ink=RGB(243,246,255),muted=RGB(147,159,188),accent=RGB(124,243,255),violet=RGB(170,139,255);
void initialize();
void style(HWND control,int role=0);
void tooltip(HWND control,const std::wstring& text);
void helpForLabel(HWND control,const std::wstring& label);
std::wstring explanation(const std::wstring& label);
HWND setHelpTarget(HWND window);
LRESULT color(UINT message,WPARAM wp,LPARAM lp);
void drawButton(const DRAWITEMSTRUCT& item);
void bufferedPaint(HWND window,HDC target,void(*draw)(HWND,HDC));
inline constexpr int choiceHeight=32;
void backgroundPaint(HDC dc,int width,int height,float phase=-1);
void card(HDC dc,RECT rect);
void sidebar(HDC dc,RECT rect);
void publishSurface(HWND window,HDC dc,int width,int height);
void releaseSurface(HWND window);
uint64_t bufferAllocations();
void copyBehind(HWND control,HDC dc);
void copySurface(HWND window,HDC dc,int width,int height);
void repaintChildren(HWND window);
bool foregroundVisible(HWND window);
bool animate(HWND window);
void setMotionEnabled(bool enabled);
bool motionEnabled();
HWND createCombo(HWND parent,const wchar_t* text,DWORD style,int x,int y,int width,int height,int id);
void setBackdrop(HWND control,bool onPanel);
void darkTitle(HWND window);
// Changes a control's text without flicker: skipped when unchanged, otherwise the
// native immediate redraw is suppressed and the control repaints through its
// double-buffered WM_PAINT.
void setText(HWND control,const std::wstring& text);
// Child controls (with WS_VISIBLE) whose text does not fit inside their rectangle,
// measured with their own font: "#id \"text\" needs WxH, has WxH".
std::vector<std::wstring> textOverflows(HWND parent);
}
