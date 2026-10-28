#include "image.h"
#include <windows.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <algorithm>
#include <stdexcept>

namespace nl {
namespace {
void check(HRESULT hr, const char* message) { if (FAILED(hr)) throw std::runtime_error(message); }
struct ComScope {
    bool owned = false;
    ComScope() { const auto hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED); owned = hr == S_OK || hr == S_FALSE; }
    ~ComScope() { if (owned) CoUninitialize(); }
};
}

ReferenceImage loadReferenceImage(const std::wstring& path) {
    using Microsoft::WRL::ComPtr;
    ComScope com;
    ComPtr<IWICImagingFactory> factory;
    check(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory)), "Lecture d'image indisponible sur ce Windows.");
    ComPtr<IWICBitmapDecoder> decoder;
    check(factory->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &decoder), "Image illisible : formats acceptés PNG, JPEG, BMP, GIF, TIFF.");
    ComPtr<IWICBitmapFrameDecode> frame;
    check(decoder->GetFrame(0, &frame), "Image vide ou endommagée.");
    UINT width = 0, height = 0;
    check(frame->GetSize(&width, &height), "Taille d'image illisible.");
    if (width == 0 || height == 0) throw std::runtime_error("Image vide.");
    ComPtr<IWICBitmapSource> source = frame;
    constexpr UINT maxWidth = 1920;
    if (width > maxWidth) {
        const UINT scaledHeight = std::max<UINT>(1, UINT(double(height) * maxWidth / width + .5));
        ComPtr<IWICBitmapScaler> scaler;
        check(factory->CreateBitmapScaler(&scaler), "Réduction d'image impossible.");
        check(scaler->Initialize(source.Get(), maxWidth, scaledHeight, WICBitmapInterpolationModeFant), "Réduction d'image impossible.");
        source = scaler;
        width = maxWidth;
        height = scaledHeight;
    }
    ComPtr<IWICFormatConverter> converter;
    check(factory->CreateFormatConverter(&converter), "Conversion d'image impossible.");
    check(converter->Initialize(source.Get(), GUID_WICPixelFormat32bppBGRA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom), "Conversion d'image impossible.");
    ReferenceImage image;
    image.width = int(width);
    image.height = int(height);
    image.pixels.resize(size_t(width) * height);
    check(converter->CopyPixels(nullptr, width * 4, UINT(image.pixels.size() * 4), reinterpret_cast<BYTE*>(image.pixels.data())), "Lecture des pixels impossible.");
    // BGRA in memory is 0xAARRGGBB as a little-endian integer: keep RGB, drop alpha.
    for (auto& p : image.pixels) p &= 0x00FFFFFFu;
    return image;
}
}
