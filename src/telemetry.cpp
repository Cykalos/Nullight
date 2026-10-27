#include "telemetry.h"
#include <evntcons.h>
#include <algorithm>
#include <cstddef>
#include <cstring>
#include <filesystem>

namespace nl {
namespace {
constexpr wchar_t sessionName[] = L"NullightFrameMonitor";
// Microsoft-Windows-DXGI and Microsoft-Windows-D3D9 providers.
constexpr GUID dxgiProvider{0xCA11C036, 0x0102, 0x4A2D, {0xA6, 0xAD, 0xF0, 0x3C, 0xFE, 0xD5, 0xD3, 0xC9}};
constexpr GUID d3d9Provider{0x783ACA0A, 0x790E, 0x4D7F, {0x84, 0x51, 0xAA, 0x85, 0x05, 0x11, 0xC6, 0xB9}};
constexpr USHORT dxgiPresentStart = 42;
constexpr USHORT d3d9PresentStart = 1;
constexpr double history = 10.0; // Seconds of frame times kept per process.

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
        monitor->record(header.ProcessId, fileTimeSeconds(header.TimeStamp.QuadPart));
    } else if (IsEqualGUID(header.ProviderId, d3d9Provider) && id == d3d9PresentStart) {
        monitor->record(header.ProcessId, fileTimeSeconds(header.TimeStamp.QuadPart));
    }
}

EVENT_TRACE_PROPERTIES* properties(std::vector<unsigned char>& storage) {
    storage.assign(sizeof(EVENT_TRACE_PROPERTIES) + sizeof(sessionName), 0);
    auto* p = reinterpret_cast<EVENT_TRACE_PROPERTIES*>(storage.data());
    p->Wnode.BufferSize = ULONG(storage.size());
    p->Wnode.Flags = WNODE_FLAG_TRACED_GUID;
    p->Wnode.ClientContext = 1; // QPC timestamps, converted to system time on delivery.
    p->LogFileMode = EVENT_TRACE_REAL_TIME_MODE;
    p->FlushTimer = 1;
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
    state_ = State::Stopped;
}

void FrameMonitor::record(DWORD pid, double seconds) {
    if (pid == GetCurrentProcessId()) return;
    std::lock_guard lock(mutex_);
    auto& times = frames_[pid];
    if (!times.empty() && seconds < times.back()) return; // Out-of-order delivery.
    times.push_back(seconds);
    while (!times.empty() && times.front() < seconds - history) times.pop_front();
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

FrameStats FrameMonitor::statsFor(DWORD pid) {
    std::vector<double> times;
    {
        std::lock_guard lock(mutex_);
        auto found = frames_.find(pid);
        if (found == frames_.end()) return {};
        times.assign(found->second.begin(), found->second.end());
    }
    return frameStats(times, eventClockNow());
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
            if (it->second.empty() || it->second.back() < now - 30) it = frames_.erase(it);
            else ++it;
        }
        auto active = [&](DWORD pid) {
            auto found = frames_.find(pid);
            return found != frames_.end() && found->second.back() >= now - 2;
        };
        if (foreground && foreground != GetCurrentProcessId() && active(foreground)) lastPid_ = foreground;
        if (lastPid_ && frames_.count(lastPid_)) {
            const auto& source = frames_[lastPid_];
            times.assign(source.begin(), source.end());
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
