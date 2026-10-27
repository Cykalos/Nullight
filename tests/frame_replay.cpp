#include "capture.h"
#include <wincodec.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <thread>

// Optional regression tool: process a supplied image through the real shader,
// compare every zone with an independent CPU reference, then export the RGB values.
int wmain(int argc,wchar_t** argv){try{
    if(argc!=4)throw std::runtime_error("Usage: nullight_frame_replay image.png Nullight.ini output.csv");
    nl::check(CoInitializeEx(nullptr,COINIT_MULTITHREADED),"COM");
    struct ComLifetime{~ComLifetime(){CoUninitialize();}} lifetime;
    const auto ini=std::filesystem::absolute(argv[2]);
    auto read=[&](const wchar_t* key,const wchar_t* fallback){wchar_t value[256]{};GetPrivateProfileStringW(L"Nullight",key,fallback,value,256,ini.c_str());return std::stof(value);};
    nl::Config c;c.top=int(read(L"top",L"27"));c.right=int(read(L"right",L"17"));c.bottom=int(read(L"bottom",L"25"));c.left=int(read(L"left",L"17"));
    c.offset=int(read(L"offset",L"0"));c.reverse=read(L"reverse",L"0")!=0;c.samples=int(read(L"samples",L"256"));
    c.whiteCompensation=read(L"whiteCompensation",L"0");c.brightness=read(L"brightness",L"65")/100;c.gamma=read(L"gamma",L"1");c.saturation=read(L"saturation",L"1");
    c.gain={read(L"red",L"1"),read(L"green",L"1"),read(L"blue",L"1")};c.channelGamma={read(L"gammaR",L"1"),read(L"gammaG",L"1"),read(L"gammaB",L"1")};c.black=read(L"black",L"0.3")/100;
    c.depth=read(L"depth",L"8")/100;c.verticalDepth=read(L"verticalDepth",L"0.08");c.cropX=read(L"cropX",L"0")/100;c.cropY=read(L"cropY",L"0")/100;
    if(read(L"customZones",L"0")!=0)c.customZones=nl::readZones((ini.parent_path()/L"Nullight.zones").wstring());
    c.contrastStrength=0; // Static A/B isolates averaging from the optional dynamic contrast.
    c.validate();
    nl::ComPtr<IWICImagingFactory> factory;nl::check(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory)),"WIC factory");
    nl::ComPtr<IWICBitmapDecoder> decoder;nl::check(factory->CreateDecoderFromFilename(argv[1],nullptr,GENERIC_READ,WICDecodeMetadataCacheOnLoad,&decoder),"Read supplied image");
    nl::ComPtr<IWICBitmapFrameDecode> frame;nl::check(decoder->GetFrame(0,&frame),"Image frame");
    UINT width=0,height=0;nl::check(frame->GetSize(&width,&height),"Image size");
    if(!width||!height||uint64_t(width)*height>64000000)throw std::runtime_error("Image dimensions outside regression tool limits");
    nl::ComPtr<IWICFormatConverter> converter;nl::check(factory->CreateFormatConverter(&converter),"Pixel converter");
    nl::check(converter->Initialize(frame.Get(),GUID_WICPixelFormat32bppBGRA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom),"BGRA pixels");
    std::vector<uint8_t> pixels(size_t(width)*height*4);nl::check(converter->CopyPixels(nullptr,width*4,UINT(pixels.size()),pixels.data()),"Image pixels");
    nl::ComPtr<ID3D11Device> device;nl::ComPtr<ID3D11DeviceContext> context;D3D_FEATURE_LEVEL level;
    nl::check(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_WARP,nullptr,0,nullptr,0,D3D11_SDK_VERSION,&device,&level,&context),"WARP reference device");
    D3D11_TEXTURE2D_DESC desc{};desc.Width=width;desc.Height=height;desc.MipLevels=1;desc.ArraySize=1;desc.Format=DXGI_FORMAT_B8G8R8A8_UNORM;desc.SampleDesc.Count=1;desc.Usage=D3D11_USAGE_DEFAULT;desc.BindFlags=D3D11_BIND_SHADER_RESOURCE;
    D3D11_SUBRESOURCE_DATA initial{pixels.data(),width*4,0};nl::ComPtr<ID3D11Texture2D> texture;nl::check(device->CreateTexture2D(&desc,&initial,&texture),"Replay texture");
    std::vector<nl::Color> outputs[2];float maxError=0;
    const auto zones=nl::makeZones(c);const int side=int(std::sqrt(c.samples));
    for(int mode=0;mode<2;++mode){
        c.averaging=mode;nl::Reducer reducer(device.Get(),context.Get(),c);reducer.submit(texture.Get(),DXGI_MODE_ROTATION_IDENTITY);
        auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(10);
        while(!reducer.poll(outputs[mode])){if(std::chrono::steady_clock::now()>deadline)throw std::runtime_error("Replay timed out");std::this_thread::sleep_for(std::chrono::milliseconds(1));}
        for(size_t z=0;z<zones.size();++z){
            float expected[3]{};const auto zone=zones[z];
            for(int i=0;i<c.samples;++i){
                const float u=zone.left+(zone.right-zone.left)*((i%side+.5f)/side),v=zone.top+(zone.bottom-zone.top)*((i/side+.5f)/side);
                const auto x=std::min(UINT(u*width),width-1),y=std::min(UINT(v*height),height-1);
                for(int ch=0;ch<3;++ch){const auto value=pixels[4*(size_t(y)*width+x)+(2-ch)]/255.f;expected[ch]+=(mode==0?nl::srgbToLinear(value):value)/c.samples;}
            }
            if(mode==1)for(auto& channel:expected)channel=nl::srgbToLinear(channel);
            const auto got=outputs[mode][z];maxError=std::max({maxError,std::abs(got.r-expected[0]),std::abs(got.g-expected[1]),std::abs(got.b-expected[2])});
        }
    }
    if(maxError>.0001f)throw std::runtime_error("Supplied frame differs from CPU reference");
    std::ofstream report{std::filesystem::path(argv[3])};if(!report)throw std::runtime_error("Cannot create replay CSV");
    report<<"physical_led,source_zone,linear_mean_srgb_r,linear_mean_srgb_g,linear_mean_srgb_b,visual_mean_srgb_r,visual_mean_srgb_g,visual_mean_srgb_b,linear_pwm_r,linear_pwm_g,linear_pwm_b,visual_pwm_r,visual_pwm_g,visual_pwm_b\n";
    const auto first=nl::encode(outputs[0],c),second=nl::encode(outputs[1],c);
    for(size_t i=0;i<zones.size();++i){
        const auto source=nl::zoneIndex(i,c);report<<i+1<<','<<source+1;
        for(int mode=0;mode<2;++mode){const auto v=outputs[mode][source];report<<','<<nl::linearToSrgb(v.r)*255<<','<<nl::linearToSrgb(v.g)*255<<','<<nl::linearToSrgb(v.b)*255;}
        for(const auto* bytes:{&first,&second})for(int ch=0;ch<3;++ch)report<<','<<int((*bytes)[i*3+ch]);report<<'\n';
    }
    if(!report)throw std::runtime_error("Replay CSV incomplete");
    std::cout<<"PASS supplied image replay: "<<width<<'x'<<height<<", "<<zones.size()<<" zones x 2 methods, maximum GPU/CPU error "<<maxError<<". No physical LED output.\n";return 0;
}catch(const std::exception& e){std::cerr<<"FAIL: "<<e.what()<<'\n';return 1;}}
