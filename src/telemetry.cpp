#include "telemetry.h"
#include <evntcons.h>
#include <algorithm>
#include <cstddef>
#include <cstring>
#include <filesystem>

// Flush timer in milliseconds (Windows 8+); missing from some SDK headers.
#ifndef EVENT_TRACE_USE_MS_FLUSH_TIMER
#define EVENT_TRACE_USE_MS_FLUSH_TIMER 0x00000010
#endif

namespace nl {
namespace {
constexpr wchar_t sessionName[] = L"NullightFrameMonitor";
// Microsoft-Windows-DXGI, Microsoft-Windows-D3D9 and Microsoft-Windows-DxgKrnl providers.
constexpr GUID dxgiProvider{0xCA11C036, 0x0102, 0x4A2D, {0xA6, 0xAD, 0xF0, 0x3C, 0xFE, 0xD5, 0xD3, 0xC9}};
constexpr GUID d3d9Provider{0x783ACA0A, 0x790E, 0x4D7F, {0x84, 0x51, 0xAA, 0x85, 0x05, 0x11, 0xC6, 0xB9}};
constexpr GUID kernelProvider{0x802EC45A, 0x1E99, 0x4B83, {0x99, 0x20, 0x87, 0xC9, 0x82, 0x77, 0xBA, 0x9D}};
constexpr USHORT dxgiPresentStart = 42;
constexpr USHORT d3d9PresentStart = 1;
constexpr USHORT kernelPresentInfo = 184; // One per D3DKMTPresent call, any graphics API.
constexpr double history = 10.0;  // Seconds of frame times kept per process.
constexpr double activeFor = 2.5; // A process counts as presenting within this delay.

bool active(const std::deque<double>& times, double now) { return !times.empty() && times.back() >= now - activeFor; }

double fileTimeSeconds(LONGLONG value) { return double(value) * 1e-7; }

void WINAPI onEvent(PEVENT_RECORD event) {
    auto* monitor = static_cast<FrameMonitor*>(event->UserContext);
    const auto& header = event->EventHeader;
    const USHORT id = header.EventDescriptor.Id;
    if (IsEqualGUID(header.ProviderId, dxgiProvider) && id == dxgiPresentStart) {
        // Payload: swap chain pointer, then Flags. DXGI_PRESENT_TEST (0x1) only probes
        // occlusion and shows nothing, so it is not a frame.
        const size_t pointer = (header.Flags & EVENT_HEADER_FLAG_32_BIT_HEADER) ? 4 : 8;
        if (event->UserDataLength >= pointer + 4) {
            uint32_t flags = 0;
            std::memcpy(&flags, static_cast<const unsigned char*>(event->UserData) + pointer, 4);
            if (flags & 0x1) return;
        }
        monitor->record(header.ProcessId, fileTimeSeconds(header.TimeStamp.QuadPart), false);
    } else if (IsEqualGUID(header.ProviderId, d3d9Provider) && id == d3d9PresentStart) {
        monitor->record(header.ProcessId, fileTimeSeconds(header.TimeStamp.QuadPart), false);
    } else if (IsEqualGUID(header.ProviderId, kernelProvider) && id == kernelPresentInfo) {
        monitor->record(header.ProcessId, fileTimeSeconds(header.TimeStamp.QuadPart), true);
    }
}

EVENT_TRACE_PROPERTIES* properties(std::vector<unsigned char>& storage) {
    storage.assign(sizeof(EVENT_TRACE_PROPERTIES) + sizeof(sessionName), 0);
    auto* p = reinterpret_cast<EVENT_TRACE_PROPERTIES*>(storage.data());
    p->Wnode.BufferSize = ULONG(storage.size());
    p->Wnode.Flags = WNODE_FLAG_TRACED_GUID;
    p->Wnode.ClientContext = 1; // QPC timestamps, converted to system time on delivery.
    // Deliver events every 100 ms instead of the default 1 s batches, so the
    // display never waits for a whole second of presents. Small buffers flush fast.
    p->LogFileMode = EVENT_TRACE_REAL_TIME_MODE | EVENT_TRACE_USE_MS_FLUSH_TIMER;
    p->FlushTimer = 100;
    p->BufferSize = 16; // KB
    p->MinimumBuffers = 8;
    p->LoggerNameOffset = sizeof(EVENT_TRACE_PROPERTIES);
    return p;
}

bool enable(TRACEHANDLE session, const GUID& provider, USHORT eventId) {
    // Ask the provider for its Present event only (Windows 8.1+), else everything.
    struct { EVENT_FILTER_EVENT_ID header; } filter{};
    filter.header.FilterIn = TRUE;
    filter.header.Count = 1;
    filter.header.Events[0] = eventId;
    EVENT_FILTER_DESCRIPTOR descriptor{};
    descriptor.Ptr = reinterpret_cast<ULONGLONG>(&filter);
    descriptor.Size = ULONG(sizeof(filter));
    descriptor.Type = EVENT_FILTER_TYPE_EVENT_ID;
    ENABLE_TRACE_PARAMETERS parameters{};
    parameters.Version = ENABLE_TRACE_PARAMETERS_VERSION_2;
    parameters.EnableFilterDesc = &descriptor;
    parameters.FilterDescCount = 1;
    if (EnableTraceEx2(session, &provider, EVENT_CONTROL_CODE_ENABLE_PROVIDER, TRACE_LEVEL_VERBOSE, ~0ull, 0, 0, &parameters) == ERROR_SUCCESS) return true;
    return EnableTraceEx2(session, &provider, EVENT_CONTROL_CODE_ENABLE_PROVIDER, TRACE_LEVEL_VERBOSE, ~0ull, 0, 0, nullptr) == ERROR_SUCCESS;
}
}

double eventClockNow() {
    FILETIME now{};
    GetSystemTimePreciseAsFileTime(&now);
    ULARGE_INTEGER value{};
    value.LowPart = now.dwLowDateTime;
    value.HighPart = now.dwHighDateTime;
    return fileTimeSeconds(LONGLONG(value.QuadPart));
}

bool processElevated() {
    HANDLE token = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) return false;
    TOKEN_ELEVATION elevation{};
    DWORD size = 0;
    const bool elevated = GetTokenInformation(token, TokenElevation, &elevation, sizeof(elevation), &size) && elevation.TokenIsElevated;
    CloseHandle(token);
    return elevated;
}

