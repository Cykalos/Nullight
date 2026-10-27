#pragma once
#include <windows.h>
#include <algorithm>
#include <chrono>
#include <thread>

#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x00000002
#endif
#ifndef PROCESS_POWER_THROTTLING_IGNORE_TIMER_RESOLUTION
#define PROCESS_POWER_THROTTLING_IGNORE_TIMER_RESOLUTION 0x4
#endif

namespace nl {
// Precise frame pacing for the capture and output loops.
// std::this_thread::sleep_until follows the default Windows timer tick (about 15.6 ms),
// so a 30 or 60 Hz loop alternates between short and long frames. A high-resolution
// waitable timer (Windows 10 1803+) wakes within about 1 ms without raising the
// system-wide timer resolution. Older systems fall back to sleep_until.
class Pacer {
    HANDLE timer_ = nullptr;
public:
    Pacer() { timer_ = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS); }
    ~Pacer() { if (timer_) CloseHandle(timer_); }
    Pacer(const Pacer&) = delete;
    Pacer& operator=(const Pacer&) = delete;
    bool precise() const { return timer_ != nullptr; }
    void sleepUntil(std::chrono::steady_clock::time_point deadline) {
        const auto remaining = deadline - std::chrono::steady_clock::now();
        if (remaining <= std::chrono::steady_clock::duration::zero()) return;
        if (timer_) {
            using Ticks = std::chrono::duration<long long, std::ratio<1, 10000000>>; // 100 ns units
            LARGE_INTEGER due{};
            due.QuadPart = -std::max<long long>(1, std::chrono::duration_cast<Ticks>(remaining).count());
            if (SetWaitableTimerEx(timer_, &due, 0, nullptr, nullptr, nullptr, 0)) {
                WaitForSingleObject(timer_, INFINITE);
                return;
            }
        }
        std::this_thread::sleep_until(deadline);
    }
};

// Windows 11 power throttling (EcoQoS) slows background processes and may ignore
// their timer requests while a game has focus, which makes the LEDs stutter.
// Opt this process out. Best effort: older Windows versions ignore unknown flags.
inline void disablePowerThrottling() {
    PROCESS_POWER_THROTTLING_STATE state{};
    state.Version = PROCESS_POWER_THROTTLING_CURRENT_VERSION;
    state.ControlMask = PROCESS_POWER_THROTTLING_EXECUTION_SPEED | PROCESS_POWER_THROTTLING_IGNORE_TIMER_RESOLUTION;
    state.StateMask = 0; // Controlled flags with state 0 = throttling off.
    if (!SetProcessInformation(GetCurrentProcess(), ProcessPowerThrottling, &state, sizeof(state))) {
        state.ControlMask = PROCESS_POWER_THROTTLING_EXECUTION_SPEED;
        SetProcessInformation(GetCurrentProcess(), ProcessPowerThrottling, &state, sizeof(state));
    }
}
}
