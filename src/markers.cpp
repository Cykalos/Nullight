#include "markers.h"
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
constexpr wchar_t className[] = L"NullightScreenMarker";
constexpr UINT_PTR ringTimer = 1, zoneTimer = 2;

float dpiScale() { return float(GetDpiForSystem()) / 96.f; }

// Draws into a premultiplied 32-bit surface the size of `area` and publishes it
// as the layered window content at that screen position.
template <class Draw>
void render(HWND window, RECT area, Draw draw) {
    const int width = std::max<LONG>(1, area.right - area.left), height = std::max<LONG>(1, area.bottom - area.top);
    HDC screen = GetDC(nullptr);
    HDC memory = CreateCompatibleDC(screen);
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = width;
    info.bmiHeader.biHeight = -height;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    void* bits = nullptr;
    if (HBITMAP bitmap = CreateDIBSection(screen, &info, DIB_RGB_COLORS, &bits, nullptr, 0)) {
        auto previous = SelectObject(memory, bitmap);
        {
            Gdiplus::Bitmap surface(width, height, width * 4, PixelFormat32bppPARGB, static_cast<BYTE*>(bits));
            Gdiplus::Graphics g(&surface);
            g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
            g.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAliasGridFit);
            g.Clear(Gdiplus::Color(0, 0, 0, 0));
            draw(g, width, height);
        }
        POINT position{area.left, area.top}, origin{0, 0};
        SIZE size{width, height};
        BLENDFUNCTION blend{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
        UpdateLayeredWindow(window, screen, &position, &size, memory, &origin, 0, &blend, ULW_ALPHA);
        SelectObject(memory, previous);
        DeleteObject(bitmap);
    }
    DeleteDC(memory);
    ReleaseDC(nullptr, screen);
}
}

void ScreenMarkers::registerClass(HINSTANCE instance) {
    WNDCLASSW wc{};
    wc.lpfnWndProc = procedure;
    wc.hInstance = instance;
    wc.lpszClassName = className;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    RegisterClassW(&wc);
}

HWND ScreenMarkers::create(RECT area) {
    ui::initialize(); // GDI+
    HWND window = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
                                  className, L"Nullight guide", WS_POPUP, area.left, area.top,
                                  std::max<LONG>(1, area.right - area.left), std::max<LONG>(1, area.bottom - area.top),
                                  nullptr, nullptr, GetModuleHandleW(nullptr), this);
    if (!window) return nullptr;
    // A guide the capture could see would change the LED colors: refuse to show it.
    if (!SetWindowDisplayAffinity(window, WDA_EXCLUDEFROMCAPTURE)) {
        DestroyWindow(window);
        return nullptr;
    }
    return window;
}

