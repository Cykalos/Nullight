#pragma once
#include "core.h"
#include <windows.h>
#include <evntrace.h>
#include <deque>
#include <map>
#include <mutex>
#include <string>
#include <thread>

namespace nl {
// Game frame rate sensor. Listens to the Present events published on Event Tracing
// for Windows, the same sources PresentMon uses. Nothing is injected into the game.
// - Direct3D 9 to 12: Microsoft-Windows-DXGI / -D3D9 Present events (preferred).
// - Vulkan, OpenGL and others: Microsoft-Windows-DxgKrnl Present events, used for a
//   process only while it emits no DXGI/D3D9 event.
// Real-time ETW sessions require administrator rights or membership of the
// "Performance Log Users" group.
class FrameMonitor {
public:
    enum class State { Stopped, Running, NeedsAdmin, Failed };
    enum class Source { Automatic, Api, Kernel };
    struct Reading { DWORD pid = 0; std::wstring process; FrameStats stats; bool kernel = false; };
    FrameMonitor() = default;
    ~FrameMonitor() { stop(); }
    FrameMonitor(const FrameMonitor&) = delete;
    FrameMonitor& operator=(const FrameMonitor&) = delete;
    State start();
    void stop();
    State state() const { return state_; }
    // The foreground application while it presents frames. Otherwise the last one
    // selected, as long as it still presents, else the busiest presenting process.
    Reading reading();
    FrameStats statsFor(DWORD pid, Source source = Source::Automatic);
    void record(DWORD pid, double seconds, bool kernel); // Called from the ETW thread.
private:
    State state_ = State::Stopped;
    TRACEHANDLE session_ = 0;
    TRACEHANDLE trace_ = INVALID_PROCESSTRACE_HANDLE;
    std::vector<unsigned char> properties_;
    std::thread worker_;
    std::mutex mutex_;
    struct Track { std::deque<double> api, kernel; };
    std::map<DWORD, Track> frames_;
    std::map<DWORD, std::wstring> names_;
    DWORD lastPid_ = 0;
    std::wstring processName(DWORD pid);
};
// Seconds on the same clock as ETW event timestamps (system time, 100 ns units).
double eventClockNow();
bool processElevated();
}
