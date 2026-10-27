#include "overlay.h"
#include "ui.h"
#include <objidl.h>
#include <gdiplus.h>
#include <algorithm>
#include <cmath>

#ifndef WDA_EXCLUDEFROMCAPTURE
#define WDA_EXCLUDEFROMCAPTURE 0x00000011
#endif

namespace nl {
namespace {
constexpr wchar_t className[] = L"NullightOverlay";
constexpr UINT_PTR refreshTimer = 1;
constexpr UINT refreshMs = 500;
}

void Overlay::registerClass(HINSTANCE instance) {
    WNDCLASSW wc{};
    wc.lpfnWndProc = procedure;
    wc.hInstance = instance;
    wc.lpszClassName = className;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    RegisterClassW(&wc);
}

void Overlay::show(RECT monitor, int corner, POINT inset, Source source) {
    ui::initialize(); // GDI+
    monitor_ = monitor;
    corner_ = corner;
    inset_ = inset;
    source_ = std::move(source);
    if (!window_) {
        window_ = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
                                  className, L"Nullight overlay", WS_POPUP, monitor.left, monitor.top, 1, 1,
                                  nullptr, nullptr, GetModuleHandleW(nullptr), this);
        if (!window_) return;
        excluded_ = SetWindowDisplayAffinity(window_, WDA_EXCLUDEFROMCAPTURE) != FALSE;
        SetTimer(window_, refreshTimer, refreshMs, nullptr);
    }
    render();
    ShowWindow(window_, SW_SHOWNOACTIVATE);
}

void Overlay::hide() {
    if (!window_) return;
    KillTimer(window_, refreshTimer);
    DestroyWindow(window_);
    window_ = nullptr;
    excluded_ = false;
}

void Overlay::render() {
    if (!window_ || !source_) return;
    const auto lines = source_();
    if (lines.empty()) return;
    const float scale = float(GetDpiForSystem()) / 96.f;
    const float fontSize = 15.f * scale, lineHeight = std::round(21.f * scale), padding = std::round(12.f * scale);

    HDC screen = GetDC(nullptr);
    HDC memory = CreateCompatibleDC(screen);
    Gdiplus::FontFamily family(L"Segoe UI");
    Gdiplus::Font bold(&family, fontSize, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
    Gdiplus::Font regular(&family, fontSize, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
    float textWidth = 0;
    {
        Gdiplus::Graphics measure(memory);
        for (size_t i = 0; i < lines.size(); ++i) {
            Gdiplus::RectF box;
            measure.MeasureString(lines[i].c_str(), -1, i == 0 ? &bold : &regular, Gdiplus::PointF(0, 0), &box);
            textWidth = std::max(textWidth, box.Width);
        }
    }
    const int width = int(std::ceil(textWidth + 2 * padding));
    const int height = int(std::ceil(lines.size() * lineHeight + 2 * padding - 4 * scale));

    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = width;
    info.bmiHeader.biHeight = -height; // Top-down rows.
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    void* bits = nullptr;
    HBITMAP bitmap = CreateDIBSection(screen, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (bitmap) {
        auto previous = SelectObject(memory, bitmap);
        {
            Gdiplus::Bitmap surface(width, height, width * 4, PixelFormat32bppPARGB, static_cast<BYTE*>(bits));
            Gdiplus::Graphics g(&surface);
            g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
            g.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAliasGridFit);
            g.Clear(Gdiplus::Color(0, 0, 0, 0));
            const float r = 10.f * scale, w = float(width) - 1, h = float(height) - 1;
            Gdiplus::GraphicsPath path;
            path.AddArc(0.f, 0.f, 2 * r, 2 * r, 180, 90);
            path.AddArc(w - 2 * r, 0.f, 2 * r, 2 * r, 270, 90);
            path.AddArc(w - 2 * r, h - 2 * r, 2 * r, 2 * r, 0, 90);
            path.AddArc(0.f, h - 2 * r, 2 * r, 2 * r, 90, 90);
            path.CloseFigure();
            Gdiplus::SolidBrush panel(Gdiplus::Color(178, 10, 12, 20));
            Gdiplus::Pen edge(Gdiplus::Color(90, 140, 160, 255), 1.f);
            g.FillPath(&panel, &path);
            g.DrawPath(&edge, &path);
            Gdiplus::SolidBrush title(Gdiplus::Color(255, 150, 200, 255)), text(Gdiplus::Color(255, 235, 238, 245));
            for (size_t i = 0; i < lines.size(); ++i)
                g.DrawString(lines[i].c_str(), -1, i == 0 ? &bold : &regular,
                             Gdiplus::PointF(padding, padding - 2 * scale + i * lineHeight), i == 0 ? &title : &text);
        }
        const bool right = corner_ == TopRight || corner_ == BottomRight;
        const bool bottom = corner_ == BottomLeft || corner_ == BottomRight;
        POINT position{right ? monitor_.right - inset_.x - width : monitor_.left + inset_.x,
                       bottom ? monitor_.bottom - inset_.y - height : monitor_.top + inset_.y};
        position.x = std::clamp<LONG>(position.x, monitor_.left, std::max(monitor_.left, monitor_.right - width));
        position.y = std::clamp<LONG>(position.y, monitor_.top, std::max(monitor_.top, monitor_.bottom - height));
        SIZE size{width, height};
        POINT origin{0, 0};
        BLENDFUNCTION blend{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
        UpdateLayeredWindow(window_, screen, &position, &size, memory, &origin, 0, &blend, ULW_ALPHA);
        SelectObject(memory, previous);
        DeleteObject(bitmap);
    }
    DeleteDC(memory);
    ReleaseDC(nullptr, screen);
    // Games that switch to fullscreen can bring themselves above other topmost
    // windows; restate the z-order every few seconds without activating.
    if (++ticks_ % 4 == 0) SetWindowPos(window_, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
}

LRESULT CALLBACK Overlay::procedure(HWND window, UINT message, WPARAM wp, LPARAM lp) {
    if (message == WM_NCCREATE) {
        SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams));
    } else if (message == WM_TIMER && wp == refreshTimer) {
        if (auto* self = reinterpret_cast<Overlay*>(GetWindowLongPtrW(window, GWLP_USERDATA))) self->render();
        return 0;
    } else if (message == WM_NCHITTEST) {
        return HTTRANSPARENT;
    } else if (message == WM_MOUSEACTIVATE) {
        return MA_NOACTIVATE;
    }
    return DefWindowProcW(window, message, wp, lp);
}
}
