#pragma once
#include "core.h"
#include <memory>
#include <stdexcept>

namespace nl {
std::vector<std::wstring> serialPorts();
std::string serialOpenError(const std::wstring& port, unsigned long error);
// The port exists but its USB driver does not answer (for example after a USB
// hiccup or a session switch). The engine keeps running and retries; unplugging and
// replugging the controller usually brings the driver back.
struct OutputUnavailable : std::runtime_error { using std::runtime_error::runtime_error; };
class Output {
    struct Impl;
    std::unique_ptr<Impl> impl_;
public:
    explicit Output(const Config& config);
    ~Output();
    Output(const Output&)=delete;
    Output& operator=(const Output&)=delete;
    // USB is bounded by a write deadline; the caller is the independent output worker.
    void send(std::span<const uint8_t> rgb);
    void blackout(int count);
};
}