FrameMonitor::State FrameMonitor::start() {
    if (state_ == State::Running) return state_;
    // A previous Nullight that crashed may have left its session running.
    std::vector<unsigned char> stale;
    ControlTraceW(0, sessionName, properties(stale), EVENT_TRACE_CONTROL_STOP);
    auto* p = properties(properties_);
    const auto status = StartTraceW(&session_, sessionName, p);
    if (status != ERROR_SUCCESS) {
        session_ = 0;
        state_ = status == ERROR_ACCESS_DENIED ? State::NeedsAdmin : State::Failed;
        return state_;
    }
    const bool dxgi = enable(session_, dxgiProvider, dxgiPresentStart);
    const bool d3d9 = enable(session_, d3d9Provider, d3d9PresentStart);
    enable(session_, kernelProvider, kernelPresentInfo); // Optional: Vulkan/OpenGL fallback.
    EVENT_TRACE_LOGFILEW log{};
    log.LoggerName = const_cast<LPWSTR>(sessionName);
    log.ProcessTraceMode = PROCESS_TRACE_MODE_REAL_TIME | PROCESS_TRACE_MODE_EVENT_RECORD;
    log.EventRecordCallback = onEvent;
    log.Context = this;
    trace_ = (dxgi || d3d9) ? OpenTraceW(&log) : INVALID_PROCESSTRACE_HANDLE;
    if (trace_ == INVALID_PROCESSTRACE_HANDLE) {
        ControlTraceW(session_, nullptr, properties(stale), EVENT_TRACE_CONTROL_STOP);
        session_ = 0;
        state_ = State::Failed;
        return state_;
    }
    worker_ = std::thread([handle = trace_]() mutable {
        SetThreadDescription(GetCurrentThread(), L"Nullight frame monitor");
        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
        ProcessTrace(&handle, 1, nullptr, nullptr); // Returns once the session stops.
    });
    state_ = State::Running;
    return state_;
}

