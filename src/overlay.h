#pragma once
#include <windows.h>
#include <functional>
#include <string>
#include <vector>

namespace nl {
// Small always-on-top information panel drawn over games.
// - Click-through and never activated, so it does not steal focus from the game.
// - Excluded from screen capture (WDA_EXCLUDEFROMCAPTURE, Windows 10 2004+): the
//   LED capture, screenshots and recordings never see it.
// - The caller also places it inside the area the LED zones do not read, so it
//   stays out of the LEDs on systems where the exclusion is unavailable.
// Exclusive fullscreen games hide every overlay window; use borderless mode.
class Overlay {
public:
    using Source = std::function<std::vector<std::wstring>()>;
    enum Corner { TopLeft, TopRight, BottomLeft, BottomRight };
    Overlay() = default;
    ~Overlay() { hide(); }
    Overlay(const Overlay&) = delete;
    Overlay& operator=(const Overlay&) = delete;
    static void registerClass(HINSTANCE instance);
    // monitor: desktop rectangle of the target screen. inset: distance from its edges.
    void show(RECT monitor, int corner, POINT inset, Source source);
    void hide();
    bool visible() const { return window_ != nullptr; }
    bool excludedFromCapture() const { return excluded_; }
    HWND window() const { return window_; }
private:
    HWND window_ = nullptr;
    RECT monitor_{};
    int corner_ = TopLeft;
    POINT inset_{};
    Source source_;
    bool excluded_ = false;
    int ticks_ = 0;
    void render();
    static LRESULT CALLBACK procedure(HWND window, UINT message, WPARAM wp, LPARAM lp);
};
}
