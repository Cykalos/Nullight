#pragma once
#include "core.h"
#include <windows.h>
#include <functional>
#include <string>
#include <vector>

namespace nl {
// Guides drawn directly on a real screen, on top of games and pictures:
// - the zone one LED reads, outlined with its number;
// - a ring of dots along the screen edges, one per LED, in the color it emits.
// Every window is click-through, never activated and excluded from capture
// (WDA_EXCLUDEFROMCAPTURE), so the LEDs never see them. Without capture exclusion
// (Windows older than 10 version 2004) they are not shown at all.
class ScreenMarkers {
public:
    struct Ring { std::vector<LedPoint> points; std::vector<COLORREF> colors; };
    using RingSource = std::function<Ring()>;
    ScreenMarkers() = default;
    ~ScreenMarkers() { hideZone(); hideRing(); }
    ScreenMarkers(const ScreenMarkers&) = delete;
    ScreenMarkers& operator=(const ScreenMarkers&) = delete;
    static void registerClass(HINSTANCE instance);
    // seconds > 0 hides the outline automatically after that delay.
    bool showZone(RECT monitor, Zone zone, int ledNumber, int seconds = 0);
    void hideZone();
    bool zoneVisible() const { return zone_ != nullptr; }
    int zoneLed() const { return zone_ ? zoneLed_ : 0; } // LED number shown, 0 if none.
    // Hides a timed outline whose delay has passed. The outline's own timer does this
    // too; owners call it from their timers as a second, independent path.
    void expireZone() { if (zone_ && zoneDeadline_ && GetTickCount64() >= zoneDeadline_) hideZone(); }
    bool showRing(RECT monitor, RingSource source);
    void hideRing();
    bool ringVisible() const { return strips_[0] != nullptr; }
    void refreshRing(); // Redraws immediately (also done 10 times per second).
    HWND zoneWindow() const { return zone_; }
    HWND ringWindow(int side) const { return strips_[side]; }
private:
    HWND zone_ = nullptr;
    int zoneLed_ = 0;
    ULONGLONG zoneDeadline_ = 0;
    HWND strips_[4]{}; // Top, right, bottom, left.
    RECT monitor_{};
    RingSource source_;
    static LRESULT CALLBACK procedure(HWND window, UINT message, WPARAM wp, LPARAM lp);
    HWND create(RECT area);
};
}