void FrameMonitor::stop() {
    if (session_) {
        std::vector<unsigned char> storage;
        ControlTraceW(session_, nullptr, properties(storage), EVENT_TRACE_CONTROL_STOP);
        session_ = 0;
    }
    if (trace_ != INVALID_PROCESSTRACE_HANDLE) {
        CloseTrace(trace_);
        trace_ = INVALID_PROCESSTRACE_HANDLE;
    }
    if (worker_.joinable()) worker_.join();
    std::lock_guard lock(mutex_);
    frames_.clear();
    lastPid_ = 0;
    state_ = State::Stopped;
}

void FrameMonitor::record(DWORD pid, double seconds, bool kernel) {
    if (pid == GetCurrentProcessId() || pid == 0 || pid == 4) return; // Self, idle, system.
    std::lock_guard lock(mutex_);
    auto& track = frames_[pid];
    auto& times = kernel ? track.kernel : track.api;
    // DXGI and D3D9 arrive through separate buffers: keep the series sorted.
    if (times.empty() || seconds >= times.back()) times.push_back(seconds);
    else times.insert(std::upper_bound(times.begin(), times.end(), seconds), seconds);
    while (!times.empty() && times.front() < times.back() - history) times.pop_front();
}

std::wstring FrameMonitor::processName(DWORD pid) {
    if (auto found = names_.find(pid); found != names_.end()) return found->second;
    std::wstring name;
    if (HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid)) {
        wchar_t path[MAX_PATH]{};
        DWORD size = MAX_PATH;
        if (QueryFullProcessImageNameW(process, 0, path, &size)) name = std::filesystem::path(path).stem().wstring();
        CloseHandle(process);
    }
    if (name.empty()) name = L"PID " + std::to_wstring(pid);
    names_[pid] = name;
    return name;
}

FrameStats FrameMonitor::statsFor(DWORD pid, Source source) {
    const double now = eventClockNow();
    std::vector<double> times;
    {
        std::lock_guard lock(mutex_);
        auto found = frames_.find(pid);
        if (found == frames_.end()) return {};
        const auto& track = found->second;
        const bool useKernel = source == Source::Kernel || (source == Source::Automatic && !active(track.api, now));
        const auto& series = useKernel ? track.kernel : track.api;
        times.assign(series.begin(), series.end());
    }
    return frameStats(times, now);
}

FrameMonitor::Reading FrameMonitor::reading() {
    Reading result;
    if (state_ != State::Running) return result;
    DWORD foreground = 0;
    if (HWND window = GetForegroundWindow()) GetWindowThreadProcessId(window, &foreground);
    const double now = eventClockNow();
    std::vector<double> times;
    {
        std::lock_guard lock(mutex_);
        for (auto it = frames_.begin(); it != frames_.end();) {
            const auto& t = it->second;
            const double last = std::max(t.api.empty() ? 0.0 : t.api.back(), t.kernel.empty() ? 0.0 : t.kernel.back());
            if (last < now - 30) { names_.erase(it->first); it = frames_.erase(it); }
            else ++it;
        }
        auto presenting = [&](DWORD pid) {
            auto found = frames_.find(pid);
            return found != frames_.end() && (active(found->second.api, now) || active(found->second.kernel, now));
        };
        // 1. The foreground application, when it presents frames.
        if (foreground && foreground != GetCurrentProcessId() && presenting(foreground)) lastPid_ = foreground;
        // 2. Keep the current game while it still presents (alt-tab, launcher in front...).
        // 3. Otherwise the process presenting the most frames, compositor excluded.
        else if (!presenting(lastPid_)) {
            DWORD best = 0;
            size_t bestCount = 0;
            for (const auto& [pid, track] : frames_) {
                const auto& series = active(track.api, now) ? track.api : track.kernel;
                if (!active(series, now)) continue;
                const size_t count = size_t(series.end() - std::lower_bound(series.begin(), series.end(), now - 2.0));
                if (count > bestCount && processName(pid) != L"dwm") { best = pid; bestCount = count; }
            }
            if (best) lastPid_ = best;
        }
        if (lastPid_ && frames_.count(lastPid_)) {
            const auto& track = frames_[lastPid_];
            result.kernel = !active(track.api, now);
            const auto& series = result.kernel ? track.kernel : track.api;
            times.assign(series.begin(), series.end());
            result.pid = lastPid_;
        }
    }
    if (result.pid) {
        result.process = processName(result.pid);
        result.stats = frameStats(times, now);
    }
    return result;
}
}
