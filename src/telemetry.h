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
// Game frame rate sensor. Listens to the Present events that Direct3D 9 to 12
// (through DXGI) publish on Event Tracing for Windows, the same source PresentMon
// uses. Nothing is injected into the game. Real-time ETW sessions require
// administrator rights or membership of the "Performance Log Users" group.
// Vulkan and OpenGL games that do not present through DXGI are not counted.
class FrameMonitor {
public:
    enum class State { Stopped, Running, NeedsAdmin, Failed };
    struct Reading { DWORD pid = 0; std::wstring process; FrameStats stats; };
    FrameMonitor() = default;
    ~FrameMonitor() { stop(); }
    FrameMonitor(const FrameMonitor&) = delete;
    FrameMonitor& operator=(const FrameMonitor&) = delete;
    State start();
    void stop();
    State state() const { return state_; }
    // The foreground application while it presents frames, otherwise the last
    // foreground application that did.
    Reading reading();
    FrameStats statsFor(DWORD pid);
    void record(DWORD pid, double seconds); // Called from the ETW callback thread.
private:
    State state_ = State::Stopped;
    TRACEHANDLE session_ = 0;
    TRACEHANDLE trace_ = INVALID_PROCESSTRACE_HANDLE;
    std::vector<unsigned char> properties_;
    std::thread worker_;
    std::mutex mutex_;
    std::map<DWORD, std::deque<double>> frames_;
    std::map<DWORD, std::wstring> names_;
    DWORD lastPid_ = 0;
    std::wstring processName(DWORD pid);
};
// Seconds on the same clock as ETW event timestamps (system time, 100 ns units).
double eventClockNow();
bool processElevated();
}
