#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <vector>

namespace nl {
struct Color { float r{}, g{}, b{}; };
struct Zone { float left{}, top{}, right{}, bottom{}; };
struct LedPoint { float x{},y{}; };
struct Config {
    int monitor = 0;
    int top = 60, right = 34, bottom = 60, left = 34;
    int offset = 0;
    bool reverse = false;
    float depth = .08f;
    float verticalDepth = .08f;
    float cropX = 0, cropY = 0;
    int fps = 60;
    int captureFps = 30;
    int samples = 256;
    int averaging = 0; // 0: linear-light mean; 1: mean in displayed sRGB, returned as linear RGB.
    float smoothMs = 45;
    float brightness = .65f;
    float gamma = 1;
    Color channelGamma{1,1,1};
    float saturation = 1;
    float whiteCompensation = 0; // 0: legacy output; 1: secondary half-drive, white third-drive.
    float contrastStrength = 0; // 0 disables; 1 bounds linear-light gain to +/-30%.
    int ledProfile = 0;      // LED colorimetry preset (ledProfileCount()); 0 = no conversion.
    float ledCorrection = 1; // 0..1 blend between no conversion and full colorimetric conversion.
    float vibrance = 0;      // 0..1: OKLab chroma boost for muted colors, hue and lightness kept.
    float dominance = 0;     // 0..1: colorful pixels weigh more in each zone average (GPU).
    Color gain{1,1,1};
    float black = .003f;
    float hdrWhite = 203;
    int protocol = 0; // 0: preview only, 1: DDP, 2: Adalight
    std::wstring host = L"192.168.1.50";
    std::wstring serial = L"COM3";
    int baud = 1000000;
    std::string order = "RGB";
    std::vector<Zone> customZones;
    std::vector<LedPoint> ledPositions; // Physical cable order; absent means automatic frame.
    int count() const { return top + right + bottom + left; }
    void validate() const;
};
std::vector<Zone> makeZones(const Config& c);
size_t zoneIndex(size_t physicalLed,const Config& c);
size_t physicalIndex(size_t canonicalZone,const Config& c);
int startOffset(const Config& c,int edge,float position);
std::vector<Zone> physicalZones(const Config& c);
void resizeCaptureDepth(Config& c,float horizontal,float vertical);
std::vector<Zone> readZones(const std::wstring& file);
void writeZones(const std::wstring& file,std::span<const Zone> zones);
// Calibration reference is expressed in displayed sRGB, not device PWM.
Color referenceColor(float x,float y,int style);
std::vector<uint8_t> layoutTestFrame(const Config& config,int selected,bool identify,int style);
// A picture used to preview the LEDs: sRGB pixels 0x00RRGGBB, rows top to bottom.
struct ReferenceImage { int width = 0, height = 0; std::vector<uint32_t> pixels; };
// CPU twin of the GPU reducer: same sample grid, averaging mode and dominant-color
// weighting, so a picture gives the colors the capture would give. Canonical zone
// order, linear light. srgbAt receives display coordinates (0..1) and returns sRGB.
std::vector<Color> sampleZones(const Config& config, const std::function<Color(float,float)>& srgbAt);
std::vector<Color> sampleZones(const ReferenceImage& image, const Config& config);
// LED bytes for a picture with every color setting (LED profile, vibrance,
// brightness...), exactly as the capture would send them. Physical order.
std::vector<uint8_t> imageTestFrame(const ReferenceImage& image, const Config& config);
void setPhysicalZone(Config& config,int physicalLed,Zone zone);
std::vector<LedPoint> physicalPositions(const Config& config);
std::array<std::vector<size_t>,4> screenWalk(const Config& config);
void placePhysicalLed(Config& config,int physicalLed,LedPoint point);
std::vector<LedPoint> readPositions(const std::wstring& file);
void writePositions(const std::wstring& file,std::span<const LedPoint> positions);
struct ColorComparison { std::vector<uint8_t> source,corrected; };
ColorComparison compareColors(std::span<const Color> source,std::span<const Color> processed,const Config& config);
// LED colorimetry. Addressable LEDs (WS2812B, SK6812...) use narrow-band primaries
// and a bluish native white, unlike the sRGB/D65 screen. The conversion maps a
// linear sRGB color to the linear LED drive that emits the same chromaticity:
// T = inverse(LED RGB->XYZ) * (sRGB RGB->XYZ), scaled so that D65 white peaks at 1.
constexpr int ledProfileCount() { return 4; }
std::array<float,9> ledToXyz(int profile);              // Row-major, drive 1 = full channel.
std::array<float,9> ledMatrix(int profile, float strength); // Row-major sRGB -> LED drive.
Color applyMatrix(const std::array<float,9>& m, Color c);
// Preview: screen color (linear sRGB) the LEDs emit for a linear drive, the inverse
// of ledMatrix(). Identity when the conversion is off.
Color ledDriveToScreen(Color drive, const Config& config);
// OKLab (Ottosson 2020) from/to linear sRGB.
Color oklabFromLinear(Color c);
Color linearFromOklab(Color lab);
// Vibrance: raises OKLab chroma of muted colors (up to x3 near grey, none above
// chroma 0.25), keeps neutrals, lightness and hue, and stays inside the sRGB gamut.
Color vibrance(Color linear, float amount);
float srgbToLinear(float v);
float linearToSrgb(float v);
// Indicative preview only: assumes LED emitted light is proportional to PWM.
Color estimateLedSrgb(Color pwm);
Color estimateLedSrgb(Color pwm, const Config& config); // Accounts for the LED profile.
float smoothingAlpha(float dtMs, float tauMs);
void smooth(std::span<Color> state, std::span<const Color> target, float alpha);
class NaturalContrast {
    float logReference_ = 0;
    bool initialized_ = false;
public:
    void apply(std::span<Color> colors,const Config& config,float dtMs);
};
std::vector<uint8_t> encode(std::span<const Color> linear, const Config& c);
std::vector<std::vector<uint8_t>> ddpPackets(std::span<const uint8_t> rgb, uint8_t sequence);
std::vector<uint8_t> adalightPacket(std::span<const uint8_t> rgb);
double serialMaxFps(int count, int baud);
// Pixel rectangle on the captured surface; right and bottom are exclusive.
struct PixelRect { uint32_t left{}, top{}, right{}, bottom{}; };
// Surface regions the GPU reducer actually reads for these zones. Rotation uses
// DXGI_MODE_ROTATION values (1 identity, 2 = 90, 3 = 180, 4 = 270 degrees).
// Copying only these regions avoids a full-screen GPU copy per captured frame.
// Returns a single full-surface rectangle when partial copies would not pay off.
// Frame pacing statistics from ascending present timestamps (seconds).
// fps and frameMs cover the `window` seconds ending at the latest present, not at
// `now`: event delivery is batched, so the newest presents may not have arrived yet.
// lowFps is the "1 % low": the rate matching the 99th percentile frame time.
// Everything is zero when the application stopped presenting for 2.5 seconds.
struct FrameStats { double fps{}, frameMs{}, lowFps{}; size_t frames{}; };
FrameStats frameStats(std::span<const double> timestamps, double now, double window = 1.0);
std::vector<PixelRect> captureRegions(std::span<const Zone> zones, uint32_t width, uint32_t height, int rotation, uint32_t tile = 32);
}
