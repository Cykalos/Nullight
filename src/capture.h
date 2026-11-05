#pragma once
#include "core.h"
#include <d3d11.h>
#include <dxgi1_6.h>
#include <wrl/client.h>
#include <array>
#include <memory>

namespace nl {
using Microsoft::WRL::ComPtr;
struct Screen { ComPtr<IDXGIAdapter1> adapter; ComPtr<IDXGIOutput> output; DXGI_OUTPUT_DESC desc{}; };
std::vector<Screen> screens();
// Shared GPU reducer used by production capture and synthetic integration tests.
class Reducer {
    struct Slot { ComPtr<ID3D11Buffer> buffer; uint64_t serial{}; };
    ComPtr<ID3D11Device> device_;
    ComPtr<ID3D11DeviceContext> context_;
    ComPtr<ID3D11ComputeShader> shader_,barShader_;
    ComPtr<ID3D11Buffer> zones_, constants_, result_;
    ComPtr<ID3D11ShaderResourceView> zoneView_;
    ComPtr<ID3D11UnorderedAccessView> resultView_;
    ComPtr<ID3D11Texture2D> input_;
    ComPtr<ID3D11ShaderResourceView> inputView_;
    std::array<Slot,3> slots_;
    std::vector<PixelRect> regions_; // Surface regions copied each frame (see captureRegions).
    UINT regionWidth_=0, regionHeight_=0; DXGI_MODE_ROTATION regionRotation_{};
    Zone content_{0,0,1,1}, regionContent_{0,0,1,1}; // Picture inside black bars.
    std::vector<float> profile_; bool profileFresh_=false;
    uint64_t serial_ = 0, delivered_ = 0;
    Config config_;
public:
    Reducer(ID3D11Device* device, ID3D11DeviceContext* context, const Config& config);
    bool submit(ID3D11Texture2D* texture, DXGI_MODE_ROTATION rotation);
    bool poll(std::vector<Color>& colors);
    // Zones are read inside this rectangle from the next submission on.
    void setContent(const Zone& content) { content_=content; }
    // Latest black bar probe profile (config.blackBars), once per delivered frame.
    bool takeProfile(std::vector<float>& profile);
};
class Capture {
    ComPtr<ID3D11Device> device_;
    ComPtr<ID3D11DeviceContext> context_;
    ComPtr<IDXGIOutputDuplication> duplication_;
    std::unique_ptr<Reducer> reducer_;
    DXGI_MODE_ROTATION rotation_{};
    uint64_t presented_=0;
    BarTracker bars_;
    std::vector<float> profile_;
    LARGE_INTEGER lastProfile_{};
    bool detectBars_=false;
    void followBars();
public:
    explicit Capture(const Config& c);
    // false is normal for an unchanged desktop or busy GPU. Exceptions trigger reconnect.
    // submitted reports whether a new frame was sent to the GPU during this call.
    bool tick(std::vector<Color>& colors, bool* submitted = nullptr);
    // Non-blocking read of a finished GPU result, used shortly after a submission.
    bool collect(std::vector<Color>& colors);
    // Desktop images composed on this screen since the last call (DXGI AccumulatedFrames).
    // With a borderless or windowed game this follows the game's displayed frame rate.
    uint64_t takePresented() { const auto n=presented_; presented_=0; return n; }
    // Black bars currently removed from the zones (all zero when detection is off).
    Bars bars() const { return bars_.current(); }
};
void check(HRESULT hr, const char* operation);
}