bool ScreenMarkers::showZone(RECT monitor, Zone zone, int ledNumber, int seconds) {
    const float scale = dpiScale();
    const LONG w = monitor.right - monitor.left, h = monitor.bottom - monitor.top;
    RECT box{monitor.left + LONG(std::floor(zone.left * w)), monitor.top + LONG(std::floor(zone.top * h)),
             monitor.left + LONG(std::ceil(zone.right * w)), monitor.top + LONG(std::ceil(zone.bottom * h))};
    const LONG labelWidth = LONG(78 * scale), labelHeight = LONG(26 * scale), gap = LONG(4 * scale);
    // Label above the zone, or below it when the zone touches the top of the screen.
    const bool below = box.top - labelHeight - gap < monitor.top;
    LONG labelLeft = std::clamp<LONG>(box.left, monitor.left, monitor.right - labelWidth);
    RECT label{labelLeft, below ? box.bottom + gap : box.top - gap - labelHeight, labelLeft + labelWidth, 0};
    label.bottom = label.top + labelHeight;
    if (below && label.bottom > monitor.bottom) { label.top = box.top + gap; label.bottom = label.top + labelHeight; } // Full-height zone.
    RECT area{};
    UnionRect(&area, &box, &label);
    IntersectRect(&area, &area, &monitor);
    if (!zone_) zone_ = create(area);
    if (!zone_) return false;
    render(zone_, area, [&](Gdiplus::Graphics& g, int, int) {
        const float stroke = 3.f * scale;
        const Gdiplus::RectF outline(float(box.left - area.left) + stroke / 2, float(box.top - area.top) + stroke / 2,
                                     std::max(1.f, float(box.right - box.left) - stroke), std::max(1.f, float(box.bottom - box.top) - stroke));
        Gdiplus::Pen shadow(Gdiplus::Color(200, 0, 0, 0), stroke + 2 * scale), pen(Gdiplus::Color(255, 255, 220, 60), stroke);
        g.DrawRectangle(&shadow, outline);
        g.DrawRectangle(&pen, outline);
        const Gdiplus::RectF tag(float(label.left - area.left), float(label.top - area.top), float(labelWidth), float(labelHeight));
        Gdiplus::SolidBrush back(Gdiplus::Color(230, 255, 220, 60)), ink(Gdiplus::Color(255, 10, 12, 20));
        g.FillRectangle(&back, tag);
        Gdiplus::FontFamily family(L"Segoe UI");
        Gdiplus::Font font(&family, 14.f * scale, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
        Gdiplus::StringFormat center;
        center.SetAlignment(Gdiplus::StringAlignmentCenter);
        center.SetLineAlignment(Gdiplus::StringAlignmentCenter);
        const auto text = L"LED " + std::to_wstring(ledNumber);
        g.DrawString(text.c_str(), -1, &font, tag, &center, &ink);
    });
    ShowWindow(zone_, SW_SHOWNOACTIVATE);
    SetWindowPos(zone_, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    KillTimer(zone_, zoneTimer);
    zoneLed_ = ledNumber;
    zoneDeadline_ = seconds > 0 ? GetTickCount64() + ULONGLONG(seconds) * 1000 : 0;
    if (seconds > 0) SetTimer(zone_, zoneTimer, UINT(seconds) * 1000, nullptr);
    return true;
}

void ScreenMarkers::hideZone() {
    if (!zone_) return;
    KillTimer(zone_, zoneTimer);
    DestroyWindow(zone_);
    zone_ = nullptr;
    zoneLed_ = 0;
    zoneDeadline_ = 0;
}

bool ScreenMarkers::showRing(RECT monitor, RingSource source) {
    hideRing();
    monitor_ = monitor;
    source_ = std::move(source);
    const LONG t = LONG(26 * dpiScale());
    const RECT areas[4]{{monitor.left, monitor.top, monitor.right, monitor.top + t},
                        {monitor.right - t, monitor.top + t, monitor.right, monitor.bottom - t},
                        {monitor.left, monitor.bottom - t, monitor.right, monitor.bottom},
                        {monitor.left, monitor.top + t, monitor.left + t, monitor.bottom - t}};
    for (int i = 0; i < 4; ++i) {
        strips_[i] = create(areas[i]);
        if (!strips_[i]) { hideRing(); return false; }
    }
    refreshRing();
    for (auto strip : strips_) ShowWindow(strip, SW_SHOWNOACTIVATE);
    SetTimer(strips_[0], ringTimer, 100, nullptr);
    return true;
}

void ScreenMarkers::hideRing() {
    for (auto& strip : strips_) if (strip) { DestroyWindow(strip); strip = nullptr; }
}

void ScreenMarkers::refreshRing() {
    if (!strips_[0] || !source_) return;
    const auto ring = source_();
    const float scale = dpiScale();
    const LONG t = LONG(26 * scale);
    const RECT m = monitor_;
    const float w = float(m.right - m.left), h = float(m.bottom - m.top);
    // Dot centers along the edge each LED is closest to; size from the densest edge.
    struct Dot { float x, y; COLORREF color; };
    std::vector<Dot> dots;
    int perEdge[4]{};
    for (size_t i = 0; i < ring.points.size(); ++i) {
        const auto p = ring.points[i];
        const float distances[]{p.y, 1 - p.x, 1 - p.y, p.x};
        const int edge = int(std::min_element(distances, distances + 4) - distances);
        ++perEdge[edge];
        const float half = t / 2.f;
        const float x = edge == 1 ? m.right - half : edge == 3 ? m.left + half : m.left + std::clamp(p.x, 0.f, 1.f) * w;
        const float y = edge == 0 ? m.top + half : edge == 2 ? m.bottom - half : m.top + std::clamp(p.y, 0.f, 1.f) * h;
        dots.push_back({x, y, i < ring.colors.size() ? ring.colors[i] : RGB(40, 40, 40)});
    }
    float spacing = float(t);
    for (int e = 0; e < 4; ++e) if (perEdge[e]) spacing = std::min(spacing, (e % 2 == 0 ? w : h) / perEdge[e]);
    const float radius = std::clamp(spacing * .42f, 2.f, t * .4f);
    for (auto strip : strips_) {
        RECT area{};
        GetWindowRect(strip, &area);
        render(strip, area, [&](Gdiplus::Graphics& g, int width, int height) {
            Gdiplus::SolidBrush band(Gdiplus::Color(120, 8, 10, 16));
            g.FillRectangle(&band, 0, 0, width, height);
            Gdiplus::Pen edge(Gdiplus::Color(210, 0, 0, 0), 1.2f * scale);
            for (const auto& d : dots) {
                const float x = d.x - area.left, y = d.y - area.top;
                if (x + radius < 0 || y + radius < 0 || x - radius > width || y - radius > height) continue;
                Gdiplus::SolidBrush fill(Gdiplus::Color(255, GetRValue(d.color), GetGValue(d.color), GetBValue(d.color)));
                g.FillEllipse(&fill, x - radius, y - radius, 2 * radius, 2 * radius);
                g.DrawEllipse(&edge, x - radius, y - radius, 2 * radius, 2 * radius);
            }
        });
    }
}

LRESULT CALLBACK ScreenMarkers::procedure(HWND window, UINT message, WPARAM wp, LPARAM lp) {
    auto* self = reinterpret_cast<ScreenMarkers*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    if (message == WM_NCCREATE) {
        self = static_cast<ScreenMarkers*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
        SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    } else if (message == WM_TIMER && self) {
        if (wp == ringTimer) self->refreshRing();
        else if (wp == zoneTimer && window == self->zone_) self->hideZone();
        return 0;
    } else if (message == WM_NCHITTEST) {
        return HTTRANSPARENT;
    } else if (message == WM_MOUSEACTIVATE) {
        return MA_NOACTIVATE;
    }
    return DefWindowProcW(window, message, wp, lp);
}
}
